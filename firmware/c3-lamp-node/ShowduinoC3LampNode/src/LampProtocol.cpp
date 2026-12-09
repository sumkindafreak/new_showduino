#include "LampProtocol.h"
#include "../../../protocol/showduino_reconcile_frames.h"
#include "LampEngine.h"
#include "LampNodeState.h"
#include "EspNowLampTransport.h"
#include "../BoardConfig.h"
#include "../../../protocol/showduino_lamp_node.h"
#include "../../../protocol/showduino_cue_dedup.h"
#include "../../../protocol/showduino_show_clock.h"
#include "../../../protocol/showduino_node_packet.h"
#include "../../../protocol/showduino_log.h"

static uint32_t sLastAnnounce = 0;
static uint32_t sActiveSeq = 0;
// AUD-M08 (Round 3): last routed seq processed from the P4 (any show
// command). Reported as LASTSEQ in the reconcile snapshot so the P4
// can tell which of its cues the node actually saw before the outage.
static uint32_t sLastRoutedSeq = 0;
// Round-2 retry deduplication + show clock (pause/resume). A retried
// FX/IGNITE re-sends LAMP:ACCEPTED without restarting the flame, so a
// lost ACK can never restart an effect mid-burn.
static ShowduinoCueDedup::CueDedup sDedup;
static ShowduinoShowClock::ShowClock sShowClock;

static bool isRoutineLampReport(const char *line) {
  if (!line) return true;
  if (!strncmp(line, "ANNOUNCE:", 9)) return true;
  if (!strncmp(line, "STATUS:", 7)) return true;
  if (!strncmp(line, "RECONCILE:SNAPSHOT:", 19)) return true;
  if (!strncmp(line, "LAMP:OWNED:", 11)) return true;
  if (!strncmp(line, "LAMP:CAPS:", 10)) return true;
  return false;
}

