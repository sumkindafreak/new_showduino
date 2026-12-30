#include "LampProtocol.h"
#include "LampEngine.h"
#include "LampNodeState.h"
#include "LampConfig.h"
#include "LampSensors.h"
#include "LampMotion.h"
#include "LampAudio.h"
#include "LocalControls.h"
#include "LampWeb.h"
#include "EspNowLampTransport.h"
#include "../BoardConfig.h"
#include "../../../protocol/showduino_lamp_node.h"
#include "../../../protocol/showduino_carbide_lamp.h"
#include "../../../protocol/showduino_lamp_motion.h"
#include "../../../protocol/showduino_node_packet.h"
#include "../../../protocol/showduino_log.h"

static uint32_t sLastAnnounce = 0;
static uint32_t sActiveSeq = 0;
static uint32_t sApDueMs = 0;

static bool isRoutine(const char *line) {
  if (!line) return true;
  if (!strncmp(line, "ANNOUNCE:", 9)) return true;
  if (!strncmp(line, "STATUS:", 7)) return true;
  if (!strncmp(line, "SENSORS:", 8)) return true;
  if (!strncmp(line, "LAMP:OWNED:", 11)) return true;
  if (!strncmp(line, "LAMP:CAPS:", 10)) return true;
  if (!strncmp(line, "LAMP:ID:", 8)) return true;
  return false;
}

static void report(const char *line, uint32_t seq) {
  if (!line || !line[0]) return;
  if (isRoutine(line)) {
    SD_LOGT("LAMP", "%s", line);
  } else if (strstr(line, "EMERGENCY") || strstr(line, "FAILED") || strstr(line, "FAULT")) {
    SD_LOGW("LAMP", "%s", line);
  } else {
    SD_LOGI("LAMP", "%s", line);
  }
  lampNodeStateSetLastResult(line);
  lampEspNowSend(line, seq);
}

static void formatAnnounce(char *out, size_t n) {
  char mac[24];
  lampEspNowMacString(mac, sizeof(mac));
  snprintf(out, n, "ANNOUNCE:%s:%s:%s", mac, SHOWDUINO_LAMP_NODE_FW,
           lampNodeStateName());
}

void lampProtocolFormatStatus(char *out, size_t n) {
  snprintf(out, n, "STATUS:%s:B%u:%s:%s",
           lampNodeStateName(),
           (unsigned)lampEngineBrightness(),
           lampEngineActive() ? lampEngineFxToken() : "-",
           lampNodeStateFault());
}

void lampProtocolFormatSensors(char *out, size_t n) {
  const ShowduinoBlowDetector *blow = lampSensorsBlow();
  const char *blowTok = "IDLE";
  if (blow) {
    if (blow->classified == SHOWDUINO_BLOW_SUSTAINED) blowTok = "DETECTED";
    else if (blow->classified == SHOWDUINO_BLOW_PUFF) blowTok = "PUFF";
    else if (showduino_blow_detected(blow)) blowTok = "ACTIVE";
  }
  int32_t micPct = -1;
  if (blow && blow->threshold > 0) {
    const int32_t delta = blow->filtered - blow->baseline;
    if (delta > 0) {
      micPct = (delta * 100) / blow->threshold;
      if (micPct > 100) micPct = 100;
    } else {
      micPct = 0;
    }
  }
  char micBuf[8];
  if (micPct < 0) strncpy(micBuf, "-", sizeof(micBuf));
  else snprintf(micBuf, sizeof(micBuf), "%ld", (long)micPct);

  const char *motionTok = "UNCONF";
  if (lampMotionHardwareConfirmed()) {
    motionTok = lampMotionActive() ? "DETECTED" : "CLEAR";
  }

  int32_t lightN = showduino_lamp_light_normalized(lampSensorsLightRaw(),
                                                   lampConfigLightScale());
  char lightBuf[8];
  if (lightN < 0) strncpy(lightBuf, "-", sizeof(lightBuf));
  else snprintf(lightBuf, sizeof(lightBuf), "%ld", (long)lightN);

  const int32_t voltMv = lampSensorsVoltMv();
  char voltBuf[12];
  if (voltMv < 0) strncpy(voltBuf, "-", sizeof(voltBuf));
  else snprintf(voltBuf, sizeof(voltBuf), "%ld", (long)voltMv);

  const char *audioTok = lampAudioCurrentRole();
  if (!audioTok || !audioTok[0] || !strcmp(audioTok, "NONE")) {
    audioTok = lampAudioStatus();
  }

  snprintf(out, n, "SENSORS:%s:%s:%s:%s:%s:%s:%s",
           lampLocalPressed() ? "PRESSED" : "RELEASED",
           micBuf,
           blowTok,
           motionTok,
           lightBuf,
           voltBuf,
           audioTok ? audioTok : "-");
}

