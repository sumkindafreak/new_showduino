/*
  Showduino Stage Engine - ESP32-P4

  Role:
  - Authoritative show engine on the Waveshare ESP32-P4-Module-DEV-KIT.
  - Receives Director commands via the dedicated ESP32-S3 Comms Controller UART.
  - Executes hardware actions locally and remains safe if the S3 is absent.

  Current features:
  - HELLO capability handshake
  - STATUS:REQUEST response
  - Latched EMERGENCY:STOP / EMERGENCY:CLEAR
  - Physical E-stop GPIO (when assigned in BoardConfig.h)
  - Emergency audio loop from SD
  - Dedicated emergency/signage NeoPixels on GPIO24
  - Segmented theatrical Show Pixel engine on GPIO23
  - SHOW: timeline runtime (ShowRuntimeOwner)
  - HEARTBEAT response
  - Local USB Serial maintenance console (same command dispatcher as Comms UART)
*/

#include <Arduino.h>
#include <Preferences.h>
#include "../../../protocol/showduino_emergency_latch_record.h"
#include "BoardConfig.h"
#include "ShowEngineState.h"
#include "ShowRuntimeOwner.h"
#include "src/StageStorage.h"
#include "src/ProductionStore.h"
#include "src/StageAudio.h"
#include "src/StageAmbience.h"
#include "src/EmergencyPixels.h"
#include "src/ShowPixels.h"
#include "src/EmergencyInput.h"
#include "src/ShowduinoIO.h"
#include "src/WebApiHandler.h"
#include "src/plugin/PluginBus.h"
#include "src/StageDiagnostics.h"
#include "src/StageTime.h"
#include "src/network/ShowNetwork.h"
#include "src/e131/E131Receiver.h"
#include "src/storage/StageStore.h"
#include "src/storage/StageLog.h"
#include "src/storage/StageConfig.h"
#include "src/nodes/AudioNodeLink.h"
#include "src/nodes/LampNodeLink.h"
#include "src/nodes/PixelNodeLink.h"
#include "src/nodes/EmergencyNodeLink.h"
#include "src/nodes/MosfetNodeLink.h"
#include "../../../protocol/showduino_legacy_strings.h"
#include "../../../protocol/showduino_emergency_button.h"
#include "../../../protocol/showduino_state_wire.h"
#include "../../../protocol/showduino_log.h"
#include "../../../protocol/showduino_deploy.h"
#include "src/ProductionDeploy.h"
#include "../../../protocol/showduino_timeline_transfer.h"

// -----------------------------
// Serial configuration
// -----------------------------
#define DEBUG_BAUD 115200

static void statusLedWrite(uint8_t level) {
#if SHOWDUINO_STATUS_LED_PIN >= 0
  digitalWrite(SHOWDUINO_STATUS_LED_PIN, level);
#else
  (void)level;
#endif
}

enum class EmergencySource : uint8_t {
  Remote = 0, /* Director command via Comms UART */
  Physical,
  LocalUsb,    /* USB Serial maintenance console — not GPIO25 */
  Wireless,    /* Emergency Node ESTOP:ASSERT — same global latch */
  NodeLoss     /* AUD-C01: a required node lost repeatedly mid-show */
};

enum class CommandSource : uint8_t {
  Comms = 0,
  LocalUsb
};

static void notifyPendingClearSuperseded();
static bool handleIndexedTimeline(const String &command, uint32_t now);
static void cancelIndexedTimeline();
static bool showCueNodeReady(const char *command, char *reason, size_t reasonLen);
static void showResetOutputs(const char *reason);

// -----------------------------
// Runtime state
// -----------------------------
ShowEngineState gEngine;
ShowRuntimeOwner gRuntime;
static ShowduinoTimelineTransfer::Session sIndexedTimeline;
static uint32_t sAudioReceiptFailureSeen = 0;
ProductionStore gProductionStore;
static bool sProductionStoreReady = false;
static bool sBootComplete = false;
static bool sEmergencyApplied = false;
static bool sLatchPersisted = false;
static uint32_t sLatchRetryMs = 0;
static EmergencySource sBootEmergencySource = EmergencySource::Remote;
static uint32_t sProductionStoreRetryMs = 0;

bool emergencyLocked = false;
bool gMaintenanceMode = false;
uint8_t gEmergencySourceId = 0; /* 0 none, 1 director/comms, 2 physical, 3 USB, 4 wireless, 5 repeated node loss */
unsigned long lastHeartbeatMs = 0;

String inputBuffer = "";

static CommandSource sCmdSource = CommandSource::Comms;
static String *sWebReplySink = nullptr;
static char sUsbLine[SHOWDUINO_COMMS_CMD_MAX + 1];
static uint16_t sUsbLen = 0;
static bool sUsbOverflow = false;

// Only an explicit, valid CLEAR record permits a clear boot.
static uint8_t readEmergencyRecord() {
  Preferences prefs;
  if (!prefs.begin("sd-estop", true)) return SHOWDUINO_LATCH_UNKNOWN;
  const uint8_t record = prefs.getUChar("state", SHOWDUINO_LATCH_UNKNOWN);
  prefs.end();
  return record;
}

static bool persistEmergencyRecord(bool active) {
  Preferences prefs;
  if (!prefs.begin("sd-estop", false)) {
    Serial.println("[ESTOP] NVS open failed");
    return false;
  }
  const uint8_t record = showduinoEmergencyRecord(active);
  const bool written = prefs.putUChar("state", record) == sizeof(record);
  const bool verified = written && prefs.getUChar("state", SHOWDUINO_LATCH_UNKNOWN) == record;
  prefs.end();
  if (!verified) Serial.println("[ESTOP] NVS write/verify failed");
  return verified;
}

void triggerEmergency(EmergencySource source);
void triggerEmergencyWireless();
void clearEmergencyStop();
void handleCommand(String command, CommandSource source);
void handleCommand(String command);
void readCommsSerial();
void readUsbSerial();
void serviceCommsLink();

static bool physicalEstopAssertedNow() {
  /* Debounced hold check. A single noisy sample must not block Director CLEAR
   * after a momentary press that has already been released. */
  return emergencyInputLoopOpen();
}

// -----------------------------
// Comms UART link (ESP32-S3 Comms Controller)
// -----------------------------
/* Peer ROM/bootloader text on the UART must not be treated as Director commands.
 * Replying ERR:UNKNOWN_COMMAND during peer boot can reset-loop the radio. */
static uint32_t sUartHushUntilMs = 0;
static uint16_t sUartNoiseCount = 0;
static bool sCommsUartReady = false;
static bool sCommsLinkUp = false;
static bool sCommsEverUp = false;
static bool sCommsSawDirector = false;
static uint32_t sCommsLastRxMs = 0;
static bool sDirectorPresent = false;
static uint32_t sDirectorLastDeskMs = 0;

static bool uartHushActive() {
  return (int32_t)(millis() - sUartHushUntilMs) < 0;
}

static bool isCoprocessorBootBanner(const String &c) {
  if (c.startsWith("ESP-ROM:")) return true;
  if (c.startsWith("Build:")) return true;
  if (c.startsWith("rst:")) return true;
  if (c.startsWith("Saved PC:")) return true;
  if (c.startsWith("SPIWP:")) return true;
  if (c.startsWith("mode:")) return true;
  if (c.startsWith("load:")) return true;
  if (c.startsWith("entry ")) return true;
  if (c.startsWith("ets ")) return true;
  if (c.startsWith("Guru Meditation")) return true;
  if (c.indexOf("SPI_FAST_FLASH_BOOT") >= 0) return true;
  if (c.indexOf("RTC_SW_SYS_RST") >= 0) return true;
  return false;
}

static bool isKnownCommsCommand(const String &c) {
  if (c == "HELLO" || c == "HEARTBEAT" || c == "STOP:ALL") return true;
  if (c == "PANIC" || c == "ESTOP" || c == "E-STOP") return true;
  if (c.startsWith("SHOW:") || c.startsWith("AUDIO:") || c.startsWith("AMBIENCE:") || c.startsWith("EMERGENCY:") || c.startsWith("IO:")) return true;
  if (c.startsWith("STATUS:") || c.startsWith("TIME:") || c.startsWith("DMX:") ||
      c.startsWith("PIXEL:") || c.startsWith("NET:") || c.startsWith("E131:") ||
      c.startsWith("STORAGE:")) return true;
  if (c.startsWith("PLUGIN:") || c.startsWith("DESK:IO:")) return true;
  if (c.startsWith("UPDATE:")) return true;
  if (c.startsWith("PRODUCTION:") || c.startsWith("NODE:") || c.startsWith("ESTOP:")) return true;
  if (c.startsWith("WEB/")) return true;
  if (c.startsWith("DIAG:")) return true;
  if (c.startsWith(SHOWDUINO_LEGACY_ROUTE_PREFIX) || c.startsWith("STATE:") ||
      c.startsWith("SNAPSHOT:") || c.startsWith("BOOT:") || c.startsWith("FW:") ||
      c.startsWith(SHOWDUINO_LEGACY_ACK_PREFIX) || c.startsWith("OK:") ||
      c.startsWith(SHOWDUINO_LEGACY_ERR_PREFIX)) {
    return true;
  }
  return false;
}

/* UART echo / Comms-only envelopes must never be executed or answered with
 * ERR:UNKNOWN_COMMAND. A reply storm freezes the Director LVGL desk. */
static bool isInboundTelemetryOrEcho(const String &c) {
  if (c.startsWith(SHOWDUINO_LEGACY_ROUTE_PREFIX)) return true;
  if (c.startsWith("STATE:") || c.startsWith("SNAPSHOT:") || c.startsWith("BOOT:") ||
      c.startsWith("FW:")) {
    return true;
  }
  if (c.startsWith(SHOWDUINO_LEGACY_ACK_PREFIX) || c.startsWith("OK:") ||
      c.startsWith(SHOWDUINO_LEGACY_ERR_PREFIX) || c.startsWith("REJECTED:") ||
      c.startsWith("UNSUPPORTED:")) {
    return true;
  }
  if (c == "READY" || c == SHOWDUINO_LEGACY_SHOWDUINO_STAGE) return true;
  if (c.startsWith("PIXELS:") || c.startsWith("ETHERNET:") || c.startsWith("INPUTS:") ||
      c.startsWith("IO:READY") || c.startsWith("SD:") || c.startsWith("ANNOUNCE:")) {
    return true;
  }
  if (c == "AUDIO:READY" || c == "AUDIO:FAULT") return true;
  if (c.startsWith(SHOWDUINO_LEGACY_STATUS_PREFIX) && c != SHOWDUINO_LEGACY_STATUS_REQUEST) {
    return true;
  }
  return false;
}

static bool commandLooksMalformed(const String &c) {
  if (c.length() == 0 || c.length() > SHOWDUINO_COMMS_CMD_MAX) return true;
  for (unsigned i = 0; i < c.length(); i++) {
    unsigned char ch = (unsigned char)c[i];
    if (ch < 32 || ch > 126) return true;
  }
  return false;
}

static void noteCoprocessorBootBanner() {
  sUartHushUntilMs = millis() + 2000UL;
  sUartNoiseCount++;
}

static void flushUartNoiseLog() {
  if (sUartNoiseCount == 0 || uartHushActive()) return;
  Serial.printf("[COMMS] ignored %u boot/noise line(s) — not Director commands\n",
                (unsigned)sUartNoiseCount);
  sUartNoiseCount = 0;
}

static void noteDirectorDeskSeen() {
  sDirectorPresent = true;
  sDirectorLastDeskMs = millis();
}

static void serviceDirectorPresence() {
  if (!sDirectorPresent) return;
  if ((millis() - sDirectorLastDeskMs) < SHOWDUINO_DIRECTOR_ABSENCE_MS) return;
  sDirectorPresent = false;
  Serial.println("[AUDIO] Director desk absent — next screen HELLO will play BOOT");
}

static void noteCommsValidRx(const String &command) {
  const uint32_t now = millis();
  sCommsLastRxMs = now;
  if (!command.startsWith("DIAG:") && !command.startsWith("NODE:")) sCommsSawDirector = true;
  if (!sCommsLinkUp) {
    sCommsLinkUp = true;
    SD_LOGI("COMMS", sCommsEverUp ? "Link restored" : "Link established");
    sCommsEverUp = true;
    SD_LOGT("COMMS", "RX: %s", command.c_str());
    return;
  }
  if (command == "HEARTBEAT" || command == "DIAG:PING" || command == "DIAG:PONG") {
    SD_LOGT("COMMS", "RX: %s", command.c_str());
    return;
  }
  if (command.startsWith("NODE:")) {
    /* AudioNodeLink / LampNodeLink print change-only INFO; raw packet is TRACE. */
    SD_LOGT("COMMS", "RX: %s", command.c_str());
    return;
  }
  SD_LOGT("COMMS", "RX: %s", command.c_str());
  if (!(command.startsWith("STATUS:") || command.startsWith("TIME:") ||
        command.startsWith("STATE:") || command.startsWith("SNAPSHOT:") ||
        command.startsWith("OK:") || command.startsWith("ACK:") ||
        command == "HELLO")) {
    SD_LOGD("COMMS", "RX cmd: %s", command.c_str());
  }
}

