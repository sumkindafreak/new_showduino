#include "PixelProtocol.h"
#include "../../../protocol/showduino_reconcile_frames.h"
#include "PixelEngine.h"
#include "PixelNodeState.h"
#include "PixelIdentity.h"
#include "PixelWeb.h"
#include "EspNowPixelTransport.h"
#include "../BoardConfig.h"
#include "../../../protocol/showduino_pixel_node.h"
#include "../../../protocol/showduino_cue_dedup.h"
#include "../../../protocol/showduino_show_clock.h"
#include "../../../protocol/showduino_log.h"
#include "../../../protocol/showduino_node_packet.h"

static uint32_t sLastAnnounce = 0;
static uint32_t sActiveSeq = 0;
static uint32_t sApDueMs = 0;
// AUD-M08 (Round 3): last routed seq processed from the P4 (any show
// command). Reported as LASTSEQ in the reconcile snapshot so the P4
// can tell which of its cues the node actually saw before the outage.
static uint32_t sLastRoutedSeq = 0;
// Round-2 retry deduplication + show clock (pause/resume). The dedup
// table is per node: a retried theatrical cue re-sends its ACCEPTED
// without executing again, so a lost ACK can never restart a segment
// or resurrect a stopped one.
static ShowduinoCueDedup::CueDedup sDedup;
static ShowduinoShowClock::ShowClock sShowClock;

static void requestSoftAp() {
  if (!sApDueMs) sApDueMs = millis() + 400UL;
}

static bool isRoutine(const char *line) {
  if (!line) return true;
  if (!strncmp(line, "ANNOUNCE:", 9)) return true;
  if (!strncmp(line, "STATUS:", 7)) return true;
  if (!strncmp(line, "RECONCILE:SNAPSHOT:", 19)) return true;
  if (!strncmp(line, "PIXEL:OWNED:", 12)) return true;
  if (!strncmp(line, "PIXEL:CAPS:", 11)) return true;
  return false;
}

static void report(const char *line, uint32_t seq) {
  if (!line || !line[0]) return;
  if (isRoutine(line)) {
    SD_LOGT("PIXEL", "%s", line);
  } else if (strstr(line, "EMERGENCY") || strstr(line, "FAILED") || strstr(line, "FAULT")) {
    SD_LOGW("PIXEL", "%s", line);
  } else {
    SD_LOGI("PIXEL", "%s", line);
  }
  pixelNodeStateSetLastResult(line);
  pixelEspNowSend(line, seq);
}

void pixelProtocolFormatStatus(char *out, size_t n) {
  // AUD-M33: the keepalive STATUS carries the persistent global
  // brightness (B<brightness>) so the P4 — and Studio, via /api/system
  // — can show it. Appended after the fault field so older P4 parsers
  // that stop at five tokens keep working. The direct PIXEL:STATUS
  // reply already carried BRIGHTNESS= (ShowduinoPixelEngine.cpp).
  snprintf(out, n, "STATUS:%s:P%u:I%u:S%u:%s:B%u",
           pixelNodeStateName(),
           (unsigned)pixelEngineConfiguredCount(),
           pixelEngineReady() ? 1U : 0U,
           (unsigned)pixelEngineActiveSegments(),
           pixelNodeStateFault(),
           (unsigned)pixelEngineGlobalBrightness());
}

static void formatAnnounce(char *out, size_t n) {
  char mac[24];
  pixelEspNowMacString(mac, sizeof(mac));
  showduino_pixel_format_announce(out, n, mac, SHOWDUINO_PIXEL_NODE_FW,
                                  pixelNodeStateName(), pixelIdentityId(),
                                  pixelIdentityName(),
                                  pixelEngineConfiguredCount(),
                                  pixelEngineReady() ? 1 : 0,
                                  pixelEngineActiveSegments());
}

static void failSafeBlackout(const char *why) {
  Serial.printf("[PIXEL] Fail-safe blackout — %s\n", why ? why : "authority lost");
  pixelEngineBlackout();
}