void lampProtocolPublishSensors(bool force) {
  static char sLast[96] = "";
  static uint32_t sLastMs = 0;
  const uint32_t now = millis();
  if (!force && (now - sLastMs) < 1500UL) return;
  char line[96];
  lampProtocolFormatSensors(line, sizeof(line));
  if (!force && !strcmp(line, sLast)) {
    sLastMs = now;
    return;
  }
  strncpy(sLast, line, sizeof(sLast) - 1);
  sLast[sizeof(sLast) - 1] = 0;
  sLastMs = now;
  report(line, 0);
}

void lampProtocolBegin() {
  sLastAnnounce = 0;
  sActiveSeq = 0;
  if (!sApDueMs) sApDueMs = millis() + 400UL;
}

static void accepted(uint32_t sequence) {
  sActiveSeq = sequence;
  char acc[48];
  snprintf(acc, sizeof(acc), "LAMP:ACCEPTED:%lu", (unsigned long)sequence);
  report(acc, sequence);
  char fx[64];
  snprintf(fx, sizeof(fx), "LAMP:FX:%s", lampEngineFxToken());
  report(fx, sequence);
  char started[48];
  snprintf(started, sizeof(started), "LAMP:STARTED:%lu", (unsigned long)sequence);
  report(started, sequence);
}

static void goIdle() {
  lampEngineApplyEvent(SHOWDUINO_CARBIDE_EV_EXTINGUISH);
}

static void onOwnerEdges() {
  if (lampOwnerEnteredShow()) {
    SD_LOGI("LAMP", "SHOWDUINO MODE — P4 authoritative, waiting for sync");
    lampEngineStopIdentify();
    /* Keep the current flame. Do not apply stale P4 FX. */
  }
  if (lampOwnerLostAuthority()) {
    SD_LOGW("LAMP", "Show-control GRANT timeout — extinguish, then standalone");
    goIdle();
    char line[64];
    snprintf(line, sizeof(line), "LAMP:FAILED:%lu:%s",
             (unsigned long)sActiveSeq,
             showduino_lamp_fail_name(SHOWDUINO_LAMP_FAIL_COMMS_TIMEOUT));
    report(line, sActiveSeq);
  } else if (lampOwnerEnteredStandalone()) {
    SD_LOGI("LAMP", "STANDALONE MODE — local carbide authority");
  }
}