void serviceCommsLink() {
  if (!sCommsUartReady || !sCommsLinkUp) return;
  if ((millis() - sCommsLastRxMs) < SHOWDUINO_COMMS_LINK_TIMEOUT_MS) return;
  sCommsLinkUp = false;
  SD_LOGW("COMMS", "Link lost");
}

bool sendToDirector(const String &message) {
  if (!sCommsUartReady || uartHushActive()) {
    return false;
  }
  Serial1.println(message);
  const bool quiet =
      message == "OK:HEARTBEAT" ||
      message.startsWith(SHOWDUINO_LEGACY_TIME_PREFIX) ||
      message.startsWith("STATE:") ||
      message.startsWith("SNAPSHOT:") ||
      message.startsWith("FW:") ||
      message == "READY" ||
      message == SHOWDUINO_LEGACY_SHOWDUINO_STAGE;
  if (quiet) {
    SD_LOGT("COMMS", "TX: %s", message.c_str());
  } else {
    SD_LOGT("COMMS", "TX: %s", message.c_str());
    if (message.startsWith("ERR:") || message.startsWith("REJECTED:") ||
        message.startsWith("UNSUPPORTED:")) {
      SD_LOGW("P4", "%s", message.c_str());
    } else if (!(message.startsWith("ACK:") || message.startsWith("OK:") ||
                 message.startsWith("PIXELS:") || message.startsWith("AUDIO:") ||
                 message.startsWith("ETHERNET:") || message.startsWith("SD:") ||
                 message.startsWith("INPUTS:") || message.startsWith("DMX:") ||
                 message.startsWith("E131:"))) {
      SD_LOGD("COMMS", "TX event: %s", message.c_str());
    }
  }
  return true;
}

static void sendToDirectorC(const char *line) {
  if (line && line[0]) sendToDirector(String(line));
}

bool stageCommsUartReady() { return sCommsUartReady; }
bool stageCommsLinkUp() { return sCommsLinkUp; }
bool stageCommsEverUp() { return sCommsEverUp; }
uint32_t stageCommsLastRxMs() { return sCommsLastRxMs; }
bool stageCommsSawDirectorTraffic() { return sCommsSawDirector; }

void stageCommsSendLine(const char *line) {
  if (!sCommsUartReady || !line || !line[0]) return;
  Serial1.println(line);
  Serial1.flush();
}

void stageDiagDispatchLocal(const char *cmd) {
  if (!cmd) return;
  handleCommand(String(cmd), CommandSource::LocalUsb);
}

bool stageWebDispatchCommand(const char *cmd, String *repliesOut) {
  if (!cmd || !cmd[0]) return false;
  sWebReplySink = repliesOut;
  handleCommand(String(cmd), CommandSource::Comms);
  sWebReplySink = nullptr;
  return true;
}

bool stageEstopDebouncedAsserted() {
  return emergencyInputLoopOpen();
}

/* ACK / ERR / STATUS replies for the requester. State broadcasts still use sendToDirector. */
static void sendCommandReply(const String &message) {
  if (sWebReplySink) {
    if (sWebReplySink->length() > 0) *sWebReplySink += '\n';
    *sWebReplySink += message;
  }
  if (sCmdSource == CommandSource::LocalUsb) {
    Serial.print("[CONSOLE] ");
    Serial.println(message);
    return;
  }
  sendToDirector(message);
}

void triggerEmergency(EmergencySource source) {
  // Capture assertions during boot; defer uninitialised subsystem calls.
  if (!sBootComplete) {
    if (!emergencyLocked) {
      emergencyLocked = true;
      sBootEmergencySource = source;
      sLatchPersisted = persistEmergencyRecord(true);
    }
    emergencyInputNoteAssertion();
    emergencyPixelsSetWhite();
    return;
  }
  const bool already = sEmergencyApplied;
  const int gpioRaw =
#if SHOWDUINO_ESTOP_GPIO >= 0
      digitalRead(SHOWDUINO_ESTOP_GPIO);
#else
      -1;
#endif

  if (source == EmergencySource::Physical) {
    Serial.println("[ESTOP] Physical emergency triggered");
    Serial.printf("[ESTOP] TRIGGER source=PHYSICAL gpio=%d stable=%d latch=%s\n",
                  gpioRaw, emergencyInputStableOpen(), already ? "ACTIVE" : "CLEAR");
  } else if (source == EmergencySource::LocalUsb) {
    Serial.println("[ESTOP] Local USB emergency triggered");
    Serial.printf("[ESTOP] TRIGGER source=USB gpio=%d latch=%s cmd=EMERGENCY:STOP\n",
                  gpioRaw, already ? "ACTIVE" : "CLEAR");
  } else if (source == EmergencySource::Wireless) {
    Serial.println("[ESTOP] Wireless Emergency Node triggered");
    Serial.printf("[ESTOP] TRIGGER source=WIRELESS gpio=%d latch=%s\n",
                  gpioRaw, already ? "ACTIVE" : "CLEAR");
  } else if (source == EmergencySource::NodeLoss) {
    Serial.println("[ESTOP] Repeated node loss triggered");
    Serial.printf("[ESTOP] TRIGGER source=NODE_LOSS gpio=%d latch=%s\n",
                  gpioRaw, already ? "ACTIVE" : "CLEAR");
  } else {
    Serial.println("[ESTOP] Remote emergency triggered");
    Serial.printf("[ESTOP] TRIGGER source=REMOTE gpio=%d latch=%s cmd=EMERGENCY:STOP\n",
                  gpioRaw, already ? "ACTIVE" : "CLEAR");
  }

  if (source != EmergencySource::Physical) {
    emergencyInputNoteAssertion();
    if (emergencyInputTakeClearSuperseded()) {
      notifyPendingClearSuperseded();
    }
  }

  if (already) {
    Serial.println("[ESTOP] already latched — extra trigger recorded, outputs unchanged");
    stageLogEmergency("ACTIVATE_IGNORED", "already latched");
    return;
  }

  stageLogEmergency("ACTIVATE",
                    source == EmergencySource::Physical ? "source=physical" :
                    source == EmergencySource::LocalUsb ? "source=usb" :
                    source == EmergencySource::Wireless ? "source=wireless" :
                    source == EmergencySource::NodeLoss ? "source=node-loss" : "source=remote");

  emergencyLocked = true;
  sEmergencyApplied = true;
  if (source == EmergencySource::Physical) {
    gEmergencySourceId = 2;
  } else if (source == EmergencySource::LocalUsb) {
    gEmergencySourceId = 3;
  } else if (source == EmergencySource::Wireless) {
    gEmergencySourceId = 4;
  } else if (source == EmergencySource::NodeLoss) {
    gEmergencySourceId = 5; /* repeated node loss (AUD-C01) */
  } else {
    gEmergencySourceId = 1; /* director / comms */
  }
  gEngine.emergency = EmergencyState::Active;
  gEngine.show = ShowRuntimeState::Emergency;
  showEngineBump(gEngine);

  Serial.println("[ESTOP] EMERGENCY ACTIVE");
  showduino_log_emergency(true);
  Serial.printf("[ESTOP] source_id=%u emergency_pixels=%s show_pixels=%s audio_wav=%s\n",
                (unsigned)gEmergencySourceId,
                emergencyPixelsReady() ? "ready" : "not-ready",
                showPixelsReady() ? "ready" : "not-ready",
                stageAudioStatus().wavPresent ? "present" : "missing");

  stageAudioStopShow();
  stageAmbienceOnEmergency(true);
  audioNodeLinkOnEmergency(true);
  lampNodeLinkOnEmergency(true);
  pixelNodeLinkOnEmergency(true);
  mosfetNodeLinkOnEmergency(true);
  emergencyNodeLinkOnEmergency(true);
  gRuntime.onEmergencyStop(millis(), &gEngine);

  /* Hard Showduino rule: every pixel-capable local output goes bright white. */
  emergencyPixelsSetWhite();
  showPixelsOnEmergency(true);
  statusLedWrite(HIGH);
  pluginBusOnEmergency();
  showduinoIOOnEmergency(true);
  // Apply safe outputs first, then persist; retry failures while latched.
  if (!sLatchPersisted) sLatchPersisted = persistEmergencyRecord(true);
  sLatchRetryMs = millis();

  sendToDirector(SHOWDUINO_LEGACY_STATUS_ELOCKED);
  sendToDirector(String(SHOWDUINO_WIRE_STATE_EMERGENCY_PREFIX) + SHOWDUINO_WIRE_EMERGENCY_ACTIVE);
  sendToDirector(String(SHOWDUINO_WIRE_STATE_SHOW_PREFIX) + SHOWDUINO_WIRE_SHOW_EMERGENCY);
  Serial.println("[ESTOP] notified Director STATE:EMERGENCY:ACTIVE");

  if (!stageAudioStartEmergency()) {
    Serial.println("[ESTOP] Emergency audio failed — latch remains active");
    Serial.println("[ESTOP] WARNING: Emergency audio unavailable");
    Serial.println("[ESTOP] Emergency safety state remains operational");
  } else {
    Serial.println("[ESTOP] Emergency audio looping");
  }
}

void triggerEmergencyWireless() {
  triggerEmergency(EmergencySource::Wireless);
}

static void notifyPendingClearSuperseded() {
  Serial.println("[ESTOP] Clear request cancelled — new emergency assertion");
  stageLogEmergency("CLEAR_SUPERSEDED", "new assertion");
  sendToDirector(SHOWDUINO_LEGACY_EMERGENCY_CLEAR_REJECTED_SUPERSEDED);
  sendToDirector(SHOWDUINO_LEGACY_EMERGENCY_CLEAR_EXPIRED);
}

static void rejectEmergencyClear(const char *code, const char *detail) {
  String line = String(SHOWDUINO_LEGACY_EMERGENCY_CLEAR_REJECTED_PREFIX) + code;
  sendCommandReply(line);
  if (strcmp(code, "BUTTON_ACTIVE") == 0) {
    sendCommandReply(SHOWDUINO_LEGACY_ERR_ESTOP_HELD);
    Serial.println("[ESTOP] Clear rejected — button asserted");
  }
  Serial.printf("[ESTOP] Clear confirm rejected: %s\n", detail ? detail : code);
  stageLogEmergency("CLEAR_REJECT", code);
}

static bool applyEmergencyClear() {
  if (physicalEstopAssertedNow()
#if SHOWDUINO_ESTOP_GPIO >= 0
      || digitalRead(SHOWDUINO_ESTOP_GPIO) == SHOWDUINO_ESTOP_ASSERTED_LEVEL
#endif
      ) {
    rejectEmergencyClear("BUTTON_ACTIVE", "button asserted during clear");
    return false;
  }
  if (!persistEmergencyRecord(false)) {
    sLatchPersisted = false;
    rejectEmergencyClear("STORAGE", "persistent clear not verified");
    return false;
  }
#if SHOWDUINO_ESTOP_GPIO >= 0
  if (digitalRead(SHOWDUINO_ESTOP_GPIO) == SHOWDUINO_ESTOP_ASSERTED_LEVEL) {
    sLatchPersisted = persistEmergencyRecord(true);
    rejectEmergencyClear("BUTTON_ACTIVE", "button asserted during NVS write");
    return false;
  }
#endif
  sLatchPersisted = false;
  sEmergencyApplied = false;
  Serial.println("[ESTOP] CLEAR authorised — releasing latch");
  emergencyInputCancelClear();
  stageAudioStopEmergency();
  emergencyLocked = false;
  gEmergencySourceId = 0;
  gEngine.emergency = EmergencyState::Clear;
  showEngineBump(gEngine);

  /* Signage returns to locator green. Show FX never auto-resume after emergency. */
  emergencyPixelsSetNormal();
  showPixelsOnEmergency(false);
  statusLedWrite(LOW);
  /* Latch wire first so Director unlocks before the runtime mirror arrives. */
  sendCommandReply(SHOWDUINO_LEGACY_STATUS_ECLEARED);
  if (sCmdSource == CommandSource::LocalUsb) {
    sendToDirector(SHOWDUINO_LEGACY_STATUS_ECLEARED);
  }
  sendToDirector(String(SHOWDUINO_WIRE_STATE_EMERGENCY_PREFIX) + SHOWDUINO_WIRE_EMERGENCY_CLEAR);
  stageAmbienceOnEmergency(false);
  audioNodeLinkOnEmergency(false);
  lampNodeLinkOnEmergency(false);
  pixelNodeLinkOnEmergency(false);
  mosfetNodeLinkOnEmergency(false);
  emergencyNodeLinkOnEmergency(false);
  showduinoIOOnEmergency(false);
  gRuntime.onEmergencyCleared(millis(), &gEngine);
  Serial.println("[ESTOP] Emergency cleared");
  showduino_log_emergency(false);
  Serial.println("[SHOW] Returning to safe idle state");
  stageLogEmergency("CLEAR_SUCCESS", "latch released");
  return true;
}

