#include "MosfetProtocol.h"
#include "../../../protocol/showduino_reconcile_frames.h"
#include "MosfetIdentity.h"
#include "MosfetNodeState.h"
#include "MosfetOutputEngine.h"
#include "MosfetIdentifierPixels.h"
#include "EspNowMosfetTransport.h"
#include "../BoardConfig.h"
#include "../../../protocol/showduino_mosfet_node.h"
#include "../../../protocol/showduino_cue_dedup.h"
#include "../../../protocol/showduino_show_clock.h"
#include <Arduino.h>

static uint32_t sAnnounceMs = 0;
static uint32_t sLocalTestUntil = 0;
// AUD-M08 (Round 3): last routed seq processed from the P4 (any show
// command). Reported as LASTSEQ in the reconcile snapshot so the P4
// can tell which of its cues the node actually saw before the outage.
static uint32_t sLastRoutedSeq = 0;
// Round-2 retry deduplication + show clock (pause/resume). A retried
// OUT command re-sends its STATUS without executing again — a
// duplicated PULSE must not restart the pulse, and a duplicated FADE
// must not restart the fade. EMERGENCY_STOP/CLEAR are never deduped:
// the P4 resends them on every reconciliation tick by design.
static ShowduinoCueDedup::CueDedup sDedup;
static ShowduinoShowClock::ShowClock sShowClock;

extern bool mosfetEspNowSend(const char *command, uint32_t sequence);

void mosfetProtocolBegin() {
  sAnnounceMs = 0;
  sLocalTestUntil = 0;
}

void mosfetProtocolAnnounce() {
  char mac[24];
  mosfetEspNowMacString(mac, sizeof(mac));
  char line[160];
  showduino_mosfet_format_announce(
      line, sizeof(line), mac, SHOWDUINO_MOSFET_NODE_FW,
      showduino_mosfet_state_name(mosfetNodeStateGet()),
      mosfetIdentityId(), mosfetIdentityName());
  mosfetEspNowSend(line, 0);
  Serial.printf("[MOSFET] %s\n", line);
}

void mosfetProtocolLoop() {
  const uint32_t now = millis();
  if (sLocalTestUntil && (int32_t)(now - sLocalTestUntil) >= 0) {
    mosfetOutputEngineAllOff("LOCAL_TEST_END");
    sLocalTestUntil = 0;
  }
  if (!sAnnounceMs || (now - sAnnounceMs) > 5000UL) {
    sAnnounceMs = now;
    mosfetProtocolAnnounce();
  }
}

void mosfetProtocolLocalTest() {
  MosfetOutputStateLock lock;
  if (!lock) return;
  if (mosfetNodeStateOwned() || mosfetNodeStateEmergency()) return;
  mosfetOutputEnginePulse(1, 100, SHOWDUINO_MOSFET_LOCAL_TEST_MS);
  sLocalTestUntil = millis() + SHOWDUINO_MOSFET_LOCAL_TEST_MS;
}

static void replyStatus(uint32_t sequence) {
  uint8_t lv[4];
  mosfetOutputEngineLevels(lv);
  char line[120];
  showduino_mosfet_format_status(line, sizeof(line), mosfetIdentityId(),
                                 mosfetNodeStateOwned() ? 1 : 0,
                                 mosfetNodeStateEmergency() ? 1 : 0, lv);
  mosfetEspNowSend(line, sequence);
  Serial.printf("[MOSFET] %s\n", line);
}