void lampProtocolApply(const char *command, uint32_t sequence, ShowduinoCmdOrigin origin) {
  if (!command || !command[0]) return;
  lampNodeStateSetLastCommand(command);
  if (origin == SHOWDUINO_CMD_ORIGIN_SHOW) lampNodeStateNoteComms();

  /* Identify/blink for paired-system adoption (Stage 1): jewel sequence,
   * never during emergency. */
  if (!strcmp(command, "LAMP:IDENTIFY") || !strcmp(command, "IDENTIFY")) {
    char line[64];
    if (lampNodeState() == SHOWDUINO_LAMP_ST_EMERGENCY ||
        !lampEngineStartIdentify()) {
      snprintf(line, sizeof(line), "LAMP:FAILED:%lu:IDENTIFY",
               (unsigned long)sequence);
    } else {
      snprintf(line, sizeof(line), "LAMP:ACCEPTED:%lu",
               (unsigned long)sequence);
    }
    report(line, sequence);
    return;
  }

  ShowduinoLampCommand parsed;
  const ShowduinoLampCmd cmd = showduino_lamp_parse_command(command, &parsed);
  if (cmd == SHOWDUINO_LAMP_CMD_NONE) {
    char line[64];
    snprintf(line, sizeof(line), "LAMP:FAILED:%lu:%s",
             (unsigned long)sequence,
             showduino_lamp_fail_name(SHOWDUINO_LAMP_FAIL_BAD_COMMAND));
    report(line, sequence);
    return;
  }

  if (!showduino_lamp_id_matches(parsed.logicalId, lampConfigId())) {
    char line[64];
    snprintf(line, sizeof(line), "LAMP:FAILED:%lu:%s",
             (unsigned long)sequence,
             showduino_lamp_fail_name(SHOWDUINO_LAMP_FAIL_WRONG_ID));
    report(line, sequence);
    return;
  }

  if (origin == SHOWDUINO_CMD_ORIGIN_SHOW &&
      (cmd == SHOWDUINO_LAMP_CMD_OWN_GRANT || cmd == SHOWDUINO_LAMP_CMD_STATUS ||
       showduino_lamp_cmd_theatrical(cmd))) {
    lampOwnerApplyEvent(cmd == SHOWDUINO_LAMP_CMD_OWN_GRANT
                            ? SHOWDUINO_OWNER_EV_GRANT
                            : SHOWDUINO_OWNER_EV_KEEP);
    onOwnerEdges();
  }

  const ShowduinoLampFail gate =
      showduino_lamp_can_accept_ex(lampNodeState(), cmd, origin);
  if (gate != SHOWDUINO_LAMP_FAIL_NONE) {
    char line[64];
    snprintf(line, sizeof(line), "LAMP:FAILED:%lu:%s",
             (unsigned long)sequence, showduino_lamp_fail_name(gate));
    report(line, sequence);
    return;
  }

  if (cmd == SHOWDUINO_LAMP_CMD_OWN_GRANT) {
    char line[48];
    snprintf(line, sizeof(line), "LAMP:OWNED:%lu", (unsigned long)sequence);
    report(line, sequence);
    return;
  }

  if (cmd == SHOWDUINO_LAMP_CMD_EMERGENCY_STOP) {
    lampEngineOnEmergency(true);
    lampOwnerApplyEvent(SHOWDUINO_OWNER_EV_EMERGENCY_STOP);
    char line[48];
    snprintf(line, sizeof(line), "LAMP:EMERGENCY:%lu", (unsigned long)sequence);
    report(line, sequence);
    return;
  }

  if (cmd == SHOWDUINO_LAMP_CMD_EMERGENCY_CLEAR) {
    lampEngineOnEmergency(false);
    lampOwnerApplyEvent(SHOWDUINO_OWNER_EV_EMERGENCY_CLEAR);
    goIdle();
    char line[48];
    snprintf(line, sizeof(line), "LAMP:IDLE:%lu", (unsigned long)sequence);
    report(line, sequence);
    return;
  }

  if (cmd == SHOWDUINO_LAMP_CMD_OFF || cmd == SHOWDUINO_LAMP_CMD_STOP ||
      cmd == SHOWDUINO_LAMP_CMD_EXTINGUISH) {
    goIdle();
    char line[48];
    snprintf(line, sizeof(line), "LAMP:IDLE:%lu", (unsigned long)sequence);
    report(line, sequence);
    return;
  }

  if (cmd == SHOWDUINO_LAMP_CMD_BRIGHTNESS) {
    lampEngineSetBrightness(parsed.brightness);
    lampConfigSetBrightness(parsed.brightness);
    char line[32];
    snprintf(line, sizeof(line), "LAMP:BRIGHTNESS:%u",
             (unsigned)lampEngineBrightness());
    report(line, sequence);
    return;
  }

  if (cmd == SHOWDUINO_LAMP_CMD_STATUS) {
    char line[96];
    lampProtocolFormatStatus(line, sizeof(line));
    report(line, sequence);
    char caps[96];
    snprintf(caps, sizeof(caps), "LAMP:CAPS:%s", SHOWDUINO_LAMP_CAPS);
    report(caps, sequence);
    char id[40];
    snprintf(id, sizeof(id), "LAMP:ID:%s", lampConfigId());
    report(id, sequence);
    lampProtocolPublishSensors(true);
    return;
  }

  if (cmd == SHOWDUINO_LAMP_CMD_LIST) {
    /* Advertise only FX this lamp can actually run (audit N-11). */
    uint16_t total = 0;
    for (uint16_t i = 0; i < SHOWDUINO_LAMP_FX_COUNT; i++) {
      if (showduino_carbide_fx_supported((ShowduinoLampFx)i)) total++;
    }
    uint16_t page = 0;
    uint16_t emitted = 0;
    while (emitted < total) {
      char line[SHOWDUINO_NODE_COMMAND_MAX];
      size_t n = (size_t)snprintf(line, sizeof(line), "LAMP:LIST:%u:%u:",
                                  (unsigned)page, (unsigned)total);
      uint16_t inPage = 0;
      uint16_t seen = 0;
      for (uint16_t i = 0; i < SHOWDUINO_LAMP_FX_COUNT && inPage < 8; i++) {
        if (!showduino_carbide_fx_supported((ShowduinoLampFx)i)) continue;
        if (seen++ < emitted) continue;
        const ShowduinoLampFxInfo *info =
            showduino_lamp_fx_info((ShowduinoLampFx)i);
        n += (size_t)snprintf(line + n, sizeof(line) - n, "%s%s",
                              inPage ? "," : "", info ? info->token : "?");
        inPage++;
      }
      report(line, sequence);
      emitted = (uint16_t)(emitted + inPage);
      page++;
      if (page > 8) break;
    }
    return;
  }

  if (cmd == SHOWDUINO_LAMP_CMD_AUDIO) {
    switch (parsed.audio) {
      case SHOWDUINO_LAMP_AUDIO_FLICK:
        lampAudioPlay(SHOWDUINO_LAMP_SND_STRIKE);
        break;
      case SHOWDUINO_LAMP_AUDIO_IGNITION:
        lampAudioPlay(SHOWDUINO_LAMP_SND_IGNITION);
        break;
      case SHOWDUINO_LAMP_AUDIO_FLAME_LOOP:
        lampAudioPlay(SHOWDUINO_LAMP_SND_BURN_LOOP);
        break;
      case SHOWDUINO_LAMP_AUDIO_EMERGENCY:
        lampAudioPlay(SHOWDUINO_LAMP_SND_EMERGENCY);
        break;
      case SHOWDUINO_LAMP_AUDIO_STOP:
      default:
        lampAudioStop();
        break;
    }
    char line[48];
    snprintf(line, sizeof(line), "LAMP:ACCEPTED:%lu", (unsigned long)sequence);
    report(line, sequence);
    lampProtocolPublishSensors(true);
    return;
  }

  if (cmd == SHOWDUINO_LAMP_CMD_JEWEL_TEST) {
    if (!lampEngineStartJewelTest()) {
      char line[64];
      snprintf(line, sizeof(line), "LAMP:FAILED:%lu:%s",
               (unsigned long)sequence,
               showduino_lamp_fail_name(SHOWDUINO_LAMP_FAIL_EMERGENCY));
      report(line, sequence);
      return;
    }
    accepted(sequence);
    return;
  }

  if (cmd == SHOWDUINO_LAMP_CMD_IGNITE || cmd == SHOWDUINO_LAMP_CMD_TEST) {
    if (cmd == SHOWDUINO_LAMP_CMD_TEST && lampEngineFlameLit()) {
      goIdle();
      char line[48];
      snprintf(line, sizeof(line), "LAMP:IDLE:%lu", (unsigned long)sequence);
      report(line, sequence);
      return;
    }
    if (lampOwnerMode() != SHOWDUINO_OWNER_SHOW_CONTROLLED &&
        showduino_blow_blocks_ignite(lampSensorsBlow())) {
      Serial.println("[LAMP] Ignition blocked — waiting for blow release");
      char line[64];
      snprintf(line, sizeof(line), "LAMP:FAILED:%lu:BLOW_ACTIVE",
               (unsigned long)sequence);
      report(line, sequence);
      lampProtocolPublishSensors(true);
      return;
    }
    if (parsed.brightness <= SHOWDUINO_LAMP_BRI_MAX) {
      lampEngineSetBrightness(parsed.brightness);
    }
    lampEngineApplyEvent(SHOWDUINO_CARBIDE_EV_IGNITE);
    accepted(sequence);
    return;
  }

  if (cmd == SHOWDUINO_LAMP_CMD_SOLID) {
    if (parsed.brightness <= SHOWDUINO_LAMP_BRI_MAX) {
      lampEngineSetBrightness(parsed.brightness);
    }
    lampEngineSetSolid(parsed.r, parsed.g, parsed.b);
    accepted(sequence);
    return;
  }

  if (cmd == SHOWDUINO_LAMP_CMD_FX) {
    /* Honest acceptance (audit N-11): named Showduino FX do not exist on
     * the carbide machine, and flame-shaped FX from an unlit lamp did
     * nothing while reporting STARTED. */
    if (!showduino_carbide_fx_supported(parsed.fx)) {
      char line[64];
      snprintf(line, sizeof(line), "LAMP:FAILED:%lu:UNKNOWN_FX",
               (unsigned long)sequence);
      report(line, sequence);
      return;
    }
    if (showduino_carbide_fx_needs_flame(parsed.fx) && !lampEngineFlameLit()) {
      char line[64];
      snprintf(line, sizeof(line), "LAMP:FAILED:%lu:NOT_LIT",
               (unsigned long)sequence);
      report(line, sequence);
      return;
    }
    if (parsed.brightness <= SHOWDUINO_LAMP_BRI_MAX) {
      lampEngineSetBrightness(parsed.brightness);
    }
    lampEngineSetCompatFx(parsed.fx, parsed.speed, parsed.intensity);
    accepted(sequence);
  }
}