void clearEmergencyStop() {
  /* USB / diagnostics maintenance path. Still refuses a physically open loop. */
  if (physicalEstopAssertedNow()) {
    const int raw = emergencyInputRawGpio();
    Serial.printf("[ESTOP] Clear rejected: physical emergency button still asserted (gpio=%d stable=%d)\n",
                  raw, emergencyInputStableOpen());
    sendCommandReply(SHOWDUINO_LEGACY_ERR_ESTOP_HELD);
    if (!emergencyLocked) {
      triggerEmergency(EmergencySource::Physical);
    } else if (sCmdSource != CommandSource::LocalUsb) {
      sendToDirector(SHOWDUINO_LEGACY_STATUS_ELOCKED);
      sendToDirector(String(SHOWDUINO_WIRE_STATE_EMERGENCY_PREFIX) + SHOWDUINO_WIRE_EMERGENCY_ACTIVE);
    }
    return;
  }

  if (!emergencyLocked) {
    Serial.println("[ESTOP] CLEAR ignored — latch already clear");
    sendCommandReply(SHOWDUINO_LEGACY_STATUS_ECLEARED);
    if (sCmdSource != CommandSource::LocalUsb) {
      sendToDirector(String(SHOWDUINO_WIRE_STATE_EMERGENCY_PREFIX) + SHOWDUINO_WIRE_EMERGENCY_CLEAR);
    }
    return;
  }

  applyEmergencyClear();
}

static void handleEmergencyClearRequest() {
  const uint32_t now = millis();
  Serial.println("[ESTOP] Clear requested by Director");
  const int rc = emergencyInputBeginDirectorClear(now);
  if (rc == SHOWDUINO_ESTOP_CLEAR_ERR_NOT_LATCHED) {
    rejectEmergencyClear("NOT_LATCHED", "emergency not latched");
    return;
  }
  if (rc == SHOWDUINO_ESTOP_CLEAR_ERR_BUTTON_ACTIVE) {
    rejectEmergencyClear("BUTTON_ACTIVE", "button still active");
    if (sCmdSource != CommandSource::LocalUsb) {
      sendToDirector(SHOWDUINO_LEGACY_STATUS_ELOCKED);
      sendToDirector(String(SHOWDUINO_WIRE_STATE_EMERGENCY_PREFIX) + SHOWDUINO_WIRE_EMERGENCY_ACTIVE);
    }
    return;
  }
  if (rc != SHOWDUINO_ESTOP_CLEAR_OK) {
    rejectEmergencyClear("NO_REQUEST", "clear request failed");
    return;
  }

  Serial.println("[ESTOP] Clear confirmation pending");
  stageLogEmergency("CLEAR_REQUEST", "director");
  sendToDirector(SHOWDUINO_LEGACY_EMERGENCY_CLEAR_REQUEST);
}

static void handleEmergencyClearConfirm() {
  const uint32_t now = millis();
  const int rc = emergencyInputConfirmDirectorClear(now);
  if (rc == SHOWDUINO_ESTOP_CLEAR_ERR_NOT_LATCHED) {
    rejectEmergencyClear("NOT_LATCHED", "emergency not latched");
    return;
  }
  if (rc == SHOWDUINO_ESTOP_CLEAR_ERR_NO_REQUEST) {
    rejectEmergencyClear("NO_REQUEST", "no pending clear request");
    return;
  }
  if (rc == SHOWDUINO_ESTOP_CLEAR_ERR_TIMEOUT) {
    rejectEmergencyClear("TIMEOUT", "clear request timed out");
    return;
  }
  if (rc == SHOWDUINO_ESTOP_CLEAR_ERR_SUPERSEDED) {
    rejectEmergencyClear("SUPERSEDED", "new emergency assertion");
    sendToDirector(SHOWDUINO_LEGACY_STATUS_ELOCKED);
    sendToDirector(String(SHOWDUINO_WIRE_STATE_EMERGENCY_PREFIX) + SHOWDUINO_WIRE_EMERGENCY_ACTIVE);
    return;
  }
  if (rc == SHOWDUINO_ESTOP_CLEAR_ERR_BUTTON_ACTIVE) {
    rejectEmergencyClear("BUTTON_ACTIVE", "button still active");
    if (sCmdSource != CommandSource::LocalUsb) {
      sendToDirector(SHOWDUINO_LEGACY_STATUS_ELOCKED);
      sendToDirector(String(SHOWDUINO_WIRE_STATE_EMERGENCY_PREFIX) + SHOWDUINO_WIRE_EMERGENCY_ACTIVE);
    }
    return;
  }
  if (rc != SHOWDUINO_ESTOP_CLEAR_OK) {
    rejectEmergencyClear("NO_REQUEST", "clear confirm failed");
    return;
  }

  Serial.println("[ESTOP] Clear confirmed");
  if (applyEmergencyClear()) sendCommandReply(SHOWDUINO_LEGACY_EMERGENCY_CLEAR_OK);
}

static void handleEmergencyClearCancel() {
  emergencyInputCancelClear();
  Serial.println("[ESTOP] Clear request cancelled");
  sendCommandReply("EMERGENCY:CLEAR_CANCELLED");
}

void sendCapabilities() {
  sendCommandReply("SHOWDUINO_STAGE_ENGINE");
  sendCommandReply(String("FW:") + SHOWDUINO_P4_FIRMWARE_VERSION);
  /* Minimal version handshake (correspondence audit): Director checks this
   * and warns on mismatch instead of failing as silent link-down. */
  sendCommandReply("PROTO:1");
  sendCommandReply("DMX:PLANNED");
  sendCommandReply(showPixelsReady() ? "PIXELS:READY" : "PIXELS:FAULT");
  sendCommandReply(showNetworkLive().hasIp ? "ETHERNET:ONLINE" : "ETHERNET:OFFLINE");
  sendCommandReply(String("E131:") + e131RxStateName(e131ReceiverStatus().state));
  sendCommandReply(stageAudioStatus().codecReady ? "AUDIO:READY" : "AUDIO:FAULT");
  sendCommandReply("IO:READY:2");
  sendCommandReply(String("SD:") + stageStoreStateName());
  sendCommandReply(stageTimeSynced() ? "TIME:READY" : "TIME:UNSYNCED");
  sendCommandReply("READY");
}

static void printLocalConsoleStatus() {
  const StageAudioStatus &audio = stageAudioStatus();
  const char *prod = gRuntime.rt.showName[0] ? gRuntime.rt.showName : "(none)";
  Serial.printf("[CONSOLE] runtime=%s production=%s emergency=%s btn=%s locate_hold=%s pending_clear=%s\n",
                showStateName(gRuntime.rt.state),
                prod,
                emergencyLocked ? "ACTIVE" : "CLEAR",
                emergencyInputLoopOpen() ? "PRESSED" : "RELEASED",
                emergencyInputLocateHoldActive() ? "YES" : "NO",
                emergencyInputPendingClearValid(millis()) ? "YES" : "NO");
#if SHOWDUINO_ESTOP_GPIO >= 0
  Serial.printf("[CONSOLE] gpio25=%s stable=%s comms=%s director=%s\n",
                emergencyInputLoopOpen() ? "PRESSED" : "RELEASED",
                (emergencyInputStableOpen() > 0) ? "PRESSED" : "RELEASED",
                sCommsLinkUp ? "ALIVE" : "DOWN",
                sCommsSawDirector ? "ONLINE" : "not-seen");
#else
  Serial.printf("[CONSOLE] gpio25=unassigned comms=%s director=%s\n",
                sCommsLinkUp ? "ALIVE" : "DOWN",
                sCommsSawDirector ? "ONLINE" : "not-seen");
#endif
  char iso[24];
  stageTimeIso(iso, sizeof(iso));
  Serial.printf("[CONSOLE] rtc=%s source=%s %s\n",
                stageTimeHealth(), stageTimeSource(), iso);
  Serial.printf("[CONSOLE] sd=%s sysaudio=%s current=%s emergency_wav=%s plugins=%u\n",
                stageStoreStateName(),
                audio.healthName,
                audio.currentName,
                audio.wavPresent ? "present" : "missing",
                (unsigned)pluginBusInstanceCount());
  Serial.printf("[CONSOLE] emergencyPixels=%s showPixels=%s showPixelCount=%u showBrightness=%u\n",
                emergencyPixelsReady() ? "READY" : "FAULT",
                showPixelsReady() ? "READY" : "FAULT",
                (unsigned)showPixelsCount(),
                (unsigned)showPixelsGlobalBrightness());
}

void sendStatus() {
  sendCommandReply(SHOWDUINO_WIRE_SNAPSHOT_BEGIN);
  sendCommandReply(emergencyLocked ? SHOWDUINO_LEGACY_STATUS_ELOCKED : "STATUS:READY");
  sendCommandReply(String(SHOWDUINO_WIRE_STATE_EMERGENCY_PREFIX) +
                   (emergencyLocked ? SHOWDUINO_WIRE_EMERGENCY_ACTIVE : SHOWDUINO_WIRE_EMERGENCY_CLEAR));
  sendCommandReply(String(SHOWDUINO_WIRE_STATE_SHOW_PREFIX) + showRuntimeWire(gEngine.show));
  sendCommandReply(SHOWDUINO_WIRE_SNAPSHOT_END);
  audioNodeLinkPublishToDirector();
  lampNodeLinkPublishToDirector();
  pixelNodeLinkPublishToDirector();
  mosfetNodeLinkPublishToDirector();
  showduinoIOPublishState();
  {char reply[240];stageAmbienceHandleCommand("AMBIENCE:STATUS",reply,sizeof(reply));sendCommandReply(reply);}
  {
    char timeWire[96];
    if (stageTimeFormatDirectorWire(timeWire, sizeof(timeWire))) {
      sendCommandReply(timeWire);
    }
  }
  gRuntime.handleStateQuery();
  if (sCmdSource == CommandSource::LocalUsb) {
    printLocalConsoleStatus();
  }
}

static void sendProductionError(const char *operation, ProductionStoreResult result) {
  String response = "PRODUCTION:";
  response += operation;
  response += ":ERROR:";
  response += productionStoreResultName(result);
  sendCommandReply(response);
}

// Runtime readiness is derived from actual compiled commands, not optional
// hardware listed in an authoring project. Local P4 cues need no radio peer.
static bool showCueNodeReady(const char *command, char *reason, size_t reasonLen) {
  auto fail = [&](const char *family, const char *id = nullptr) -> bool {
    if (id && id[0]) snprintf(reason, reasonLen, "NODE_NOT_READY:%s:%s", family, id);
    else snprintf(reason, reasonLen, "NODE_NOT_READY:%s", family);
    return false;
  };
  auto prefix = [&](const char *p) { return strncmp(command, p, strlen(p)) == 0; };
  auto copyId = [](const char *start, char *id, size_t cap) {
    const char *end = strchr(start, ':');
    if (!end || end == start || (size_t)(end - start) >= cap) return false;
    memcpy(id, start, end - start); id[end - start] = '\0'; return true;
  };
  if (prefix("AUDIO:NODE:")) {
    const auto &node = audioNodeLinkStatus();
    if (!sCommsLinkUp || !node.online) return fail("AUDIO");
    if (prefix("AUDIO:NODE:PIXEL:")) {
      if (!node.pixelReady || node.pixelEmergency) return fail("AUDIO_PIXEL");
    } else if (!node.executionReady) return fail("AUDIO_EXECUTION_SESSION");
    return true;
  }
  if (prefix("PIXEL:NODE:")) {
    char id[SHOWDUINO_PIXEL_ID_MAX + 1] = {};
    if (!copyId(command + strlen("PIXEL:NODE:"), id, sizeof(id))) return fail("PIXEL");
    const auto *node = pixelNodeLinkFind(id);
    return (sCommsLinkUp && node && node->online && node->initialised &&
            strcmp(node->state, "EMERGENCY") != 0) || fail("PIXEL", id);
  }
  if (prefix("MOSFET:NODE:")) {
    char id[SHOWDUINO_MOSFET_ID_MAX + 1] = {};
    if (!copyId(command + strlen("MOSFET:NODE:"), id, sizeof(id))) return fail("MOSFET");
    const auto *node = mosfetNodeLinkFind(id);
    return (sCommsLinkUp && node && node->online && node->owned && !node->emergency) ||
           fail("MOSFET", id);
  }
  if (prefix("LAMP:NODE:") || prefix("LAMP:")) {
    const auto &node = lampNodeLinkStatus();
    if (!sCommsLinkUp || !node.online || strcmp(node.state, "EMERGENCY") == 0)
      return fail("LAMP");
    if (prefix("LAMP:NODE:LAMP-")) {
      char id[sizeof(node.logicalId)] = {};
      if (!copyId(command + strlen("LAMP:NODE:"), id, sizeof(id)) ||
          strcmp(id, strncmp(node.logicalId, "ID:", 3) == 0 ? node.logicalId + 3 : node.logicalId) != 0) return fail("LAMP", id);
    }
    return true;
  }
  if (prefix("ESTOP:NODE:") || prefix("EMERGENCY:NODE:")) {
    const char *target = command + (prefix("ESTOP:NODE:") ? strlen("ESTOP:NODE:") : strlen("EMERGENCY:NODE:"));
    const EmergencyNodeStatus *node = nullptr;
    if (strncmp(target, "PIXEL:", 6) == 0) {
      // Match the link handler: the first online pixel-capable emergency peer.
      for (uint8_t i = 0; i < SHOWDUINO_EMERGENCY_NODE_MAX_NODES; ++i) {
        const auto *candidate = emergencyNodeLinkSlot(i);
        if (candidate && candidate->online && candidate->pixelCapable) {
          node = candidate; break;
        }
      }
    } else {
      char id[SHOWDUINO_EMERGENCY_ID_MAX + 1] = {};
      if (!copyId(target, id, sizeof(id))) return fail("ESTOP_PIXEL");
      node = emergencyNodeLinkFind(id);
    }
    return (sCommsLinkUp && node && node->online && node->pixelReady &&
            !node->pixelEmergency && !node->latched && !node->inputOpen) ||
           fail("ESTOP_PIXEL");
  }
  return true;
}