static void report(const char *line, uint32_t seq) {
  if (!line || !line[0]) return;
  if (isRoutineLampReport(line)) {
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

void lampProtocolBegin() {
  sLastAnnounce = 0;
  sActiveSeq = 0;
}

static void goIdle() {
  lampEngineOff();
  if (lampNodeState() == SHOWDUINO_LAMP_ST_FAULT ||
      lampNodeState() == SHOWDUINO_LAMP_ST_EMERGENCY) {
    return;
  }
  if (lampNodeStateShowControlled() &&
      lampNodeStateAuthorityFresh(SHOWDUINO_LAMP_COMMS_TIMEOUT_MS)) {
    lampNodeStateSet(SHOWDUINO_LAMP_ST_SHOW_CONTROLLED);
  } else {
    lampNodeStateSetShowControlled(false);
    lampNodeStateSet(lampEspNowHaveComms() ? SHOWDUINO_LAMP_ST_STANDALONE
                                           : SHOWDUINO_LAMP_ST_SEARCHING);
  }
}

static void startFx(const ShowduinoLampCommand &parsed, uint32_t sequence, bool fromShow) {
  if (parsed.brightness <= SHOWDUINO_LAMP_BRI_MAX) {
    lampEngineSetBrightness(parsed.brightness);
  }
  if (parsed.cmd == SHOWDUINO_LAMP_CMD_SOLID) {
    lampEngineSetSolid(parsed.r, parsed.g, parsed.b);
  } else {
    lampEngineSetFx(parsed.fx, parsed.speed, parsed.intensity);
  }
  if (fromShow) {
    lampNodeStateSetShowControlled(true);
    lampNodeStateSet(SHOWDUINO_LAMP_ST_SHOW_CONTROLLED);
  } else if (lampNodeState() != SHOWDUINO_LAMP_ST_SHOW_CONTROLLED) {
    lampNodeStateSet(SHOWDUINO_LAMP_ST_STANDALONE);
  }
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

void lampProtocolApply(const char *command, uint32_t sequence, bool fromShow) {
  if (!command || !command[0]) return;
  lampNodeStateSetLastCommand(command);
  if (fromShow) lampNodeStateNoteComms();
  // AUD-M08 (Round 3): remember the last routed seq from the P4 for
  // the reconcile snapshot (LASTSEQ).
  if (fromShow && sequence && strcmp(command, "LAMP:RECONCILE")) sLastRoutedSeq = sequence;

  // Round-2 pause/resume: show-clock commands arrive as
  // LAMP:NODE:<id>:SHOW:... or LAMP:SHOW:... (P4 broadcast). They run
  // before command parsing: a pause must freeze the flame even
  // without a fresh grant. Emergency refuses them, and a pause
  // interrupted by ESTOP stays refused after the clear until a fresh
  // show (SHOW:CLOCK:0).
  {
    const char *show = strstr(command, "SHOW:");
    if (show && (show == command || show[-1] == ':')) {
      const bool emergency = lampEngineEmergency();
      uint32_t showMs = 0;
      if (ShowduinoShowClock::ShowClock::parseShowTime(show, "SHOW:PAUSE:", &showMs)) {
        char line[64];
        if (sShowClock.paused && lampEngineShowPaused()) {
          sShowClock.pause(showMs, millis(), emergency);
          snprintf(line, sizeof(line), "LAMP:SHOW:PAUSED:%lu", (unsigned long)showMs);
        } else if (sShowClock.pause(showMs, millis(), emergency) &&
                   lampEngineOnShowPaused(millis())) {
          snprintf(line, sizeof(line), "LAMP:SHOW:PAUSED:%lu", (unsigned long)showMs);
        } else {
          snprintf(line, sizeof(line), "LAMP:SHOW:PAUSE:REJECTED:EMERGENCY");
        }
        report(line, sequence);
        return;
      }
      if (ShowduinoShowClock::ShowClock::parseShowTime(show, "SHOW:RESUME:", &showMs)) {
        char line[64];
        if (sShowClock.estopWhilePaused) {
          snprintf(line, sizeof(line),
                   "LAMP:SHOW:RESUME:REJECTED:ESTOP_INTERRUPTED_PAUSE");
        } else if (sShowClock.resume(showMs, millis(), emergency)) {
          lampEngineOnShowResumed(millis());
          snprintf(line, sizeof(line), "LAMP:SHOW:RESUMED:%lu", (unsigned long)showMs);
        } else {
          snprintf(line, sizeof(line), "LAMP:SHOW:RESUME:REJECTED:EMERGENCY");
        }
        report(line, sequence);
        return;
      }
      if (ShowduinoShowClock::ShowClock::parseShowTime(show, "SHOW:CLOCK:", &showMs)) {
        if (!sShowClock.apply(show, millis(), emergency)) {
          report("LAMP:SHOW:CLOCK:REJECTED:EMERGENCY", sequence);
        }
        return;
      }
      report("LAMP:FAILED:0:BAD_COMMAND", sequence);
      return;
    }
  }

  // AUD-M08 (Round 3): reconcile snapshot query. Read-only: answered
  // even while the emergency is latched and before the ownership gate.
  // The C3 lamp has no logical id, so the MAC is its identity (the P4
  // falls back to the MAC when no LAMP:ID: was ever seen).
  if (!strcmp(command, "LAMP:RECONCILE")) {
    if (!(fromShow) || !sequence) return;
    char mac[24];
    char line[ShowduinoReconcileFrames::kMaxSnapshot + 1];
    lampEspNowMacString(mac, sizeof(mac));
    const int formattedLength = snprintf(line, sizeof(line),
             "RECONCILE:SNAPSHOT:LAMP:ID=%s:LASTSEQ=%lu:SHOWMS=%lu:EM=%u:CLOCK=1:"
             "FX=%s:ACTIVE=%u",
             mac, (unsigned long)sLastRoutedSeq,
             (unsigned long)sShowClock.now(millis()),
             lampEngineEmergency() ? 1u : 0u,
             lampEngineActive() ? lampEngineFxToken() : "-",
             lampEngineActive() ? 1u : 0u);
    const bool sent = ShowduinoReconcileFrames::sendSnapshot(
        line, formattedLength, sizeof(line), sequence, lampEspNowSend);
    if (!sent) Serial.println("[LAMP] Reconcile snapshot refused or incomplete");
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

  const ShowduinoCmdOrigin origin =
      fromShow ? SHOWDUINO_CMD_ORIGIN_SHOW : SHOWDUINO_CMD_ORIGIN_LOCAL;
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
    lampNodeStateSetShowControlled(true);
    lampNodeStateSet(SHOWDUINO_LAMP_ST_SHOW_CONTROLLED);
    char line[48];
    snprintf(line, sizeof(line), "LAMP:OWNED:%lu", (unsigned long)sequence);
    report(line, sequence);
    return;
  }

  if (cmd == SHOWDUINO_LAMP_CMD_EMERGENCY_STOP) {
    lampEngineOnEmergency(true);
    sShowClock.onEmergency(millis());
    lampNodeStateSetShowControlled(false);
    lampNodeStateSet(SHOWDUINO_LAMP_ST_EMERGENCY);
    char line[48];
    snprintf(line, sizeof(line), "LAMP:EMERGENCY:%lu", (unsigned long)sequence);
    report(line, sequence);
    return;
  }

  if (cmd == SHOWDUINO_LAMP_CMD_EMERGENCY_CLEAR) {
    lampEngineOnEmergency(false);
    // The clock latch is NOT cleared here on purpose: if ESTOP fired
    // while paused, RESUME stays refused until a fresh show.
    sShowClock.onEmergencyCleared();
    lampNodeStateSetShowControlled(false);
    if (lampNodeState() != SHOWDUINO_LAMP_ST_FAULT) {
      lampNodeStateSet(lampEspNowHaveComms() ? SHOWDUINO_LAMP_ST_STANDALONE
                                             : SHOWDUINO_LAMP_ST_SEARCHING);
    }
    char line[48];
    snprintf(line, sizeof(line), "LAMP:IDLE:%lu", (unsigned long)sequence);
    report(line, sequence);
    return;
  }

  // Round-2 retry deduplication: a show-origin FX / SOLID / OFF /
  // STOP / IGNITE / EXTINGUISH with a non-zero seq that this node
  // already executed is a lost-ACK retry. Re-send LAMP:ACCEPTED
  // without restarting the flame (or re-extinguishing it). A stale
  // seq is never executed.
  if (fromShow && sequence &&
      (cmd == SHOWDUINO_LAMP_CMD_SOLID || cmd == SHOWDUINO_LAMP_CMD_FX ||
       cmd == SHOWDUINO_LAMP_CMD_OFF || cmd == SHOWDUINO_LAMP_CMD_STOP ||
       cmd == SHOWDUINO_LAMP_CMD_IGNITE || cmd == SHOWDUINO_LAMP_CMD_EXTINGUISH)) {
    const ShowduinoCueDedup::DedupResult seen =
        sDedup.shouldExecute(sequence, command);
    if (seen == ShowduinoCueDedup::DedupResult::Duplicate) {
      char acc[48];
      snprintf(acc, sizeof(acc), "LAMP:ACCEPTED:%lu", (unsigned long)sequence);
      report(acc, sequence);
      return;
    }
    if (seen == ShowduinoCueDedup::DedupResult::Stale) {
      char line[64];
      snprintf(line, sizeof(line), "LAMP:FAILED:%lu:STALE", (unsigned long)sequence);
      report(line, sequence);
      return;
    }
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
    return;
  }

  if (cmd == SHOWDUINO_LAMP_CMD_LIST) {
    uint16_t start = 0, count = 0;
    showduino_lamp_list_slice(0, &start, &count);
    char line[SHOWDUINO_NODE_COMMAND_MAX];
    size_t n = (size_t)snprintf(line, sizeof(line), "LAMP:LIST:0:%u:",
                                (unsigned)SHOWDUINO_LAMP_FX_COUNT);
    for (uint16_t i = 0; i < count && n + 2 < sizeof(line); i++) {
      const ShowduinoLampFxInfo *info =
          showduino_lamp_fx_info((ShowduinoLampFx)(start + i));
      n += (size_t)snprintf(line + n, sizeof(line) - n, "%s%s",
                            i ? "," : "", info ? info->token : "?");
    }
    report(line, sequence);
    uint16_t page = 1;
    for (;;) {
      showduino_lamp_list_slice(page, &start, &count);
      if (count == 0) break;
      n = (size_t)snprintf(line, sizeof(line), "LAMP:LIST:%u:%u:",
                           (unsigned)page, (unsigned)SHOWDUINO_LAMP_FX_COUNT);
      for (uint16_t i = 0; i < count && n + 2 < sizeof(line); i++) {
        const ShowduinoLampFxInfo *info =
            showduino_lamp_fx_info((ShowduinoLampFx)(start + i));
        n += (size_t)snprintf(line + n, sizeof(line) - n, "%s%s",
                              i ? "," : "", info ? info->token : "?");
      }
      report(line, sequence);
      page++;
      if (page > 8) break;
    }
    return;
  }

  if (cmd == SHOWDUINO_LAMP_CMD_TEST) {
    parsed.cmd = SHOWDUINO_LAMP_CMD_FX;
    parsed.fx = SHOWDUINO_LAMP_FX_CARBIDE_FLAME;
    parsed.speed = 0;
    parsed.intensity = 255;
    startFx(parsed, sequence, fromShow);
    return;
  }

  // Round-2: IGNITE was previously parsed but never handled — the
  // compiler emits LAMP:NODE:<id>:IGNITE as the first lamp cue of a
  // show and the C3 node silently dropped it. Ignite is the carbide
  // flame (same as the local test flame), mirroring the S3 lamp node.
  if (cmd == SHOWDUINO_LAMP_CMD_IGNITE) {
    parsed.cmd = SHOWDUINO_LAMP_CMD_FX;
    parsed.fx = SHOWDUINO_LAMP_FX_CARBIDE_FLAME;
    parsed.speed = 0;
    parsed.intensity = 255;
    startFx(parsed, sequence, fromShow);
    return;
  }

  if (cmd == SHOWDUINO_LAMP_CMD_SOLID || cmd == SHOWDUINO_LAMP_CMD_FX) {
    startFx(parsed, sequence, fromShow);
  }
}

void lampProtocolLocalTest() {
  if (lampNodeState() == SHOWDUINO_LAMP_ST_EMERGENCY) {
    Serial.println("[LAMP] Local test blocked — emergency");
    return;
  }
  if (lampNodeStateShowControlled()) {
    Serial.println("[LAMP] Local test blocked — P4 show control");
    return;
  }
  if (lampEngineActive()) {
    Serial.println("[LAMP] Local test: stop");
    lampProtocolApply("LAMP:OFF", 0, false);
    return;
  }
  Serial.println("[LAMP] Local test: CARBIDE_FLAME");
  lampProtocolApply("LAMP:TEST", 0, false);
}

void lampProtocolLocalStop() {
  if (lampNodeState() == SHOWDUINO_LAMP_ST_EMERGENCY) return;
  lampProtocolApply("LAMP:OFF", 0, false);
}

void lampProtocolAnnounce() {
  char line[96];
  formatAnnounce(line, sizeof(line));
  lampEspNowSend(line, 0);
}

void lampProtocolService() {
  if (lampNodeStateShowControlled() &&
      !lampNodeStateAuthorityFresh(SHOWDUINO_LAMP_COMMS_TIMEOUT_MS) &&
      lampNodeState() != SHOWDUINO_LAMP_ST_EMERGENCY) {
    Serial.println("[LAMP] Comms timeout — safe idle");
    lampNodeStateSetShowControlled(false);
    goIdle();
    char line[64];
    snprintf(line, sizeof(line), "LAMP:FAILED:%lu:%s",
             (unsigned long)sActiveSeq,
             showduino_lamp_fail_name(SHOWDUINO_LAMP_FAIL_COMMS_TIMEOUT));
    report(line, sActiveSeq);
  }

  if (lampNodeState() != SHOWDUINO_LAMP_ST_EMERGENCY &&
      lampNodeState() != SHOWDUINO_LAMP_ST_FAULT &&
      lampNodeState() != SHOWDUINO_LAMP_ST_SHOW_CONTROLLED &&
      lampNodeState() != SHOWDUINO_LAMP_ST_STANDALONE) {
    const ShowduinoLampNodeState want =
        lampEspNowHaveComms() ? SHOWDUINO_LAMP_ST_STANDALONE
                              : SHOWDUINO_LAMP_ST_SEARCHING;
    if (lampNodeState() != want) lampNodeStateSet(want);
  }

  if ((millis() - sLastAnnounce) >= SHOWDUINO_LAMP_ANNOUNCE_MS) {
    sLastAnnounce = millis();
    lampProtocolAnnounce();
  }
}
