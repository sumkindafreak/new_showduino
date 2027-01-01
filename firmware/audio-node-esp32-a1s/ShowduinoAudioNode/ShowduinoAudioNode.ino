/*
  Showduino Audio Node — Ai-Thinker ESP32-A1S Audio Kit V2.2 A161 / ES8388

  Programme / attraction audio only.
  P4 onboard ES8311 remains Showduino system / safety audio.
*/

#include <Arduino.h>
#include <esp_random.h>
#include "../../../protocol/showduino_audio_execution.h"
#include "BoardConfig.h"
#include "src/AudioCodec.h"
#include "src/AudioStorage.h"
#include "src/AudioPlayback.h"
#include "src/AudioNodeState.h"
#include "src/AudioCommand.h"
#include "src/EspNowNodeTransport.h"
#include "src/LocalButtons.h"
#include "src/NodeDiagnostics.h"
#include "src/AudioPixelEngine.h"
#include "src/AudioStatusPixel.h"
#include "src/AudioPixelIdentity.h"
#include "src/AudioPixelProtocol.h"
#include "src/AudioPixelNodeState.h"
#include "src/input/AudioInput.h"
#include "../../../firmware/shared-node/NodeConfig.h"
#include "../../../protocol/showduino_audio_node.h"

static String sUsbLine;
static ShowduinoAudioExecution::Session sExecution;
static uint32_t sLastExecutionToken = 0;

static void onEspNowCommand(const char *command, uint32_t sequence) {
  SD_LOGT("ESPNOW", "RX seq=%lu cmd=%s", (unsigned long)sequence,
          command ? command : "");
  if (!command || !*command) return;
  using namespace ShowduinoAudioExecution;
  if (audioOwnerMode() != SHOWDUINO_OWNER_SHOW_CONTROLLED) sExecution.clear();
  const char *sessionPrefix = SessionRequestPrefix;
  if (!strncmp(command, sessionPrefix, strlen(sessionPrefix))) {
    uint32_t request;
    const char *arg = command + strlen(sessionPrefix);
    if (strlen(arg) != 8 || !hex8(arg, request) ||
        audioOwnerMode() != SHOWDUINO_OWNER_SHOW_CONTROLLED) return;
    if (sExecution.request != request || !sExecution.token) {
      uint32_t token;
      do { token = esp_random(); } while (!token || token == sLastExecutionToken);
      sLastExecutionToken = token;
      sExecution.open(request, token);
    }
    char reply[64];
    snprintf(reply, sizeof(reply), "%s%08lx:%08lx", SessionReplyPrefix,
             (unsigned long)request, (unsigned long)sExecution.token);
    audioEspNowSend(reply, sequence);
    return;
  }
  uint32_t token = 0;
  const char *inner = nullptr;
  const bool wrapped = unwrap(command, token, inner);
  if (!strncmp(command, "X:", 2) && !wrapped) return;
  const char *candidate = wrapped ? inner : command;
  char arg[SHOWDUINO_AUDIO_PATH_MAX + 1];
  int vol = -1, fade = -1, pri = -1;
  const auto cmd = showduino_audio_parse_command_ex(candidate, arg, sizeof(arg), &vol, &fade, &pri);
  if (wrapped || showduino_audio_cmd_theatrical(cmd)) {
    // Legacy STOP remains a conservative fallback; all energising/playback
    // requests from Show must carry the current execution token.
    if (!wrapped && cmd != SHOWDUINO_AUDIO_CMD_STOP) {
      audioEspNowSend("AUDIO:EXEC:SESSION_REQUIRED", sequence);
      return;
    }
    if (wrapped) {
      if (!showduino_audio_cmd_theatrical(cmd) ||
          audioOwnerMode() != SHOWDUINO_OWNER_SHOW_CONTROLLED) return;
      const auto result = sExecution.inspect(token, sequence, inner);
      if (result != Session::Accepted) {
        char reply[64];
        snprintf(reply, sizeof(reply), "AUDIO:EXEC:%08lx:%lu:%s", (unsigned long)token, (unsigned long)sequence,
                 result == Session::Duplicate ? "DUPLICATE" :
                 result == Session::Stale ? "STALE" : "WRONG_SESSION");
        audioEspNowSend(reply, sequence);
        return;
      }
      char receipt[64];
      if (showduino_audio_cmd_starts_asset(cmd)) {
        snprintf(receipt, sizeof(receipt), "AUDIO:EXEC:%08lx:%lu:RECEIVED", (unsigned long)token, (unsigned long)sequence);
        audioEspNowSend(receipt, sequence);
        bool started = false;
        audioCommandApply(inner, sequence, SHOWDUINO_CMD_ORIGIN_SHOW, &started);
        snprintf(receipt, sizeof(receipt), "AUDIO:EXEC:%08lx:%lu:%s",
                 (unsigned long)token, (unsigned long)sequence, started ? "STARTED" : "FAILED");
        audioEspNowSend(receipt, sequence);
        return;
      }
      /* Non-asset commands: apply first, then report the real outcome.
       * RECEIVED used to confirm VOLUME/PAUSE/STOP before execution, so
       * rejections read as success at the P4 (audit N-11). */
      bool accepted = false;
      audioCommandApply(inner, sequence, SHOWDUINO_CMD_ORIGIN_SHOW, nullptr, &accepted);
      snprintf(receipt, sizeof(receipt), "AUDIO:EXEC:%08lx:%lu:%s",
               (unsigned long)token, (unsigned long)sequence,
               accepted ? "CONFIRMED" : "FAILED");
      audioEspNowSend(receipt, sequence);
      return;
    } else {
      // An unsequenced safety STOP invalidates queued wrapped commands.
      sExecution.clear();
    }
  }
  if (!strncmp(command, "EMERGENCY:STOP", 15) ||
      !strncmp(command, "EMERGENCY:CLEAR", 16)) sExecution.clear();
  const bool emergency = !strncmp(command, "EMERGENCY:STOP", 15) ||
                         !strncmp(command, "EMERGENCY:CLEAR", 16) ||
                         !strncmp(command, "EMERGENCY:PIXEL", 15);
  if (!strncmp(command, "PIXEL:", 6) || emergency) {
    audioPixelProtocolApply(command, sequence, SHOWDUINO_CMD_ORIGIN_SHOW);
  }
  if (!strncmp(command, "PIXEL:", 6) || emergency) {
    if (emergency) audioCommandApply(command, sequence, SHOWDUINO_CMD_ORIGIN_SHOW);
  } else {
    audioCommandApply(command, sequence, SHOWDUINO_CMD_ORIGIN_SHOW);
  }
}