// Normal lifecycle only. Never overwrite the emergency white-pixel override.
// Remote shutdown is dispatched best-effort until AUD-C01 adds delivery ACKs.
static void showResetOutputs(const char *reason) {
  if (emergencyLocked) return;
  sAudioReceiptFailureSeen = audioNodeLinkStatus().executionReceiptFailures;
  stageAudioStopShow();
  stageAmbienceStop();
  showPixelsBlackout();
  mosfetNodeLinkAllOff(reason);
  showduinoIOAllOff(reason);
  char reply[180] = {};
  if (audioNodeLinkStatus().online) {
    audioNodeLinkHandleCommand("AUDIO:NODE:STOP", reply, sizeof(reply));
    if (audioNodeLinkStatus().pixelCapable)
      audioNodeLinkHandleCommand("AUDIO:NODE:PIXEL:BLACKOUT", reply, sizeof(reply));
  }
  if (lampNodeLinkStatus().online)
    lampNodeLinkHandleCommand("LAMP:NODE:EXTINGUISH", reply, sizeof(reply));
  for (uint8_t i = 0; i < SHOWDUINO_PIXEL_NODE_MAX_NODES; ++i) {
    const auto *node = pixelNodeLinkSlot(i);
    if (!node || !node->used || !node->online) continue;
    char off[64]; snprintf(off, sizeof(off), "PIXEL:NODE:%s:BLACKOUT", node->id);
    pixelNodeLinkHandleCommand(off, reply, sizeof(reply));
  }
  for (uint8_t i = 0; i < SHOWDUINO_EMERGENCY_NODE_MAX_NODES; ++i) {
    const auto *node = emergencyNodeLinkSlot(i);
    if (!node || !node->used || !node->online || !node->pixelCapable) continue;
    char off[64]; snprintf(off, sizeof(off), "ESTOP:NODE:%s:PIXEL:BLACKOUT", node->id);
    emergencyNodeLinkHandleCommand(off, reply, sizeof(reply));
  }
  Serial.printf("[SHOW] Normal output reset dispatched (%s)\n", reason);
}

// AUD-H02: deploy-time audio validation. Checks one compiled cue's Audio
// Node PLAY/LOOP file against the node's inventory cache. Returns 1 when
// the file is known (or the cue is not an asset start), 0 when the node
// is offline or its scan is incomplete (nothing can be proven - the
// caller warns instead of refusing), and -1 with the missing file in
// missing[] when the scan is complete and the file is absent. Ambience
// files are P4-local and are not covered here - that is a flagged
// follow-up.
static int audioFileKnown(const char *command, char *missing, size_t missingLen) {
  const auto &node = audioNodeLinkStatus();
  if (!node.online) return 0;
  char file[SHOWDUINO_AUDIO_REL_MAX + 1];
  if (!showduino_audio_timeline_file(command, file, sizeof(file))) return 1;
  if (audioNodeLinkInventoryKnown(file)) return 1;
  if (!node.inventoryScanComplete) return 0;
  if (missing && missingLen) {
    strncpy(missing, file, missingLen - 1);
    missing[missingLen - 1] = '\0';
  }
  return -1;
}

// Scans the committed timeline (SHOW:START, SHOW:STARTAT, TL:END hooks).
static int audioTimelineFilesKnown(char *missing, size_t missingLen) {
  for (uint16_t i = 0; i < gRuntime.timeline.cueTotal(); ++i) {
    const TimelineCue *cue = gRuntime.timeline.cueAt(i);
    if (!cue) continue;
    const int known = audioFileKnown(cue->command, missing, missingLen);
    if (known != 1) return known;
  }
  return 1;
}

// Scans a staged-but-uncommitted package (PRODUCTION:LOAD hook). The
// committed timeline still holds the previous production until
// handleTlEnd runs, so the package's own cues must be checked.
static int audioPackageFilesKnown(const ProductionPackage &package, char *missing,
                                  size_t missingLen) {
  for (uint16_t i = 0; i < package.timeline.cueCount; ++i) {
    const int known = audioFileKnown(package.cues[i].command, missing, missingLen);
    if (known != 1) return known;
  }
  return 1;
}

static void handleProductionCommand(const String &command) {
  const uint32_t now = millis();

  if (command == "PRODUCTION:LIST") {
    if (!sProductionStoreReady) {
      sendProductionError("LIST", ProductionStoreResult::StorageUnavailable);
      return;
    }
    if (!gProductionStore.scan()) {
      sendProductionError("LIST", ProductionStoreResult::IoError);
      return;
    }
    sendCommandReply(String("PRODUCTION:LIST:BEGIN:") + gProductionStore.count());
    for (uint8_t i = 0; i < gProductionStore.count(); ++i) {
      const ProductionManifest *manifest = gProductionStore.at(i);
      if (!manifest) continue;
      sendCommandReply(String("PRODUCTION:ITEM:") + manifest->productionId);
    }
    sendCommandReply("PRODUCTION:LIST:END");
    return;
  }

  if (command == "PRODUCTION:STATUS") {
    if (!sProductionStoreReady) {
      sendCommandReply("PRODUCTION:STATUS:STORAGE_UNAVAILABLE");
    } else if (!gProductionStore.hasLoaded()) {
      sendCommandReply("PRODUCTION:STATUS:NONE");
    } else {
      sendCommandReply(String("PRODUCTION:STATUS:LOADED:") +
                       gProductionStore.loaded().productionId);
    }
    return;
  }

  if (command == "PRODUCTION:UNLOAD") {
    if (emergencyLocked) {
      sendCommandReply("PRODUCTION:UNLOAD:ERROR:EMERGENCY_ACTIVE");
      return;
    }
    if (gRuntime.handleUnload(now, &gEngine)) {
      gProductionStore.unload();
      Serial.println("[PRODUCTION] Unloaded");
      sendCommandReply("PRODUCTION:UNLOAD:OK");
    }
    return;
  }

  if (command.startsWith("PRODUCTION:LOAD:")) {
    if (emergencyLocked) {
      sendCommandReply("PRODUCTION:LOAD:ERROR:EMERGENCY_ACTIVE");
      return;
    }
    if (!sProductionStoreReady) {
      sendProductionError("LOAD", ProductionStoreResult::StorageUnavailable);
      stageAudioPlay(SystemSound::Error);
      return;
    }
    if (gRuntime.rt.state == SHOW_STATE_RUNNING ||
        gRuntime.rt.state == SHOW_STATE_PAUSED ||
        gRuntime.rt.state == SHOW_STATE_EMERGENCY_STOP) {
      sendCommandReply("PRODUCTION:LOAD:ERROR:BUSY");
      return;
    }

    String id = command.substring(strlen("PRODUCTION:LOAD:"));
    id.trim();
    ProductionPackage package{};
    ProductionStoreResult result = gProductionStore.load(id.c_str(), &package);
    if (result != ProductionStoreResult::Ok) {
      Serial.printf("[PRODUCTION] ERROR: %s (%s)\n",
                    productionStoreResultName(result), gProductionStore.lastError());
      sendProductionError("LOAD", result);
      gProductionStore.release(&package);
      stageAudioPlay(SystemSound::Error);
      return;
    }

    /* The TimelineEngine stages a replacement buffer. The active production is
       left untouched unless every validated cue reaches the new buffer. */
    if (!gRuntime.handleTlBegin(false)) {
      gProductionStore.release(&package);
      sendProductionError("LOAD", ProductionStoreResult::NoMemory);
      stageAudioPlay(SystemSound::Error);
      return;
    }
    bool staged = true;
    for (uint16_t i = 0; i < package.timeline.cueCount; ++i) {
      if (!gRuntime.handleTlCue(package.cues[i].timeMs, package.cues[i].command)) {
        staged = false;
        break;
      }
    }
    // AUD-H02: refuse the load when the staged timeline references an
    // audio file the node does not have (scan complete). When the node
    // is offline or its scan is incomplete, warn and load anyway - the
    // SHOW:START check below is the last gate.
    if (staged) {
      char missingFile[SHOWDUINO_AUDIO_REL_MAX + 1] = "";
      const int audioKnown = audioPackageFilesKnown(package, missingFile, sizeof(missingFile));
      if (audioKnown < 0) {
        gRuntime.abortTimelineLoad();
        gProductionStore.release(&package);
        Serial.printf("[PRODUCTION] ERROR: audio file missing on Audio Node: %s\n", missingFile);
        sendCommandReply(String("PRODUCTION:LOAD:ERROR:AUDIO_MISSING:") + missingFile);
        stageAudioPlay(SystemSound::Error);
        return;
      }
      if (audioKnown == 0) {
        Serial.println("[PRODUCTION] WARNING: Audio Node inventory incomplete - audio files not verified");
        sendCommandReply("PRODUCTION:LOAD:WARNING:AUDIO_UNVERIFIED");
      }
    }
    if (!staged || !gRuntime.handleTlEnd(now, &gEngine, package.manifest.name, false)) {
      gRuntime.abortTimelineLoad();
      gProductionStore.release(&package);
      Serial.println("[PRODUCTION] ERROR: timeline commit failed");
      sendProductionError("LOAD", ProductionStoreResult::NoMemory);
      stageAudioPlay(SystemSound::Error);
      return;
    }

    gProductionStore.markLoaded(package.manifest);
    String loadedId = package.manifest.productionId;
    uint16_t cueCount = package.timeline.cueCount;
    gProductionStore.release(&package);
    stageConfigSetLastProduction(loadedId.c_str());
    stageLogWrite(StageLogChannel::Production, "INFO", "production loaded");
    Serial.printf("[TIMELINE] %u cues loaded\n", (unsigned)cueCount);
    Serial.println("[PRODUCTION] Load complete");
    sendCommandReply(String("PRODUCTION:LOAD:OK:") + loadedId);
    /* Production load has fully finished (not merely accepted). */
    stageAudioPlay(SystemSound::Complete);
    return;
  }

  sendCommandReply("PRODUCTION:ERROR:UNKNOWN_COMMAND");
}

// Only the P4 may acknowledge a staged cue. A duplicate never appends again.
static void cancelIndexedTimeline() {
  if (sIndexedTimeline.active) gRuntime.abortTimelineLoad();
  sIndexedTimeline.cancel();
}