static void onOwnerEdges() {
  if (pixelOwnerEnteredShow()) {
    SD_LOGI("PIXEL", "NODE GRANTED");
    failSafeBlackout("P4 GRANT — local/web tests cleared");
    requestSoftAp();
  }
  if (pixelOwnerLostAuthority()) {
    SD_LOGW("PIXEL", "COMMS LOST");
    failSafeBlackout("P4 authority lost — SHOWDUINO_FAILSAFE_PIXEL_BLACKOUT");
    requestSoftAp();
  } else if (pixelOwnerEnteredStandalone()) {
    SD_LOGI("PIXEL", "Control -> STANDALONE");
    requestSoftAp();
  }
}

void pixelProtocolBegin() {
  sLastAnnounce = 0;
  sActiveSeq = 0;
  requestSoftAp();
}

void pixelProtocolAnnounce() {
  char line[SHOWDUINO_NODE_COMMAND_MAX];
  formatAnnounce(line, sizeof(line));
  pixelEspNowSend(line, 0);
}

void pixelProtocolApply(const char *command, uint32_t sequence, ShowduinoCmdOrigin origin) {
  if (!command || !command[0]) return;
  pixelNodeStateSetLastCommand(command);
  if (origin == SHOWDUINO_CMD_ORIGIN_SHOW) pixelNodeStateNoteComms();
  // AUD-M08 (Round 3): remember the last routed seq from the P4 for
  // the reconcile snapshot (LASTSEQ).
  if (origin == SHOWDUINO_CMD_ORIGIN_SHOW && sequence && strcmp(command, "PIXEL:RECONCILE")) sLastRoutedSeq = sequence;

  char id[SHOWDUINO_PIXEL_ID_MAX + 1] = "";
  char inner[SHOWDUINO_NODE_COMMAND_MAX];
  const char *work = command;
  if (!strncmp(command, "PIXEL:NODE:", 11)) {
    if (!showduino_pixel_inner_command(command, id, sizeof(id), inner, sizeof(inner))) {
      char line[64];
      snprintf(line, sizeof(line), "PIXEL:FAILED:%lu:BAD_ID", (unsigned long)sequence);
      report(line, sequence);
      return;
    }
    if (id[0] && !showduino_pixel_id_equal(id, pixelIdentityId())) {
      return;
    }
    work = inner;
  }

  const ShowduinoPixelCmd cmd = showduino_pixel_classify_command(work);
  const bool initialised = pixelEngineReady();
  ShowduinoPixelNodeState st = pixelNodeStateDisplay();
  if (pixelEngineEmergency()) st = SHOWDUINO_PIXEL_ST_EMERGENCY;

  // Round-2 pause/resume: show-clock commands arrive as
  // PIXEL:SHOW:CLOCK|PAUSE|RESUME:<showMs> (P4 broadcast, one ROUTE
  // per node). They run before the ownership gate: a pause must work
  // even when the node has not seen a fresh grant, and a resume must
  // never be gated behind ownership. Emergency refuses them (a pause
  // must never mask an ESTOP); a pause interrupted by ESTOP stays
  // refused after the clear until a fresh show (SHOW:CLOCK:0).
  if (!strncmp(work, "PIXEL:SHOW:", 11)) {
    const char *bare = work + 6;  // "SHOW:PAUSE:<showMs>"
    uint32_t showMs = 0;
    const bool emergency = pixelEngineEmergency();
    if (ShowduinoShowClock::ShowClock::parseShowTime(bare, "SHOW:PAUSE:", &showMs)) {
      char line[64];
      // A repeated PAUSE (lost ACK, P4 retry) re-asserts the freeze
      // instead of failing: both the clock and the engine are already
      // paused, so report PAUSED again.
      if (sShowClock.paused && pixelEngineShowPaused()) {
        sShowClock.pause(showMs, millis(), emergency);
        snprintf(line, sizeof(line), "PIXEL:SHOW:PAUSED:%lu", (unsigned long)showMs);
      } else if (sShowClock.pause(showMs, millis(), emergency) &&
                 pixelEngineOnShowPaused(millis())) {
        snprintf(line, sizeof(line), "PIXEL:SHOW:PAUSED:%lu", (unsigned long)showMs);
      } else {
        // Either half refused: roll the clock back out of pause so the
        // two cannot disagree about whether the show is frozen.
        if (sShowClock.paused) sShowClock.resume(showMs, millis(), emergency);
        snprintf(line, sizeof(line), "PIXEL:SHOW:PAUSE:REJECTED:EMERGENCY");
      }
      report(line, sequence);
      return;
    }
    if (ShowduinoShowClock::ShowClock::parseShowTime(bare, "SHOW:RESUME:", &showMs)) {
      char line[64];
      if (sShowClock.estopWhilePaused) {
        snprintf(line, sizeof(line),
                 "PIXEL:SHOW:RESUME:REJECTED:ESTOP_INTERRUPTED_PAUSE");
        report(line, sequence);
        return;
      }
      if (sShowClock.resume(showMs, millis(), emergency) &&
          pixelEngineOnShowResumed(millis())) {
        snprintf(line, sizeof(line), "PIXEL:SHOW:RESUMED:%lu", (unsigned long)showMs);
      } else if (!sShowClock.paused && !emergency) {
        // Not paused (e.g. a repeated RESUME after a lost ACK): the
        // clock already re-based, so this is a harmless no-op.
        snprintf(line, sizeof(line), "PIXEL:SHOW:RESUMED:%lu", (unsigned long)showMs);
      } else {
        snprintf(line, sizeof(line), "PIXEL:SHOW:RESUME:REJECTED:EMERGENCY");
      }
      report(line, sequence);
      return;
    }
    if (ShowduinoShowClock::ShowClock::parseShowTime(bare, "SHOW:CLOCK:", &showMs)) {
      // Periodic sync: silent on success (every 5 s), loud on refusal.
      if (!sShowClock.apply(bare, millis(), emergency)) {
        report("PIXEL:SHOW:CLOCK:REJECTED:EMERGENCY", sequence);
      }
      return;
    }
    report("PIXEL:FAILED:0:BAD_COMMAND", sequence);
    return;
  }

  // AUD-M08 (Round 3): reconcile snapshot query. Read-only: answered
  // even while the emergency is latched and before the ownership gate
  // — a node that just rebooted may not have its grant yet.
  if (!strcmp(work, "PIXEL:RECONCILE")) {
    if (!(origin == SHOWDUINO_CMD_ORIGIN_SHOW) || !sequence) return;
    char line[ShowduinoReconcileFrames::kMaxSnapshot + 1];
    const int formattedLength = snprintf(line, sizeof(line),
             "RECONCILE:SNAPSHOT:PIXEL:ID=%s:LASTSEQ=%lu:SHOWMS=%lu:EM=%u:CLOCK=1:"
             "SEGMENTS=%u:BRIGHTNESS=%u",
             pixelIdentityId(), (unsigned long)sLastRoutedSeq,
             (unsigned long)sShowClock.now(millis()),
             pixelEngineEmergency() ? 1u : 0u,
             (unsigned)pixelEngineActiveSegments(),
             (unsigned)pixelEngineGlobalBrightness());
    const bool sent = ShowduinoReconcileFrames::sendSnapshot(
        line, formattedLength, sizeof(line), sequence, pixelEspNowSend);
    if (!sent) Serial.println("[PIXEL] Reconcile snapshot refused or incomplete");
    return;
  }

  if (origin == SHOWDUINO_CMD_ORIGIN_SHOW &&
      (cmd == SHOWDUINO_PIXEL_CMD_OWN_GRANT || cmd == SHOWDUINO_PIXEL_CMD_STATUS ||
       showduino_pixel_cmd_theatrical(cmd))) {
    pixelOwnerApplyEvent(cmd == SHOWDUINO_PIXEL_CMD_OWN_GRANT
                             ? SHOWDUINO_OWNER_EV_GRANT
                             : SHOWDUINO_OWNER_EV_KEEP);
  }

  const ShowduinoPixelFail gate =
      showduino_pixel_can_accept_ex(st, cmd, origin, initialised ? 1 : 0);
  if (gate != SHOWDUINO_PIXEL_FAIL_NONE) {
    char line[64];
    snprintf(line, sizeof(line), "PIXEL:FAILED:%lu:%s",
             (unsigned long)sequence, showduino_pixel_fail_name(gate));
    report(line, sequence);
    return;
  }

  if (cmd == SHOWDUINO_PIXEL_CMD_OWN_GRANT) {
    onOwnerEdges();
    char line[48];
    snprintf(line, sizeof(line), "PIXEL:OWNED:%lu", (unsigned long)sequence);
    report(line, sequence);
    return;
  }

  if (cmd == SHOWDUINO_PIXEL_CMD_EMERGENCY_STOP) {
    pixelOwnerApplyEvent(SHOWDUINO_OWNER_EV_EMERGENCY_STOP);
    pixelEngineOnEmergency(true);
    sShowClock.onEmergency(millis());
    pixelNodeStateSet(SHOWDUINO_PIXEL_ST_EMERGENCY);
    SD_LOGI("PIXEL", "EMERGENCY ACTIVE");
    char line[48];
    snprintf(line, sizeof(line), "PIXEL:EMERGENCY:%lu", (unsigned long)sequence);
    report(line, sequence);
    return;
  }

  if (cmd == SHOWDUINO_PIXEL_CMD_EMERGENCY_CLEAR) {
    pixelOwnerApplyEvent(SHOWDUINO_OWNER_EV_EMERGENCY_CLEAR);
    onOwnerEdges();
    pixelEngineOnEmergency(false);
    // The clock latch is NOT cleared here on purpose: if ESTOP fired
    // while paused, RESUME stays refused until a fresh show.
    sShowClock.onEmergencyCleared();
    pixelEngineBlackout();
    SD_LOGI("PIXEL", "EMERGENCY CLEARED");
    if (pixelNodeState() != SHOWDUINO_PIXEL_ST_FAULT) {
      pixelNodeStateSet(SHOWDUINO_PIXEL_ST_SEARCHING);
    }
    char line[48];
    snprintf(line, sizeof(line), "PIXEL:IDLE:%lu", (unsigned long)sequence);
    report(line, sequence);
    return;
  }

  if (cmd == SHOWDUINO_PIXEL_CMD_ID) {
    const char *v = strstr(work, "ID:");
    if (!v || !pixelIdentitySetId(v + 3)) {
      report("PIXEL:ERROR:ID", sequence);
      return;
    }
    SD_LOGI("PIXEL", "NODE ID -> %s", pixelIdentityId());
    char line[48];
    snprintf(line, sizeof(line), "PIXEL:ID:OK:%s", pixelIdentityId());
    report(line, sequence);
    return;
  }

  if (cmd == SHOWDUINO_PIXEL_CMD_NAME) {
    const char *v = strstr(work, "NAME:");
    if (!v || !pixelIdentitySetName(v + 5)) {
      report("PIXEL:ERROR:NAME", sequence);
      return;
    }
    SD_LOGI("PIXEL", "NAME -> %s", pixelIdentityName());
    char line[64];
    snprintf(line, sizeof(line), "PIXEL:NAME:OK:%s", pixelIdentityName());
    report(line, sequence);
    return;
  }

  if (cmd == SHOWDUINO_PIXEL_CMD_STATUS) {
    char line[96];
    pixelProtocolFormatStatus(line, sizeof(line));
    report(line, sequence);
    char caps[96];
    snprintf(caps, sizeof(caps), "PIXEL:CAPS:%s", SHOWDUINO_PIXEL_CAPS);
    report(caps, sequence);
    return;
  }

  if (cmd == SHOWDUINO_PIXEL_CMD_LOCATE) {
    SD_LOGI("PIXEL", "LOCATE");
  }
  if (cmd == SHOWDUINO_PIXEL_CMD_COUNT) {
    SD_LOGI("PIXEL", "PIXEL COUNT SAVED");
  }
  if (cmd == SHOWDUINO_PIXEL_CMD_INIT) {
    SD_LOGI("PIXEL", "PIXEL LINE INITIALISED");
  }
  if (cmd == SHOWDUINO_PIXEL_CMD_SEGMENT) {
    SD_LOGI("PIXEL", "SEGMENT COMMAND");
  }

  // Round-2 retry deduplication: a theatrical cue from a show with a
  // non-zero seq that this node has already executed is a lost-ACK
  // retry. Re-send PIXEL:ACCEPTED:<seq> without executing again, so a
  // retried START cannot resurrect a segment whose STOP already fired
  // and a retried STOP cannot cut a newer cue. A stale seq (same seq,
  // different command, or older than the window) is never executed.
  if (origin == SHOWDUINO_CMD_ORIGIN_SHOW && sequence &&
      showduino_pixel_cmd_theatrical(cmd)) {
    const ShowduinoCueDedup::DedupResult seen =
        sDedup.shouldExecute(sequence, work);
    if (seen == ShowduinoCueDedup::DedupResult::Duplicate) {
      char accepted[48];
      snprintf(accepted, sizeof(accepted), "PIXEL:ACCEPTED:%lu",
               (unsigned long)sequence);
      report(accepted, sequence);
      sActiveSeq = sequence;
      return;
    }
    if (seen == ShowduinoCueDedup::DedupResult::Stale) {
      char line[64];
      snprintf(line, sizeof(line), "PIXEL:FAILED:%lu:STALE", (unsigned long)sequence);
      report(line, sequence);
      return;
    }
  }

  char reply[SHOWDUINO_NODE_COMMAND_MAX];
  if (pixelEngineHandleCommand(work, reply, sizeof(reply))) {
    if (reply[0]) report(reply, sequence);
    // AUD-C01(b): per-cue delivery receipt. A theatrical command applied
    // from a show reports PIXEL:ACCEPTED:<seq> so the P4 can tell a
    // delivered cue from a lost one. Only show-origin commands get one:
    // local/web commands carry seq 0 and have no P4 receipt waiting.
    // ERROR/REJECTED replies are not ACCEPTED - the P4 already treats
    // PIXEL:FAILED as a delivery failure.
    if (reply[0] && origin == SHOWDUINO_CMD_ORIGIN_SHOW && sequence &&
        showduino_pixel_cmd_theatrical(cmd) &&
        strncmp(reply, "PIXEL:ERROR:", 12) != 0 &&
        strncmp(reply, "PIXEL:REJECTED:", 15) != 0) {
      char accepted[48];
      snprintf(accepted, sizeof(accepted), "PIXEL:ACCEPTED:%lu", (unsigned long)sequence);
      report(accepted, sequence);
    }
    sActiveSeq = sequence;
    return;
  }

  char line[64];
  snprintf(line, sizeof(line), "PIXEL:FAILED:%lu:BAD_COMMAND", (unsigned long)sequence);
  report(line, sequence);
}