void lampProtocolLocalIgnite() {
  if (lampNodeState() == SHOWDUINO_LAMP_ST_EMERGENCY) {
    Serial.println("[LAMP] Ignition blocked — emergency");
    return;
  }
  if (lampEngineFlameLit()) {
    Serial.println("[LAMP] Local striker: already lit");
    return;
  }
  if (lampOwnerMode() != SHOWDUINO_OWNER_SHOW_CONTROLLED &&
        showduino_blow_blocks_ignite(lampSensorsBlow())) {
    Serial.println("[LAMP] Local striker blocked — waiting for blow release");
    return;
  }
  Serial.println("[LAMP] Local striker → IGNITE");
  lampProtocolApply("LAMP:IGNITE", 0, SHOWDUINO_CMD_ORIGIN_LOCAL);
}

void lampProtocolAnnounce() {
  char line[96];
  formatAnnounce(line, sizeof(line));
  lampEspNowSend(line, 0);
}

void lampProtocolService() {
  lampEspNowService();
  lampOwnerTick();
  onOwnerEdges();

  // Local mic reactions belong to standalone mode; P4 owns managed lamp effects.
  const bool allowLocalBlow = lampOwnerMode() != SHOWDUINO_OWNER_SHOW_CONTROLLED;
  const ShowduinoBlowDetector *blowDet = lampSensorsBlow();
  uint8_t stress = 0;
  if (allowLocalBlow && blowDet && blowDet->threshold > 0) {
    const int32_t delta = blowDet->filtered - blowDet->baseline;
    if (delta > 0) {
      int32_t n = (delta * 100) / blowDet->threshold;
      if (n > 100) n = 100;
      if (blowDet->blowMs) {
        const int32_t d = (int32_t)((blowDet->aboveMs * 100u) / blowDet->blowMs);
        if (d > n) n = d > 100 ? 100 : d;
      }
      stress = (uint8_t)n;
    }
  }
  if (lampEngineEmergency() ||
      (blowDet && showduino_blow_ready(blowDet) &&
       !lampEngineFlameLit())) {
    stress = 0;
  }
  lampEngineSetBlowStress((!allowLocalBlow || lampEngineEmergency()) ? 0 : stress);

  const ShowduinoBlowClass blow = lampSensorsTakeBlowEvent();
  if (allowLocalBlow && lampNodeState() != SHOWDUINO_LAMP_ST_EMERGENCY) {
    if (blow == SHOWDUINO_BLOW_SUSTAINED && lampEngineFlameLit()) {
      lampEngineApplyEvent(SHOWDUINO_CARBIDE_EV_BLOW);
      Serial.println("[LAMP] Sustained blow → EXTINGUISH");
      lampProtocolPublishSensors(true);
    } else if (blow == SHOWDUINO_BLOW_PUFF && lampEngineFlameLit()) {
      lampEngineApplyEvent(SHOWDUINO_CARBIDE_EV_PUFF);
    } else if (blow == SHOWDUINO_BLOW_RELEASE) {
      lampEngineSetBlowStress(0);
      lampEngineApplyEvent(SHOWDUINO_CARBIDE_EV_BLOW_END);
      Serial.println("[LAMP] Blow released — detector re-armed");
      lampProtocolPublishSensors(true);
    }
  }

  const ShowduinoMotionEvent motion = lampMotionTakeEvent();
  if (motion == SHOWDUINO_MOTION_EV_CLEAR) {
    static uint32_t sLastClearLog = 0;
    if ((millis() - sLastClearLog) >= 1000UL) {
      sLastClearLog = millis();
      Serial.println("[MOTION] CLEAR");
    }
  } else if (motion == SHOWDUINO_MOTION_EV_ACTIVE) {
    const ShowduinoMotionDecision dec = showduino_motion_decide_ex(
        motion, lampConfigMotionEnabled(), lampConfigMotionAction(),
        lampNodeState(), lampEngineCarbide(),
        lampMotionHardwareConfirmed() ? 1 : 0);
    const char *cmd = showduino_motion_protocol_command(dec);
    const bool theatrical = cmd[0] != 0;
    static uint32_t sLastDetectLog = 0;
    if (theatrical || (millis() - sLastDetectLog) >= 1000UL) {
      sLastDetectLog = millis();
      Serial.printf("[MOTION] DETECTED decide=%s action=%s pin=%s\n",
                    showduino_motion_decision_name(dec),
                    showduino_motion_action_name(lampConfigMotionAction()),
                    lampMotionPhysicalStatus());
    }
    if (cmd[0]) {
      lampProtocolApply(cmd, 0, SHOWDUINO_CMD_ORIGIN_LOCAL);
    }
  }

  lampProtocolPublishSensors(false);

  if (sApDueMs && (int32_t)(millis() - sApDueMs) >= 0) {
    sApDueMs = 0;
    lampWebEnsure();
  }
  lampWebService();

  const uint32_t announceMs =
      (lampNodeState() == SHOWDUINO_LAMP_ST_SHOW_CONTROLLED)
          ? SHOWDUINO_LAMP_ANNOUNCE_MS
          : SHOWDUINO_LAMP_ANNOUNCE_SEARCH_MS;
  if ((millis() - sLastAnnounce) >= announceMs) {
    sLastAnnounce = millis();
    lampProtocolAnnounce();
  }
}