static bool handleIndexedTimeline(const String &command, uint32_t now) {
  using namespace ShowduinoTimelineTransfer;
  if (!(command.startsWith("SHOW:TL:B:") || command.startsWith("SHOW:TL:I:") ||
        command.startsWith("SHOW:TL:E:") || command.startsWith("SHOW:TL:A:"))) return false;
  Packet p;
  if (!parse(command.c_str(), p)) {
    sendCommandReply("ERR:SHOW:TL:INDEXED_FRAME"); return true;
  }
  if (sIndexedTimeline.expired(now)) cancelIndexedTimeline();
  auto &session = sIndexedTimeline;
  if (p.kind == 'A') {
    if (session.active && p.session == session.id) cancelIndexedTimeline();
    return true;
  }
  if (emergencyLocked || gMaintenanceMode) {
    cancelIndexedTimeline();
    sendCommandReply("REJECTED:SHOW:TIMELINE_LOCKED"); return true;
  }
  char reply[64];
  if (p.kind == 'B') {
    if (session.sameBegin(p) && session.received == 0) {
      session.touched = now;
    } else if (session.active || p.session == session.id || !gRuntime.handleTlBegin(false)) {
      sendCommandReply("REJECTED:SHOW:TIMELINE_BUSY"); return true;
    } else {
      session.open(p, now);
    }
    ack(reply, sizeof(reply), 'B', session.id, 0, session.hash);
  } else if (p.kind == 'I') {
    if (session.next(p)) {
      if (!gRuntime.handleTlCue(p.time, p.text)) {
        cancelIndexedTimeline();
        sendCommandReply("ERR:SHOW:TL:INDEXED_CUE"); return true;
      }
      session.accept(p, now);
    } else if (session.duplicate(p)) {
      session.touched = now;
    } else {
      sendCommandReply("ERR:SHOW:TL:INDEXED_SEQUENCE"); return true;
    }
    ack(reply, sizeof(reply), 'I', session.id, session.received, session.hash);
  } else if (p.kind == 'E') {
    if (!(session.committed && p.session == session.id && p.value == session.hash)) {
      if (!session.complete(p)) {
        sendCommandReply("ERR:SHOW:TL:INDEXED_INTEGRITY"); return true;
      }
      if (!gRuntime.handleTlEnd(now, &gEngine, session.name, false)) {
        cancelIndexedTimeline();
        sendCommandReply("ERR:SHOW:TL:INDEXED_COMMIT"); return true;
      }
      session.finish();
      // AUD-H02: timeline already committed - report loudly only. The
      // SHOW:START gate below still refuses a start with a missing file.
      char missingFile[SHOWDUINO_AUDIO_REL_MAX + 1] = "";
      if (audioTimelineFilesKnown(missingFile, sizeof(missingFile)) < 0) {
        Serial.printf("[TIMELINE] ERROR: audio file missing on Audio Node: %s\n", missingFile);
        sendCommandReply(String("AUDIO:VALIDATE:MISSING:") + missingFile);
      }
      gProductionStore.unload();
      stageAudioPlay(SystemSound::Complete);
    }
    ack(reply, sizeof(reply), 'E', session.id, session.received, session.hash);
  } else return true;
  sendCommandReply(reply);
  return true;
}

void handleShowCommand(const String &command) {
  const uint32_t now = millis();

  if (handleIndexedTimeline(command, now)) return;
  // A legacy upload cannot interleave with a verified indexed transaction.
  if (sIndexedTimeline.active && (command.startsWith("SHOW:TL:") ||
      command.startsWith("SHOW:LOAD:") || command.startsWith("SHOW:RUN:"))) {
    sendCommandReply("REJECTED:SHOW:TIMELINE_BUSY"); return;
  }
  if (command == "SHOW:TL:BEGIN" || command.startsWith("SHOW:LOAD:") || command.startsWith("SHOW:RUN:"))
    sIndexedTimeline.committed = false;

  if (command == "SHOW:STATE?") {
    if (sCmdSource == CommandSource::Comms) {
      noteDirectorDeskSeen();
    }
    gRuntime.handleStateQuery();
    return;
  }

  if (command == "SHOW:START" || command == "SHOW:RUN") {
    if (emergencyLocked) {
      Serial.println("[SHOW] Start rejected: EMERGENCY ACTIVE");
      sendCommandReply("SHOW:START:REJECTED:EMERGENCY");
      return;
    }
    if (gMaintenanceMode) {
      Serial.println("[SHOW] Start rejected: SYSTEM MAINTENANCE");
      sendCommandReply("SHOW:START:REJECTED:MAINTENANCE");
      return;
    }
    if (gRuntime.timeline.cueTotal() == 0) {
      sendCommandReply("SHOW:START:REJECTED:NO_PRODUCTION");
      return;
    }
    // AUD-H02: last gate - refuse to start when a referenced audio file
    // is proven missing on the node. An incomplete scan only warns: the
    // show can still start, and a missing execution receipt will abort
    // it loudly instead.
    char missingFile[SHOWDUINO_AUDIO_REL_MAX + 1] = "";
    const int audioKnown = audioTimelineFilesKnown(missingFile, sizeof(missingFile));
    if (audioKnown < 0) {
      Serial.printf("[SHOW] Start rejected: audio file missing on Audio Node: %s\n", missingFile);
      sendCommandReply(String("SHOW:START:REJECTED:AUDIO_FILE_MISSING:") + missingFile);
      return;
    }
    if (audioKnown == 0 && audioNodeLinkStatus().online) {
      Serial.println("[SHOW] WARNING: Audio Node inventory incomplete - audio files not verified");
      sendCommandReply("SHOW:START:WARNING:AUDIO_UNVERIFIED");
    }
    if (gRuntime.handleRun(now, &gEngine)) {
      SD_LOGI("P4", "Show START");
      sendCommandReply("SHOW:START:OK");
    }
    return;
  }

  if (command.startsWith("SHOW:STARTAT:")) {
    uint32_t point=0,fingerprint=0,revision=0;
    if(emergencyLocked || gMaintenanceMode || !showduinoParseSceneStart(command.c_str(),&point,&fingerprint,&revision) ||
       !gRuntime.canStartScene(point,&gEngine,fingerprint,revision)) {
      sendCommandReply("REJECTED:SHOW:SCENE_NOT_READY");return;
    }
    // AUD-H02: same last gate as SHOW:START - refuse when a referenced
    // audio file is proven missing on the node.
    char missingFile[SHOWDUINO_AUDIO_REL_MAX + 1] = "";
    if (audioTimelineFilesKnown(missingFile, sizeof(missingFile)) < 0) {
      sendCommandReply(String("SHOW:START:REJECTED:AUDIO_FILE_MISSING:") + missingFile);
      return;
    }
    gRuntime.handleStartScene(point,now,&gEngine,fingerprint,revision);return;
  }

  if (command.startsWith("SHOW:RUN:") || command.startsWith("SHOW:LOAD:")) {
    int colon = command.indexOf(':', 5);
    String name = (colon >= 0) ? command.substring(colon + 1) : "";
    name.trim();
    if (!gRuntime.handleLoadName(name.c_str(), now, &gEngine)) return;
    gProductionStore.unload();
    /* Show selection accepted; the timeline itself has not finished loading yet. */
    stageAudioPlay(SystemSound::Accepted);
    return;
  }

  if (command == "SHOW:PAUSE") {
    if (emergencyLocked) {
      sendCommandReply("SHOW:PAUSE:REJECTED:EMERGENCY");
      return;
    }
    if (gRuntime.handlePause(now, &gEngine)) {
      // AUD-H24: freeze P4-local effects on the show clock. Remote node
      // effects keep running on their own wall clocks (no node pause
      // protocol exists yet) — see ShowRuntimeOwner.h.
      showPixelsOnShowPaused(now);
      showduinoIOPause(now);
      SD_LOGI("P4", "Show PAUSE");
      sendCommandReply("SHOW:PAUSE:OK");
    }
    return;
  }

  if (command == "SHOW:RESUME") {
    if (emergencyLocked) {
      sendCommandReply("SHOW:RESUME:REJECTED:EMERGENCY");
      return;
    }
    if (gRuntime.handleResume(now, &gEngine)) {
      showPixelsOnShowResumed(now);
      showduinoIOResume(now);
      SD_LOGI("P4", "Show RESUME");
      sendCommandReply("SHOW:RESUME:OK");
    }
    return;
  }

  if (command == "SHOW:STOP" || command == "STOP:ALL") {
    if (sIndexedTimeline.active) cancelIndexedTimeline();
    bool stopped = gRuntime.handleStop(now, &gEngine);
    if (stopped) {
      SD_LOGI("P4", "Show STOP");
      sendCommandReply("SHOW:STOP:OK");
    }
    return;
  }

  if (command == "SHOW:TL:BEGIN") {
    if (emergencyLocked) {
      sendCommandReply("REJECTED:SHOW:EMERGENCY_ACTIVE");
      return;
    }
    if (!gRuntime.handleTlBegin()) sendCommandReply("REJECTED:SHOW:TIMELINE_BUSY");
    return;
  }

  if (command.startsWith("SHOW:TL:C:")) {
    if (emergencyLocked) {
      sendCommandReply("REJECTED:SHOW:EMERGENCY_ACTIVE");
      return;
    }
    String rest = command.substring(strlen("SHOW:TL:C:"));
    int colon = rest.indexOf(':');
    uint32_t t = (colon >= 0) ? (uint32_t)rest.substring(0, colon).toInt() : rest.toInt();
    String cmd = (colon >= 0) ? rest.substring(colon + 1) : "";
    if (!gRuntime.handleTlCue(t, cmd.c_str())) {
      sendCommandReply("ERR:SHOW:TL:C");
    }
    return;
  }

  if (command == "SHOW:TL:END") {
    if (emergencyLocked) {
      sendCommandReply("REJECTED:SHOW:EMERGENCY_ACTIVE");
      return;
    }
    if (gRuntime.handleTlEnd(now, &gEngine)) {
      gProductionStore.unload();
      /* Timeline load has fully finished. */
      stageAudioPlay(SystemSound::Complete);
      // AUD-H02: legacy timeline already committed - report loudly only.
      char missingFile[SHOWDUINO_AUDIO_REL_MAX + 1] = "";
      if (audioTimelineFilesKnown(missingFile, sizeof(missingFile)) < 0) {
        Serial.printf("[TIMELINE] ERROR: audio file missing on Audio Node: %s\n", missingFile);
        sendCommandReply(String("AUDIO:VALIDATE:MISSING:") + missingFile);
      }
    } else {
      stageAudioPlay(SystemSound::Error);
    }
    return;
  }

  /* No fake ack: an unknown SHOW command did nothing, so say so
   * (correspondence audit). Director surfaces this to the operator. */
  {
    String reply = "ERR:UNKNOWN_COMMAND:";
    reply += command;
    if (reply.length() > 80) reply = reply.substring(0, 80);
    sendCommandReply(reply);
  }
}

void handleAudioCommand(const String &command) {
  if (command.startsWith("AUDIO:NODE:")) {
    char reply[80];
    audioNodeLinkHandleCommand(command.c_str(), reply, sizeof(reply));
    if (reply[0]) sendCommandReply(reply);
    return;
  }

  char reply[96];
  if (stageAudioHandleCommand(command.c_str(), reply, sizeof(reply))) {
    if (reply[0]) sendCommandReply(reply);
    return;
  }

  sendCommandReply("UNSUPPORTED:AUDIO");
}