bool mosfetProtocolApply(const char *command, uint32_t sequence, ShowduinoCmdOrigin origin) {
  if (!command || !command[0]) return false;
  // Keep the policy check and the operation atomic with an incoming Emergency.
  MosfetOutputStateLock lock;
  if (!lock) return false;
  // AUD-M08 (Round 3): remember the last routed seq from the P4 for
  // the reconcile snapshot (LASTSEQ).
  if (origin == SHOWDUINO_CMD_ORIGIN_SHOW && sequence && strcmp(command, "MOSFET:RECONCILE")) sLastRoutedSeq = sequence;
  // Round-2 pause/resume: show-clock commands arrive as
  // MOSFET:SHOW:CLOCK|PAUSE|RESUME:<showMs> (P4 broadcast, one ROUTE
  // per node). They run before the ownership gate: a pause must freeze
  // cancel physical effects even without a fresh grant. Emergency refuses them,
  // and a pause interrupted by ESTOP stays refused after the clear
  // until a fresh show (SHOW:CLOCK:0).
  if (!strncmp(command, "MOSFET:SHOW:", sizeof("MOSFET:SHOW:") - 1)) {
    if (origin != SHOWDUINO_CMD_ORIGIN_SHOW) {
      mosfetEspNowSend("MOSFET:SHOW:REJECTED:ORIGIN", sequence);
      return false;
    }
    const char *bare = command + 7;  // "SHOW:PAUSE:<showMs>"
    const bool emergency = mosfetNodeStateEmergency();
    uint32_t showMs = 0;
    if (ShowduinoShowClock::ShowClock::parseShowTime(bare, "SHOW:PAUSE:", &showMs)) {
      char line[64];
      if (sShowClock.paused && mosfetOutputEngineShowPaused()) {
        sShowClock.pause(showMs, millis(), emergency);
        snprintf(line, sizeof(line), "MOSFET:SHOW:PAUSED:%lu", (unsigned long)showMs);
      } else if (sShowClock.pause(showMs, millis(), emergency)) {
        mosfetOutputEnginePauseForShow(millis());
        snprintf(line, sizeof(line), "MOSFET:SHOW:PAUSED:%lu", (unsigned long)showMs);
      } else {
        snprintf(line, sizeof(line), "MOSFET:SHOW:PAUSE:REJECTED:EMERGENCY");
      }
      mosfetEspNowSend(line, sequence);
      return true;
    }
    if (ShowduinoShowClock::ShowClock::parseShowTime(bare, "SHOW:RESUME:", &showMs)) {
      char line[64];
      if (sShowClock.estopWhilePaused) {
        snprintf(line, sizeof(line),
                 "MOSFET:SHOW:RESUME:REJECTED:ESTOP_INTERRUPTED_PAUSE");
      } else if (sShowClock.resume(showMs, millis(), emergency)) {
        mosfetOutputEngineResumeForShow(millis());
        snprintf(line, sizeof(line), "MOSFET:SHOW:RESUMED:%lu", (unsigned long)showMs);
      } else {
        snprintf(line, sizeof(line), "MOSFET:SHOW:RESUME:REJECTED:EMERGENCY");
      }
      mosfetEspNowSend(line, sequence);
      return true;
    }
    if (ShowduinoShowClock::ShowClock::parseShowTime(bare, "SHOW:CLOCK:", &showMs)) {
      if (!sShowClock.apply(bare, millis(), emergency)) {
        mosfetEspNowSend("MOSFET:SHOW:CLOCK:REJECTED:EMERGENCY", sequence);
      } else if (showMs == 0) {
        // Fresh show clears the pause gate, not previous output levels.
        mosfetOutputEngineResumeForShow(millis());
      }
      return true;
    }
    mosfetEspNowSend("MOSFET:REJECTED:BAD_COMMAND", sequence);
    return false;
  }
  // AUD-M08 (Round 3): reconcile snapshot query. Read-only: answered
  // even while the emergency is latched and before the ownership gate.
  // Corrective OUT commands sent in reply are still refused by this
  // node's own emergency gate (showduino_mosfet_can_accept) — the
  // P4-side refusal is belt-and-braces.
  if (!strcmp(command, "MOSFET:RECONCILE")) {
    if (!(origin == SHOWDUINO_CMD_ORIGIN_SHOW) || !sequence) return false;
    uint8_t lv[4];
    mosfetOutputEngineLevels(lv);
    char line[ShowduinoReconcileFrames::kMaxSnapshot + 1];
    const int formattedLength = snprintf(line, sizeof(line),
             "RECONCILE:SNAPSHOT:MOSFET:ID=%s:LASTSEQ=%lu:SHOWMS=%lu:EM=%u:CLOCK=1:"
             "O=%u,%u,%u,%u",
             mosfetIdentityId(), (unsigned long)sLastRoutedSeq,
             (unsigned long)sShowClock.now(millis()),
             mosfetNodeStateEmergency() ? 1u : 0u,
             (unsigned)lv[0], (unsigned)lv[1], (unsigned)lv[2], (unsigned)lv[3]);
    const bool sent = ShowduinoReconcileFrames::sendSnapshot(
        line, formattedLength, sizeof(line), sequence, mosfetEspNowSend);
    if (!sent) Serial.println("[MOSFET] Reconcile snapshot refused or incomplete");
    return sent;
  }
  ShowduinoMosfetCmd cls = showduino_mosfet_classify_command(command);
  ShowduinoMosfetFail gate = showduino_mosfet_can_accept(mosfetNodeStateGet(), cls, origin);
  if (gate != SHOWDUINO_MOSFET_FAIL_NONE) {
    char rej[96];
    snprintf(rej, sizeof(rej), "MOSFET:REJECTED:%s", showduino_mosfet_fail_name(gate));
    mosfetEspNowSend(rej, sequence);
    Serial.printf("[MOSFET] %s cmd=%s\n", rej, command);
    return false;
  }

  if (cls == SHOWDUINO_MOSFET_CMD_OWN_GRANT) {
    mosfetNodeStateOnGrant(millis());
    replyStatus(sequence);
    return true;
  }
  if (cls == SHOWDUINO_MOSFET_CMD_EMERGENCY_STOP) {
    mosfetNodeStateOnEmergencyStop();
    sShowClock.onEmergency(millis());
    replyStatus(sequence);
    return true;
  }
  if (cls == SHOWDUINO_MOSFET_CMD_EMERGENCY_CLEAR) {
    mosfetNodeStateOnEmergencyClear();
    // The clock latch is NOT cleared here on purpose: if ESTOP fired
    // while paused, RESUME stays refused until a fresh show.
    sShowClock.onEmergencyCleared();
    replyStatus(sequence);
    return true;
  }
  if (cls == SHOWDUINO_MOSFET_CMD_STATUS) {
    replyStatus(sequence);
    return true;
  }
  if (cls == SHOWDUINO_MOSFET_CMD_CAPS) {
    char caps[96];
    snprintf(caps, sizeof(caps), "MOSFET:CAPS:%s", SHOWDUINO_MOSFET_CAPS);
    mosfetEspNowSend(caps, sequence);
    return true;
  }
  if (cls == SHOWDUINO_MOSFET_CMD_ALL_OFF) {
    mosfetOutputEngineAllOff("CMD");
    replyStatus(sequence);
    return true;
  }
  if (cls == SHOWDUINO_MOSFET_CMD_TEST) {
    mosfetProtocolLocalTest();
    replyStatus(sequence);
    return true;
  }
  if (cls == SHOWDUINO_MOSFET_CMD_IDENTIFY) {
    mosfetIdentifierPixelsIdentify();
    replyStatus(sequence);
    return true;
  }

  ShowduinoMosfetOutCmd parsed = {};
  if (!showduino_mosfet_parse_out_command(command, &parsed)) {
    mosfetEspNowSend("MOSFET:REJECTED:BAD_COMMAND", sequence);
    return false;
  }
  // Round-2 retry deduplication: a show-origin OUT command with a
  // non-zero seq that this node already executed is a lost-ACK retry.
  // Re-send STATUS without executing again — a duplicated PULSE must
  // not restart the pulse and a duplicated FADE must not restart the
  // fade. A stale seq (same seq, different command, or older than the
  // window) is never executed. ID/NAME/OUT_NAME are not deduped: they
  // are commissioning commands, not show cues.
  if (origin == SHOWDUINO_CMD_ORIGIN_SHOW && sequence &&
      (parsed.cmd == SHOWDUINO_MOSFET_CMD_OUT_OFF ||
       parsed.cmd == SHOWDUINO_MOSFET_CMD_OUT_ON ||
       parsed.cmd == SHOWDUINO_MOSFET_CMD_OUT_LEVEL ||
       parsed.cmd == SHOWDUINO_MOSFET_CMD_OUT_PULSE ||
       parsed.cmd == SHOWDUINO_MOSFET_CMD_OUT_FADE)) {
    const ShowduinoCueDedup::DedupResult seen =
        sDedup.shouldExecute(sequence, command);
    if (seen == ShowduinoCueDedup::DedupResult::Duplicate) {
      replyStatus(sequence);
      return true;
    }
    if (seen == ShowduinoCueDedup::DedupResult::Stale) {
      mosfetEspNowSend("MOSFET:REJECTED:STALE", sequence);
      return false;
    }
  }
  if (parsed.cmd == SHOWDUINO_MOSFET_CMD_ID) {
    const char *cmd = showduino_mosfet_strip_node_prefix(command, nullptr, 0);
    if (cmd && strncmp(cmd, "MOSFET:", 7) == 0) cmd += 7;
    if (cmd && strncmp(cmd, "ID:", 3) == 0) mosfetIdentitySetId(cmd + 3);
    replyStatus(sequence);
    return true;
  }
  if (parsed.cmd == SHOWDUINO_MOSFET_CMD_NAME) {
    const char *cmd = showduino_mosfet_strip_node_prefix(command, nullptr, 0);
    if (cmd && strncmp(cmd, "MOSFET:", 7) == 0) cmd += 7;
    if (cmd && strncmp(cmd, "NAME:", 5) == 0) mosfetIdentitySetName(cmd + 5);
    replyStatus(sequence);
    return true;
  }
  if (parsed.cmd == SHOWDUINO_MOSFET_CMD_OUT_NAME) {
    mosfetIdentitySetOutName(parsed.channel, parsed.name);
    replyStatus(sequence);
    return true;
  }
  if (parsed.cmd == SHOWDUINO_MOSFET_CMD_OUT_OFF) {
    mosfetOutputEngineOff(parsed.channel);
  } else if (parsed.cmd == SHOWDUINO_MOSFET_CMD_OUT_ON) {
    mosfetOutputEngineOn(parsed.channel);
  } else if (parsed.cmd == SHOWDUINO_MOSFET_CMD_OUT_LEVEL) {
    mosfetOutputEngineSetLevel(parsed.channel, parsed.level);
  } else if (parsed.cmd == SHOWDUINO_MOSFET_CMD_OUT_PULSE) {
    mosfetOutputEnginePulse(parsed.channel, parsed.level, parsed.durationMs);
  } else if (parsed.cmd == SHOWDUINO_MOSFET_CMD_OUT_FADE) {
    mosfetOutputEngineFade(parsed.channel, parsed.level, parsed.durationMs);
  }
  replyStatus(sequence);
  return true;
}