static void handleUsbLine(const String &line) {
  if (!line.length()) return;
  if (nodeDiagHandleLine(line.c_str())) return;
  if (!strncmp(line.c_str(), "PIXEL:", 6)) audioPixelProtocolApply(line.c_str(), 0, SHOWDUINO_CMD_ORIGIN_LOCAL);
  else audioCommandApply(line.c_str(), 0, SHOWDUINO_CMD_ORIGIN_LOCAL);
}

static void pollUsb() {
  while (Serial.available() > 0) {
    const char c = (char)Serial.read();
    if (c == '\r') continue;
    if (c == '\n') {
      sUsbLine.trim();
      if (sUsbLine.length()) handleUsbLine(sUsbLine);
      sUsbLine = "";
    } else if (sUsbLine.length() < 120) {
      sUsbLine += c;
    }
  }
}

static void pollButtons() {
  const LocalButtonEvent ev = localButtonsPoll();
  if (ev.btn == SHOWDUINO_AUDIO_BTN_NONE) return;

  if (ev.btn == SHOWDUINO_AUDIO_BTN_PLAY) {
    Serial.printf("[BUTTON] KEY1 %s\n", ev.longPress ? "LONG" : "SHORT");
  } else if (ev.btn == SHOWDUINO_AUDIO_BTN_VOL_UP) {
    Serial.println("[BUTTON] KEY4 VOL+");
  } else if (ev.btn == SHOWDUINO_AUDIO_BTN_VOL_DOWN) {
    Serial.println("[BUTTON] KEY3 VOL-");
  } else if (ev.btn == SHOWDUINO_AUDIO_BTN_PREV) {
    Serial.println("[BUTTON] KEY5 PREV");
  } else if (ev.btn == SHOWDUINO_AUDIO_BTN_NEXT) {
    Serial.println("[BUTTON] KEY6 NEXT");
  }

  if (!showduino_audio_button_allowed(audioNodeState(),
                                      audioNodeStateShowControlled() ? 1 : 0,
                                      ev.btn)) {
    return;
  }

  if (ev.btn == SHOWDUINO_AUDIO_BTN_PLAY) {
    if (ev.longPress) {
      if (audioPlaybackActive() || audioPlaybackPaused()) audioCommandLocalStop();
      else nodeDiagPrintStatus();
    } else {
      audioCommandLocalTestToggle();
    }
  } else if (ev.btn == SHOWDUINO_AUDIO_BTN_VOL_UP) {
    audioCommandNudgeVolume(5);
  } else if (ev.btn == SHOWDUINO_AUDIO_BTN_VOL_DOWN) {
    audioCommandNudgeVolume(-5);
  } else if (ev.btn == SHOWDUINO_AUDIO_BTN_PREV) {
    audioCommandLocalPrev();
  } else if (ev.btn == SHOWDUINO_AUDIO_BTN_NEXT) {
    audioCommandLocalNext();
  }
}

void setup() {
  Serial.begin(115200);
  delay(200);
  audioPixelEngineSafeGpio();
  nodeDiagBegin();
  audioNodeStateBegin(SHOWDUINO_AUDIO_ST_BOOTING);
  audioStatusPixelBegin();

  const bool codecOk = audioCodecBegin();
  const bool sdOk = audioStorageBegin();
  audioPlaybackBegin();
  localButtonsBegin();
  audioEspNowBegin();
  audioEspNowSetHandler(onEspNowCommand);

  if (!codecOk) {
    audioNodeStateSetFault(SHOWDUINO_AUDIO_FAIL_CODEC);
  } else if (!sdOk) {
    audioNodeStateSetFault(SHOWDUINO_AUDIO_FAIL_NO_STORAGE);
  } else {
    audioNodeStateSet(SHOWDUINO_AUDIO_ST_IDLE);
  }

  audioCommandBegin(audioStorageConfig().volume);
  audioInputBegin();
  nodeConfigBegin("sdaudio");
  audioPixelNodeStateBegin(SHOWDUINO_PIXEL_ST_BOOTING);
  char mac[24];
  audioEspNowMacString(mac, sizeof(mac));
  audioPixelIdentityBegin(mac);
  audioPixelEngineApplyPersisted();
  audioPixelProtocolBegin();
  nodeDiagPrintBootBanner();
  audioCommandAnnounce();
}

void loop() {
  const uint32_t t0 = micros();
  if (audioOwnerMode() != SHOWDUINO_OWNER_SHOW_CONTROLLED) sExecution.clear();
  audioEspNowProcessCommands();
  pollUsb();
  pollButtons();
  audioStorageLoop();
  audioInputService();
  audioCommandService();
  audioCodecService();
  audioPixelEngineService();
  audioStatusPixelService();
  audioPixelProtocolService();
  nodeDiagServiceLed();
  nodeDiagMarkLoop(micros() - t0);
}