static void printUsbHelp() {
  Serial.println("[CONSOLE] Showduino P4 commands:");
  Serial.println("  STATUS:REQUEST");
  Serial.println("  TIME:REQUEST");
  Serial.println("  TIME:SET:<epoch> | TIME:SET:YYYY-MM-DDTHH:MM:SSZ");
  Serial.println("  SHOW:START");
  Serial.println("  SHOW:STOP");
  Serial.println("  SHOW:PAUSE");
  Serial.println("  SHOW:RESUME");
  Serial.println("  SHOW:LOAD:<name>");
  Serial.println("  PRODUCTION:LIST");
  Serial.println("  PRODUCTION:LOAD:<id>");
  Serial.println("  PRODUCTION:UNLOAD");
  Serial.println("  PRODUCTION:STATUS");
  Serial.println("  UPDATE:MAINTENANCE:ON | UPDATE:MAINTENANCE:OFF");
  Serial.println("  EMERGENCY:STOP");
  Serial.println("  EMERGENCY:CLEAR            (USB maintenance clear / Director request)");
  Serial.println("  EMERGENCY:CLEAR_CONFIRM    (Director confirm; requires pending request)");
  Serial.println("  EMERGENCY:CLEAR_CANCEL");
  Serial.println("  PIXEL:STATUS");
  Serial.println("  PIXEL:COUNT:<1-1024>   (set length, do not init)");
  Serial.println("  PIXEL:INIT             (initialise GPIO23 with that length)");
  Serial.println("  PIXEL:TEST | PIXEL:TEST:STOP");
  Serial.println("  PIXEL:OFF | PIXEL:BLACKOUT");
  Serial.println("  PIXEL:SOLID:<r>:<g>:<b>");
  Serial.println("  PIXEL:BRIGHTNESS:<0-255>");
  Serial.println("  PIXEL:SEGMENT:<id>:RANGE:<start>:<count>");
  Serial.println("  PIXEL:SEGMENT:<id>:FX:<name>");
  Serial.println("  PIXEL:SEGMENT:<id>:COLOR:<r>:<g>:<b>");
  Serial.println("  PIXEL:SEGMENT:<id>:COLOR2:<r>:<g>:<b>");
  Serial.println("  PIXEL:SEGMENT:<id>:BRIGHTNESS|SPEED|INTENSITY|RANDOMNESS:<value>");
  Serial.println("  PIXEL:SEGMENT:<id>:DURATION:<ms>");
  Serial.println("  PIXEL:SEGMENT:<id>:REVERSE:<0|1>");
  Serial.println("  PIXEL:SEGMENT:<id>:START | STOP | STATUS");
  Serial.println("  PIXEL:NODE:<LED-01>:COUNT|INIT|STATUS|LOCATE|SEGMENT:...");
  Serial.println("  PIXEL:NODE:<LED-01>:ID:<new> | NAME:<friendly>");
  Serial.println("  ESTOP:STATUS               (publish Emergency Node inventory)");
  Serial.println("  ESTOP:CLEAR is rejected — wireless nodes cannot clear emergency");
  Serial.println("  PLUGIN:SCAN");
  Serial.println("  PLUGIN:LIST");
  Serial.println("  PLUGIN:STATUS");
  Serial.println("  PLUGIN:INFO:<instance|address>");
  Serial.println("  IO:STATUS | IO:SAVE | IO:ALL:OFF");
  Serial.println("  IO:<1|2>:STATUS");
  Serial.println("  IO:<1|2>:MODE:DISABLED|INPUT|OUTPUT");
  Serial.println("  IO:<1|2>:ACTIVE:HIGH|LOW");
  Serial.println("  IO:<1|2>:PULL:NONE|UP|DOWN");
  Serial.println("  IO:<1|2>:DEBOUNCE:<0-5000>");
  Serial.println("  IO:<1|2>:ON | OFF | TOGGLE | PULSE:<ms>");
  Serial.println("  NET:STATUS");
  Serial.println("  NET:ENABLE:0|1");
  Serial.println("  NET:MODE:DHCP");
  Serial.println("  NET:STATIC:<ip>:<mask>:<gw>[:dns]");
  Serial.println("  E131:STATUS");
  Serial.println("  E131:CHANNELS");
  Serial.println("  E131:CHANNELS:<from>:<count>");
  Serial.println("  E131:ENABLE:0|1");
  Serial.println("  E131:UNIVERSE:<n>");
  Serial.println("  STORAGE:STATUS");
  Serial.println("  STORAGE:LIST");
  Serial.println("  STORAGE:CHECK");
  Serial.println("  STORAGE:BACKUP");
  Serial.println("  AUDIO:STATUS");
  Serial.println("  AUDIO:TEST:BOOT | EMERGENCY | BEEP | TONE");
  Serial.println("  AUDIO:TEST:ERROR | ACCEPTED | COMPLETE");
  Serial.println("  AUDIO:STOP");
  Serial.println("  AUDIO:NODE:PLAY:<path>");
  Serial.println("  AUDIO:NODE:LOOP:<path>");
  Serial.println("  AUDIO:NODE:STOP | PAUSE | RESUME");
  Serial.println("  AUDIO:NODE:VOLUME:<0-100>");
  Serial.println("  AUDIO:NODE:SOUND:STATUS|ENABLE|DISABLE|CALIBRATE|TRIGGER:TEST");
  Serial.println("  AUDIO:NODE:SOUND:THRESHOLD:<0-100>");
  Serial.println("  RUN:TEST");
  Serial.println("  RUN:TEST:STATUS");
  Serial.println("  RUN:TEST:ABORT");
  Serial.println("  CONFIRM:PIXELS:YES | CONFIRM:PIXELS:NO");
  Serial.println("  CONFIRM:AUDIO:YES | CONFIRM:AUDIO:NO");
  Serial.println("  LOG:LEVEL | LOG:LEVEL:ERROR|WARN|INFO|DEBUG|TRACE");
  Serial.println("  HELP");
}

static void emitConsoleLine(const char *line) {
  if (line && line[0]) {
    Serial.print("[CONSOLE] ");
    Serial.println(line);
  }
}

static void emitRuntimeToUsbAndDirector(const char *line) {
  emitConsoleLine(line);
  sendToDirectorC(line);
}


static void publishPluginPage(unsigned page) {
  unsigned total=pluginBusInstanceCount();
  if(page>=total)page=0;
  const PluginInstance *v=total?pluginBusInstanceAt(page):nullptr;
  char s[96];snprintf(s,sizeof(s),"STATE:BUS:%u:%u:%02X:%02X:%u:%s:%s:%u",page,total,v?v->loc.address:0,v?v->loc.muxAddr:0,v?(unsigned)v->status:0,v?pluginChipName(v->chip):"UNKNOWN",v?pluginRoleName(v->role):"NONE",v&&v->configured?1U:0U);sendCommandReply(s);
}

static void dispatchCommand(const String &command) {
  if (command.startsWith("RUN:TEST") || command.startsWith("CONFIRM:")) {
    if (sCmdSource != CommandSource::LocalUsb) return;
    (void)stageDiagHandleCommand(command.c_str());
    return;
  }

  if (sCmdSource == CommandSource::LocalUsb && command == "HELP") {
    printUsbHelp();
    return;
  }

  if (sCmdSource == CommandSource::LocalUsb &&
      showduino_log_handle_command(command.c_str())) {
    return;
  }

  if (command.startsWith("WEB/")) {
    webApiHandleTunnelRequest(command);
    return;
  }

  if (isInboundTelemetryOrEcho(command)) {
    return;
  }

  if (command == "HELLO") {
    sendCapabilities();
    audioNodeLinkPublishToDirector();
    lampNodeLinkPublishToDirector();
    pixelNodeLinkPublishToDirector();
    if (sCmdSource == CommandSource::Comms) {
      const bool welcome = !sDirectorPresent;
      noteDirectorDeskSeen();
      if (welcome) {
        stageAudioOnDirectorHello();
      }
    }
    return;
  }

  if (command == "HEARTBEAT") {
    if (sCmdSource != CommandSource::LocalUsb) {
      lastHeartbeatMs = millis();
      noteDirectorDeskSeen();
    }
    sendCommandReply("OK:HEARTBEAT");
    return;
  }

  if (command == "STATUS:REQUEST") {
    if (sCmdSource == CommandSource::Comms) {
      noteDirectorDeskSeen();
    }
    sendStatus();
    return;
  }

  if (command == SHOWDUINO_LEGACY_TIME_REQUEST || command == "TIME?") {
    if (sCmdSource == CommandSource::Comms) {
      noteDirectorDeskSeen();
    }
    char timeWire[96];
    if (stageTimeFormatDirectorWire(timeWire, sizeof(timeWire))) {
      sendCommandReply(timeWire);
    } else {
      sendCommandReply("TIME:0|--:--:--|---|offline|none");
    }
    return;
  }

  if (command.startsWith("TIME:SET:")) {
    uint32_t epoch = 0;
    if (!stageTimeParseSet(command.c_str() + 9, &epoch) || !stageTimeSetEpoch(epoch)) {
      sendCommandReply("ERR:TIME:SET");
      return;
    }
    char timeWire[96];
    if (stageTimeFormatDirectorWire(timeWire, sizeof(timeWire))) {
      sendCommandReply(timeWire);
      if (sCmdSource == CommandSource::LocalUsb) sendToDirector(timeWire);
    }
    sendCommandReply("ACK:TIME:SET");
    return;
  }

  if (command.startsWith(SHOWDUINO_LEGACY_TIME_PREFIX)) {
    return;
  }

  if (command == "PANIC" || command == "EMERGENCY:PANIC" ||
      command == "ESTOP" || command == "E-STOP") {
    Serial.printf("[ESTOP] %s cmd %s → EMERGENCY:STOP\n",
                  sCmdSource == CommandSource::LocalUsb ? "USB" : "UART",
                  command.c_str());
    triggerEmergency(sCmdSource == CommandSource::LocalUsb
                         ? EmergencySource::LocalUsb
                         : EmergencySource::Remote);
    /* Delivery proof for the Director (audit D-04), incl. already-latched. */
    sendCommandReply("ACK:EMERGENCY:STOP");
    return;
  }

  if (command == "EMERGENCY:STOP") {
    Serial.printf("[ESTOP] %s cmd EMERGENCY:STOP\n",
                  sCmdSource == CommandSource::LocalUsb ? "USB" : "UART");
    triggerEmergency(sCmdSource == CommandSource::LocalUsb
                         ? EmergencySource::LocalUsb
                         : EmergencySource::Remote);
    /* Delivery proof for the Director (audit D-04), incl. already-latched. */
    sendCommandReply("ACK:EMERGENCY:STOP");
    return;
  }

  if (command == "EMERGENCY:CLEAR") {
    Serial.printf("[ESTOP] %s cmd EMERGENCY:CLEAR\n",
                  sCmdSource == CommandSource::LocalUsb ? "USB" : "UART");
    if (sCmdSource == CommandSource::LocalUsb) {
      clearEmergencyStop();
    } else {
      handleEmergencyClearRequest();
    }
    return;
  }

  if (command == SHOWDUINO_LEGACY_EMERGENCY_CLEAR_CONFIRM) {
    Serial.printf("[ESTOP] %s cmd EMERGENCY:CLEAR_CONFIRM\n",
                  sCmdSource == CommandSource::LocalUsb ? "USB" : "UART");
    handleEmergencyClearConfirm();
    return;
  }

  if (command == SHOWDUINO_LEGACY_EMERGENCY_CLEAR_CANCEL) {
    Serial.printf("[ESTOP] %s cmd EMERGENCY:CLEAR_CANCEL\n",
                  sCmdSource == CommandSource::LocalUsb ? "USB" : "UART");
    handleEmergencyClearCancel();
    return;
  }

  if (command == "UPDATE:MAINTENANCE:ON" || command == "UPDATE:MAINTENANCE:OFF") {
    if (command.endsWith(":ON") && gRuntime.rt.running) {
      sendCommandReply("UPDATE:MAINTENANCE:REJECTED:SHOW_RUNNING");
      return;
    }
    gMaintenanceMode = command.endsWith(":ON");
    Serial.printf("[UPDATE] SYSTEM MAINTENANCE %s\n", gMaintenanceMode ? "ON" : "OFF");
    sendToDirector(gMaintenanceMode ? "STATE:UPDATE:MAINTENANCE" : "STATE:UPDATE:READY");
    sendCommandReply(gMaintenanceMode ? "UPDATE:MAINTENANCE:OK" : "UPDATE:MAINTENANCE:OFF:OK");
    return;
  }

  if (command.startsWith("PRODUCTION:")) {
    if (command.startsWith("PRODUCTION:LOAD:") || command == "PRODUCTION:UNLOAD") {
      if (sIndexedTimeline.active) { sendCommandReply("REJECTED:SHOW:TIMELINE_BUSY"); return; }
      sIndexedTimeline.committed = false;
    }
    handleProductionCommand(command);
    return;
  }

  if (command.startsWith("SHOW:") || command == "STOP:ALL") {
    handleShowCommand(command);
    return;
  }

  if (command.startsWith("NODE:AUDIO:")) {
    audioNodeLinkHandleReport(command.c_str());
    return;
  }

  if (command.startsWith("NODE:LAMP:")) {
    lampNodeLinkHandleReport(command.c_str());
    return;
  }

  if (command.startsWith("NODE:PIXEL:")) {
    pixelNodeLinkHandleReport(command.c_str());
    return;
  }

  if (command.startsWith("NODE:EMERGENCY:")) {
    emergencyNodeLinkHandleReport(command.c_str());
    return;
  }

  if (command.startsWith("NODE:MOSFET:")) {
    mosfetNodeLinkHandleReport(command.c_str());
    return;
  }

  if (command.startsWith(SHOWDUINO_LEGACY_NODE_PREFIX)) {
    static uint32_t sLastUnhandledNodeMs = 0;
    if ((int32_t)(millis() - sLastUnhandledNodeMs) >= 5000) {
      sLastUnhandledNodeMs = millis();
      Serial.printf("[COMMS] node report ignored (no handler yet): %s\n", command.c_str());
    }
    return;
  }

  if (command.startsWith("AUDIO:")) {
    handleAudioCommand(command);
    return;
  }

  if (command.startsWith("LAMP:")) {
    char reply[80];
    lampNodeLinkHandleCommand(command.c_str(), reply, sizeof(reply));
    if (reply[0]) sendCommandReply(reply);
    return;
  }

  if (command.startsWith("DMX:")) {
    sendCommandReply("UNSUPPORTED:DMX");
    return;
  }

  if (command.startsWith("ESTOP:") || command.startsWith("EMERGENCY:NODE:")) {
    char reply[80];
    if (emergencyNodeLinkHandleCommand(command.c_str(), reply, sizeof(reply))) {
      if (reply[0]) sendCommandReply(reply);
    }
    return;
  }

  if (command.startsWith("PIXEL:NODE:")) {
    char reply[180];
    pixelNodeLinkHandleCommand(command.c_str(), reply, sizeof(reply));
    if (reply[0]) sendCommandReply(reply);
    return;
  }

  if (command.startsWith("MOSFET:NODE:") || command.startsWith("MOSFET:")) {
    char reply[180];
    if (mosfetNodeLinkHandleCommand(command.c_str(), reply, sizeof(reply))) {
      if (reply[0]) sendCommandReply(reply);
    } else if (command == "MOSFET:ALL:OFF" || command.startsWith("MOSFET:ALL:OFF")) {
      mosfetNodeLinkAllOff("CMD");
      sendCommandReply("MOSFET:ALL:OFF:OK");
    }
    return;
  }

  if(command.startsWith("DESK:IO:")) {
    String io=command.substring(5);
    const bool safe=io=="IO:ALL:OFF"||io=="IO:1:OFF"||io=="IO:2:OFF"||io=="IO:STATUS";
    if(!safe&&(gRuntime.rt.state==SHOW_STATE_RUNNING||gRuntime.rt.state==SHOW_STATE_PAUSED||gRuntime.rt.state==SHOW_STATE_EMERGENCY_STOP)) {sendCommandReply("STATE:IO:RESULT:Controls locked during show/emergency.");return;}
    dispatchCommand(io);return;
  }
  if (command.startsWith("IO:")) {
    if(command.indexOf(":CONFIG:")>=0 && (gRuntime.rt.state==SHOW_STATE_RUNNING||gRuntime.rt.state==SHOW_STATE_PAUSED||gRuntime.rt.state==SHOW_STATE_EMERGENCY_STOP)) {
      sendCommandReply("STATE:IO:RESULT:Configuration locked.");return;
    }
    char reply[192];
    if (showduinoIOHandleCommand(command.c_str(), reply, sizeof(reply))) {
      if (reply[0]) {sendCommandReply(reply);if(command!="IO:STATUS"){char state[96];snprintf(state,sizeof(state),"STATE:IO:RESULT:%s",reply);sendCommandReply(state);}}
    }
    return;
  }

  if (command.startsWith("AMBIENCE:")) {
    char reply[240];
    if (stageAmbienceHandleCommand(command.c_str(), reply, sizeof(reply))) {
      if (reply[0]) sendCommandReply(reply);
      if(command!="AMBIENCE:STATUS"&&!command.startsWith("AMBIENCE:FILE:")){stageAmbienceHandleCommand("AMBIENCE:STATUS",reply,sizeof(reply));sendCommandReply(reply);}
    }
    return;
  }

  if (command.startsWith("PIXEL:")) {
    char reply[180];
    if (showPixelsHandleCommand(command.c_str(), reply, sizeof(reply))) {
      if (reply[0]) sendCommandReply(reply);
    } else {
      sendCommandReply("PIXEL:ERROR:NOT_HANDLED");
    }
    return;
  }

  if (command.startsWith("NET:")) {
    if (showNetworkHandleCommand(command)) {
      sendCommandReply(command == "NET:STATUS" ? "ACK:NET:STATUS" : "ACK:NET");
    } else {
      sendCommandReply("ERR:NET");
    }
    return;
  }

  if (command.startsWith("E131:")) {
    if (e131ReceiverHandleCommand(command)) {
      sendCommandReply(command == "E131:STATUS" ? "ACK:E131:STATUS" : "ACK:E131");
    } else {
      sendCommandReply("ERR:E131");
    }
    return;
  }

  if (command.startsWith("STORAGE:")) {
    if (stageStoreHandleCommand(command)) {
      sendCommandReply(command == "STORAGE:STATUS" ? "ACK:STORAGE:STATUS" : "ACK:STORAGE");
    } else {
      sendCommandReply("ERR:STORAGE");
    }
    return;
  }

  if(command.startsWith("PLUGIN:PAGE:")) {
    const String page=command.substring(12);char *end=nullptr;unsigned long n=strtoul(page.c_str(),&end,10);
    if(page.length()&&end&&!*end&&n<PLUGIN_MAX_INSTANCES)publishPluginPage(n);return;
  }
  if(command=="PLUGIN:RESCAN"||command.startsWith("PLUGIN:ASSIGN:")) {
    if(gRuntime.rt.state==SHOW_STATE_RUNNING||gRuntime.rt.state==SHOW_STATE_PAUSED||gRuntime.rt.state==SHOW_STATE_EMERGENCY_STOP){sendCommandReply("STATE:BUS:RESULT:Editing locked during show/emergency.");return;}
    if(command=="PLUGIN:RESCAN"){pluginBusScan();publishPluginPage(0);return;}
    unsigned address=0;char chip[16]={},role[24]={},reply[72]={};int end=0;
    if(sscanf(command.c_str(),"PLUGIN:ASSIGN:%x:%15[^:]:%23s%n",&address,chip,role,&end)!=3||command.c_str()[end]||address>0x77)snprintf(reply,sizeof(reply),"Invalid assignment command.");
    else pluginBusAssignPreset(address,chip,role,reply,sizeof(reply));
    char s[96];snprintf(s,sizeof(s),"STATE:BUS:RESULT:%s",reply);sendCommandReply(s);return;
  }
  if (command == "PLUGIN:SCAN") {
    pluginBusScan();
    sendCommandReply(String("PLUGIN:SCAN:OK:") + pluginBusInstanceCount());
    return;
  }

  if (command == "PLUGIN:LIST") {
    pluginBusPrintList();
    return;
  }

  if (command == "PLUGIN:STATUS") {
    pluginBusPrintStatus();
    return;
  }

  if (command.startsWith("PLUGIN:INFO:")) {
    String key = command.substring(strlen("PLUGIN:INFO:"));
    key.trim();
    pluginBusPrintInfo(key.c_str());
    return;
  }

  if (command == "PLUGIN:INFO") {
    pluginBusPrintInfo("");
    return;
  }

  Serial.printf("[CMD] UNKNOWN command=%s\n", command.c_str());
  String reply = "ERR:UNKNOWN_COMMAND:";
  reply += command;
  if (reply.length() > 80) reply = reply.substring(0, 80);
  sendCommandReply(reply);
}