void pixelProtocolLocalTest() {
  if (pixelEngineEmergency()) {
    Serial.println("[PIXEL] Local test blocked — emergency");
    return;
  }
  if (pixelNodeStateShowControlled()) {
    Serial.println("[PIXEL] Local test blocked — P4 show control");
    return;
  }
  if (!pixelEngineReady()) {
    Serial.println("[PIXEL] Local test blocked — NOT INITIALISED");
    return;
  }
  if (pixelEngineLocateActive()) {
    pixelProtocolApply("PIXEL:BLACKOUT", 0, SHOWDUINO_CMD_ORIGIN_LOCAL);
    return;
  }
  pixelProtocolApply("PIXEL:TEST", 0, SHOWDUINO_CMD_ORIGIN_LOCAL);
}

void pixelProtocolService() {
  pixelOwnerTick();
  onOwnerEdges();
  pixelEspNowService();

  if (sApDueMs && (int32_t)(millis() - sApDueMs) >= 0) {
    sApDueMs = 0;
    pixelWebEnsure();
  }
  pixelWebService();

  const uint32_t announceMs =
      (pixelOwnerMode() == SHOWDUINO_OWNER_SHOW_CONTROLLED)
          ? SHOWDUINO_PIXEL_ANNOUNCE_MS
          : SHOWDUINO_PIXEL_ANNOUNCE_SEARCH_MS;
  if ((millis() - sLastAnnounce) >= announceMs) {
    sLastAnnounce = millis();
    pixelProtocolAnnounce();
  }
  (void)sActiveSeq;
}