void handleCommand(String command, CommandSource source) {
  command.trim();
  if (command.length() == 0) return;
  if (!sBootComplete) {
    // Reject show/test/clear commands while hardware is initialising.
    if (command == "EMERGENCY:STOP" || command == "ESTOP" || command == "E-STOP" ||
        command == "PANIC" || command == "EMERGENCY:PANIC")
      triggerEmergency(source == CommandSource::LocalUsb ? EmergencySource::LocalUsb : EmergencySource::Remote);
    else if (source == CommandSource::Comms && command.startsWith("NODE:EMERGENCY:") &&
             (command.indexOf("ASSERT:") >= 0))
      triggerEmergency(EmergencySource::Wireless);
    else Serial.println("[BOOT] Command rejected until hardware initialisation completes");
    return;
  }

  const CommandSource prevSource = sCmdSource;
  const ShowRuntimeSendFn prevSend = gRuntime.sendFn;
  sCmdSource = source;

  if (source == CommandSource::LocalUsb) {
    if (commandLooksMalformed(command)) {
      Serial.println("[CONSOLE] ERROR: malformed command");
      sCmdSource = prevSource;
      return;
    }
    const bool localOnly = (command == "HELP" || command == "STATUS:REQUEST" ||
                            command == "HELLO" || command == "HEARTBEAT" ||
                            command.startsWith("LOG:LEVEL") ||
                            command.startsWith("TIME:") ||
                            command.startsWith("PIXEL:") ||
                            command.startsWith("IO:") ||
                            command.startsWith("AMBIENCE:") ||
                            command.startsWith("PLUGIN:") ||
                            command.startsWith("NET:") ||
                            command.startsWith("E131:") ||
                            command.startsWith("RUN:TEST") ||
                            command.startsWith("CONFIRM:"));
    gRuntime.sendFn = localOnly ? emitConsoleLine : emitRuntimeToUsbAndDirector;
    if (command != "HEARTBEAT" && !command.startsWith("LOG:LEVEL")) {
      Serial.printf("[CMD] source=%s command=%s\n",
                    source == CommandSource::LocalUsb ? "USB" : "COMMS",
                    command.c_str());
    }
  } else {
    if (isCoprocessorBootBanner(command) || commandLooksMalformed(command)) {
      if (isCoprocessorBootBanner(command)) {
        noteCoprocessorBootBanner();
      } else {
        Serial.println("[COMMS] Malformed packet rejected");
      }
      sCmdSource = prevSource;
      return;
    }
    if (uartHushActive() && !isKnownCommsCommand(command)) {
      sUartNoiseCount++;
      sCmdSource = prevSource;
      return;
    }
    if (command == "DIAG:PING") {
      sCommsLastRxMs = millis();
      if (!sCommsLinkUp) {
        sCommsLinkUp = true;
        Serial.println(sCommsEverUp ? "[COMMS] Link restored" : "[COMMS] Link established");
        sCommsEverUp = true;
      }
      Serial.println("[COMMS] UART RX: DIAG:PING");
      Serial1.println("DIAG:PONG");
      Serial1.flush();
      Serial.println("[COMMS] UART TX: DIAG:PONG");
      sCmdSource = prevSource;
      gRuntime.sendFn = prevSend;
      return;
    }
    if (command == "DIAG:PONG") {
      sCommsLastRxMs = millis();
      if (!sCommsLinkUp) {
        sCommsLinkUp = true;
        Serial.println(sCommsEverUp ? "[COMMS] Link restored" : "[COMMS] Link established");
        sCommsEverUp = true;
      }
      stageDiagNoteCommsLine(command.c_str());
    } else {
      stageDiagNoteCommsLine(command.c_str());
      noteCommsValidRx(command);
    }
  }

  if (command == "DIAG:PONG") {
    stageDiagNoteCommsPong();
    sCmdSource = prevSource;
    gRuntime.sendFn = prevSend;
    return;
  }

  dispatchCommand(command);

  sCmdSource = prevSource;
  gRuntime.sendFn = prevSend;
}

void handleCommand(String command) {
  handleCommand(command, CommandSource::Comms);
}

static void timelineDispatchCommand(const char *command) {
  if (!command || !command[0]) return;
  static const char *const kInternalPrefix = "INTERNAL:";
  if (strncmp(command, kInternalPrefix, strlen(kInternalPrefix)) == 0) {
    const char *type = command + strlen(kInternalPrefix);
    const char *typeSeparator = strchr(type, ':');
    if (!typeSeparator) return;
    char cueType[8];
    size_t typeLen = (size_t)(typeSeparator - type);
    if (typeLen >= sizeof(cueType)) typeLen = sizeof(cueType) - 1;
    memcpy(cueType, type, typeLen);
    cueType[typeLen] = '\0';
    const char *id = typeSeparator + 1;
    const char *separator = strchr(id, ':');
    Serial.printf("[SHOW] Internal %s cue\n", cueType);
    if (separator) {
      char cueId[SHOWDUINO_CUE_ID_MAX];
      size_t idLen = (size_t)(separator - id);
      if (idLen >= sizeof(cueId)) idLen = sizeof(cueId) - 1;
      memcpy(cueId, id, idLen);
      cueId[idLen] = '\0';
      Serial.printf("[SHOW] Cue fired: %s\n", cueId);
      Serial.printf("[SHOW] Type: %s\n", cueType);
      Serial.printf("[SHOW] Time: %lu ms\n",
                    (unsigned long)gRuntime.timeline.CurrentTime());
      Serial.printf("[SHOW] Message: %s\n", separator + 1);
    } else {
      Serial.printf("[SHOW] Message: %s\n", id);
    }
    return;
  }
  char reason[48] = "NODE_NOT_READY";
  if (!showCueNodeReady(command, reason, sizeof(reason))) {
    gRuntime.failActiveShow(reason, millis(), &gEngine);
    return;
  }
  if (!strncmp(command, "AUDIO:NODE:", 11)) {
    char reply[96] = {};
    if (!audioNodeLinkHandleCommand(command, reply, sizeof(reply)) ||
        !strncmp(reply, "REJECTED:", 9) || !strncmp(reply, "ERR:", 4)) {
      if (reply[0]) sendCommandReply(reply);
      gRuntime.failActiveShow("AUDIO_CUE_REJECTED", millis(), &gEngine);
    }
    return;
  }
  handleCommand(String(command));
}

void readCommsSerial() {
  if (!sCommsUartReady) return;
  static bool sBodyMode = false;
  static ShowduinoWebBodyHeader sBodyHdr{};
  static uint8_t sBodyBuf[SHOWDUINO_DEPLOY_CHUNK_MAX + 1];
  static size_t sBodyGot = 0;

  while (Serial1.available() > 0) {
    char c = (char)Serial1.read();
    if (sBodyMode) {
      if (sBodyGot < sBodyHdr.length && sBodyGot < SHOWDUINO_DEPLOY_CHUNK_MAX) {
        sBodyBuf[sBodyGot] = (uint8_t)c;
      }
      sBodyGot++;
      if (sBodyGot >= sBodyHdr.length) {
        const size_t n = (sBodyHdr.length <= SHOWDUINO_DEPLOY_CHUNK_MAX)
                             ? sBodyHdr.length : 0;
        sBodyBuf[n] = 0;
        sBodyMode = false;
        sBodyGot = 0;
        sCmdSource = CommandSource::Comms;
        if (sBootComplete) webApiDispatch(sBodyHdr.method, sBodyHdr.path, n ? (const char *)sBodyBuf : "");
      }
      continue;
    }

    if (c == '\n' || c == '\r') {
      if (inputBuffer.length() > 0) {
        if (inputBuffer.startsWith(SHOWDUINO_WEB_BODY_REQ_PREFIX)) {
          ShowduinoWebBodyHeader hdr{};
          if (showduino_web_body_parse_header(inputBuffer.c_str(), &hdr) &&
              hdr.length <= SHOWDUINO_DEPLOY_CHUNK_MAX) {
            if (hdr.length == 0) {
              sCmdSource = CommandSource::Comms;
              if (sBootComplete) webApiDispatch(hdr.method, hdr.path, "");
            } else {
              sBodyHdr = hdr;
              sBodyGot = 0;
              sBodyMode = true;
            }
          } else {
            Serial.println("[COMMS] WEB/BODY header rejected");
          }
        } else {
          handleCommand(inputBuffer);
        }
        inputBuffer = "";
      }
    } else {
      inputBuffer += c;

      if (inputBuffer.length() > SHOWDUINO_COMMS_CMD_MAX) {
        inputBuffer = "";
        Serial.println("[COMMS] Malformed packet rejected");
      }
    }
  }
}

void readUsbSerial() {
  while (Serial.available() > 0) {
    char c = (char)Serial.read();
    if (c == '\n' || c == '\r') {
      if (sUsbOverflow) {
        sUsbOverflow = false;
        sUsbLen = 0;
        Serial.println("[CONSOLE] ERROR: command too long");
        continue;
      }
      if (sUsbLen == 0) continue;
      sUsbLine[sUsbLen] = '\0';
      /* USB CDC often injects leading/embedded non-printables on connect.
       * Drop those lines here. Parser test 13 still uses handleCommand() directly. */
      uint16_t start = 0;
      while (start < sUsbLen && (unsigned char)sUsbLine[start] < 32) start++;
      uint16_t out = 0;
      bool binary = false;
      for (uint16_t i = start; i < sUsbLen; i++) {
        unsigned char ch = (unsigned char)sUsbLine[i];
        if (ch < 32 || ch > 126) {
          binary = true;
          break;
        }
        sUsbLine[out++] = sUsbLine[i];
      }
      if (binary || out == 0) {
        sUsbLen = 0;
        continue;
      }
      sUsbLine[out] = '\0';
      handleCommand(String(sUsbLine), CommandSource::LocalUsb);
      sUsbLen = 0;
    } else {
      if (sUsbOverflow) continue;
      if (sUsbLen >= SHOWDUINO_COMMS_CMD_MAX) {
        sUsbOverflow = true;
        sUsbLen = 0;
        continue;
      }
      sUsbLine[sUsbLen++] = c;
    }
  }
}

void servicePhysicalEstop() {
  /* Momentary pushbutton: debounced press latches immediately.
   * Release does not clear. An 8-second continuous hold requests Locate once.
   * The physical button never clears Emergency. */
  const EmergencyInputEvents ev = emergencyInputService(millis());
  if (ev.loopOpened) {
    if (!emergencyLocked) {
      triggerEmergency(EmergencySource::Physical);
      Serial.println("[ESTOP] Emergency latched");
    } else {
      Serial.println("[ESTOP] already latched — Locate hold still armed");
    }
  }
  if (ev.locateRequested) {
    Serial.println("[ESTOP] DIRECTOR:LOCATE sent");
    sendToDirector(SHOWDUINO_LEGACY_DIRECTOR_LOCATE);
    /* Locate only fires once Emergency is already latched, so StageAudio's own
     * priority guard makes this a no-op WAV request today. Left in place so a
     * future non-emergency Locate path gets audio for free. Emergency audio
     * is never interrupted or delayed by this call. */
    stageAudioPlay(SystemSound::Beep);
  }
  if (ev.clearSuperseded) {
    notifyPendingClearSuperseded();
  }
  if (ev.clearExpired) {
    Serial.println("[ESTOP] Clear request expired");
    stageLogEmergency("CLEAR_EXPIRED", "request timeout");
    sendToDirector(SHOWDUINO_LEGACY_EMERGENCY_CLEAR_EXPIRED);
  }
}

static void pumpLocalServices() {
  servicePhysicalEstop();
  readCommsSerial();
  readUsbSerial();
}

void setup() {
  unsigned long bootMs = millis();
  Serial.begin(DEBUG_BAUD);
  delay(200);

  Serial.println();
  Serial.println("[BOOT] Showduino P4 starting");

  stageTimeBegin();

#if SHOWDUINO_STATUS_LED_PIN >= 0
  pinMode(SHOWDUINO_STATUS_LED_PIN, OUTPUT);
  digitalWrite(SHOWDUINO_STATUS_LED_PIN, LOW);
#else
  Serial.println("[BOOT] No status LED GPIO — GPIO10 is ES8311 LRCK, left unused");
#endif

  /* Button before pixels. A failed pixel driver must never prevent GPIO25 setup. */
#if SHOWDUINO_ESTOP_GPIO >= 0
  emergencyInputBegin();
#else
  Serial.println("[ESTOP] Emergency input initialized (command path only; GPIO not assigned)");
#endif

  const uint8_t storedLatch = readEmergencyRecord();
  emergencyLocked = showduinoEmergencyRecordRequiresLatch(storedLatch);
  sLatchPersisted = storedLatch == SHOWDUINO_LATCH_ACTIVE;
#if SHOWDUINO_ESTOP_GPIO >= 0
  if (digitalRead(SHOWDUINO_ESTOP_GPIO) == SHOWDUINO_ESTOP_ASSERTED_LEVEL) {
    emergencyLocked = true;
    sBootEmergencySource = EmergencySource::Physical;
  }
#endif
  if (emergencyLocked && !sLatchPersisted) sLatchPersisted = persistEmergencyRecord(true);
  Serial.printf("[ESTOP] Boot latch=%s (NVS record=0x%02x)\n", emergencyLocked ? "ACTIVE" : "CLEAR", storedLatch);

  /* Generic I/O enters explicit high-impedance safe state before SD mount. */
  showduinoIOBegin(sendToDirectorC);

  emergencyPixelsBegin();
  if (emergencyLocked) emergencyPixelsSetWhite();

  stageStorageSetLinkPump(pumpLocalServices);
  Serial.println("[SD] Mounting SD card...");
  bool sdOk = stageStorageBegin();
  if (sdOk) {
    Serial.println("[SD] SD mounted");
    Serial.println("[SD] SD initialization success");
    sProductionStoreReady = gProductionStore.begin(stageStorageFs());
    sProductionStoreRetryMs = millis();
  } else {
    Serial.println("[SD] ERROR: SD card unavailable");
    Serial.println("[WEB] WebUI unavailable - SD not mounted");
  }

  showPixelsApplyPersisted();
  if (emergencyLocked) showPixelsOnEmergency(true);

  gRuntime.begin(sendToDirectorC);
  gRuntime.setOutputHooks(showCueNodeReady, showResetOutputs);
  // AUD-C01: three consecutive mid-show aborts caused by node loss escalate
  // to a latched ESTOP (source 5) instead of aborting the show a fourth time.
  gRuntime.setNodeLossEstopHook([](uint32_t /* nowMs */) {
    triggerEmergency(EmergencySource::NodeLoss);
  });
  gRuntime.setDispatch(timelineDispatchCommand);

  stageAudioBegin();
  if (!sdOk) {
    Serial.println("[ESTOP] WARNING: Emergency audio unavailable (no SD)");
    Serial.println("[ESTOP] Emergency safety state remains operational");
  }

  Serial.println("[COMMS] Initialising communications link");
  Serial1.setRxBufferSize(SHOWDUINO_COMMS_UART_RX_BUFFER);
  Serial1.begin(SHOWDUINO_COMMS_UART_BAUD, SERIAL_8N1,
                SHOWDUINO_COMMS_UART_RX_PIN, SHOWDUINO_COMMS_UART_TX_PIN);
  sCommsUartReady = true;
  Serial.printf("[COMMS] UART RX=%d TX=%d baud=%u 8N1 newline-framed\n",
                SHOWDUINO_COMMS_UART_RX_PIN, SHOWDUINO_COMMS_UART_TX_PIN,
                (unsigned)SHOWDUINO_COMMS_UART_BAUD);
  Serial.println("[COMMS] Waiting for communications controller (continuing locally)");
  readCommsSerial();

  pluginBusBegin(pumpLocalServices);
  if (!stageAudioInitHardware()) {
    Serial.println("[AUDIO] ES8311/I2S not ready — system WAV disabled");
    Serial.println("[AUDIO] Emergency latch and Audio Node routing still work");
  } else if (!stageAudioStatus().wavPresent) {
    Serial.println("[ESTOP] WARNING: emergency.wav missing — latch still works");
  }
  Serial.println("[AUDIO] BOOT waits for Director HELLO (screen power-on)");
  stageAmbienceBegin();
  audioNodeLinkBegin();
  lampNodeLinkBegin();
  pixelNodeLinkBegin();
  emergencyNodeLinkBegin();
  mosfetNodeLinkBegin();

  stageStoreBegin();
  /* StageStore is now writable; load/create persistent Generic I/O config. */
  showduinoIOReloadConfig();
  webApiBegin(bootMs);
  showNetworkBegin();

  // Never publish IDLE before restoring a pending emergency.
  servicePhysicalEstop();
  sBootComplete = true;
  if (emergencyLocked) triggerEmergency(sBootEmergencySource);
  else gRuntime.bootToIdle();
  lastHeartbeatMs = millis();
  Serial.println("[SYSTEM] Showduino ready");
  sendToDirector("BOOT:STAGE_ENGINE_READY");
  readCommsSerial();
  Serial.println("[CONSOLE] USB command console ready — type HELP");
}

void loop() {
  readCommsSerial();
  readUsbSerial();
  flushUartNoiseLog();
  serviceCommsLink();
  serviceDirectorPresence();
  servicePhysicalEstop();
  showduinoIOService();
  pluginBusService();
  stageStorageLoop();
  stageStoreLoop();
  if (!sProductionStoreReady && stageStorageIsReady() &&
      (millis() - sProductionStoreRetryMs) >= 15000UL) {
    sProductionStoreRetryMs = millis();
    sProductionStoreReady = gProductionStore.begin(stageStorageFs());
  }
  stageAudioLoop();
  stageAmbienceLoop();
  audioNodeLinkLoop();
  const uint32_t audioFailures = audioNodeLinkStatus().executionReceiptFailures;
  if (audioFailures != sAudioReceiptFailureSeen) {
    sAudioReceiptFailureSeen = audioFailures;
    // No replay of a possibly executed cue. Abort instead of silently running
    // out of sync. The physical emergency latch still has priority.
    gRuntime.failActiveShow("AUDIO_EXECUTION_UNVERIFIED", millis(), &gEngine);
  }
  lampNodeLinkLoop();
  pixelNodeLinkLoop();
  emergencyNodeLinkLoop();
  mosfetNodeLinkLoop();
  stageTimeLoop(millis(), sendToDirectorC);
  showNetworkLoop();
  if (sIndexedTimeline.expired(millis()) || (sIndexedTimeline.active && (emergencyLocked || gMaintenanceMode)))
    cancelIndexedTimeline();
  gRuntime.service(millis(), &gEngine);
  showPixelsService();

  if (emergencyLocked) {
    if (!sLatchPersisted && millis() - sLatchRetryMs >= 1000UL) {
      sLatchRetryMs = millis();
      sLatchPersisted = persistEmergencyRecord(true);
    }
    statusLedWrite((millis() / 250) % 2 == 0 ? HIGH : LOW);
    emergencyPixelsService();
  }
  stageDiagService();
  if (gMaintenanceMode) {
    static uint32_t sMaintPubMs = 0;
    if ((millis() - sMaintPubMs) >= 4000UL) {
      sMaintPubMs = millis();
      sendToDirector("STATE:UPDATE:MAINTENANCE");
    }
  }
}
