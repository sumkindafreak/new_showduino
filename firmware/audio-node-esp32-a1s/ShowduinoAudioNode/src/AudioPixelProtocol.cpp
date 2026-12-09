#include "AudioPixelProtocol.h"
#include "AudioPixelEngine.h"
#include "AudioPixelNodeState.h"
#include "AudioPixelIdentity.h"

#include "EspNowNodeTransport.h"
#include "../BoardConfig.h"
#include "../../../protocol/showduino_pixel_node.h"
#include "../../../protocol/showduino_cue_dedup.h"
#include "../../../protocol/showduino_show_clock.h"
#include "../../../protocol/showduino_log.h"
#include "../../../protocol/showduino_node_packet.h"

static uint32_t sLastAnnounce = 0;
static uint32_t sActiveSeq = 0;
static uint32_t sApDueMs = 0;
// Round-2 retry deduplication + show clock. PARTIAL: the clock is
// recorded and the ESTOP-interrupted-pause latch is honoured, but the
// AudioPixelEngine has no pause freeze yet — a PIXEL:SHOW:PAUSE
// records the show time and is acknowledged as RECORDED, never as
// PAUSED, so no sender can mistake it for a frozen frame. Freezing
// the audio-node pixel engine is a follow-up (see
// docs/pause-resume-protocol.md).
static ShowduinoCueDedup::CueDedup sDedup;
static ShowduinoShowClock::ShowClock sShowClock;

static void requestSoftAp() {
  if (!sApDueMs) sApDueMs = millis() + 400UL;
}

static bool isRoutine(const char *line) {
  if (!line) return true;
  if (!strncmp(line, "ANNOUNCE:", 9)) return true;
  if (!strncmp(line, "STATUS:", 7)) return true;
  if (!strncmp(line, "PIXEL:OWNED:", 12)) return true;
  if (!strncmp(line, "PIXEL:CAPS:", 11)) return true;
  if (!strncmp(line, "PIXEL:STATUS:", sizeof("PIXEL:STATUS:") - 1)) return true;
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
  audioPixelNodeStateSetLastResult(line);
  audioEspNowSend(line, seq);
}

void audioPixelProtocolFormatStatus(char *out, size_t n) {
  snprintf(out, n,
           "PIXEL:STATUS:%s:GPIO=%d:CONFIGURED=%u:COUNT=%u:MAX=%u:BRIGHTNESS=%u:EMERGENCY=%u",
           audioPixelEngineReady() ? "READY" : "UNINIT", audioPixelEnginePin(),
           (unsigned)audioPixelEngineConfiguredCount(), (unsigned)audioPixelEngineCount(),
           (unsigned)audioPixelEngineMax(), (unsigned)audioPixelEngineGlobalBrightness(),
           audioPixelEngineEmergency() ? 1U : 0U);
}

static void formatAnnounce(char *out, size_t n) {
  char mac[24];
  audioEspNowMacString(mac, sizeof(mac));
  showduino_pixel_format_announce(out, n, mac, SHOWDUINO_AUDIO_NODE_FW,
                                  audioPixelNodeStateName(), audioPixelIdentityId(),
                                  audioPixelIdentityName(),
                                  audioPixelEngineConfiguredCount(),
                                  audioPixelEngineReady() ? 1 : 0,
                                  audioPixelEngineActiveSegments());
}

static void failSafeBlackout(const char *why) {
  Serial.printf("[PIXEL] Fail-safe blackout — %s\n", why ? why : "authority lost");
  audioPixelEngineBlackout();
}

static void onOwnerEdges() {
  if (audioPixelOwnerEnteredShow()) {
    SD_LOGI("PIXEL", "NODE GRANTED");
    failSafeBlackout("P4 GRANT — local/web tests cleared");
    requestSoftAp();
  }
  if (audioPixelOwnerLostAuthority()) {
    SD_LOGW("PIXEL", "COMMS LOST");
    failSafeBlackout("P4 authority lost — SHOWDUINO_FAILSAFE_PIXEL_BLACKOUT");
    requestSoftAp();
  } else if (audioPixelOwnerEnteredStandalone()) {
    SD_LOGI("PIXEL", "Control -> STANDALONE");
    requestSoftAp();
  }
}

void audioPixelProtocolBegin() {
  sLastAnnounce = 0;
  sActiveSeq = 0;
  requestSoftAp();
}

void audioPixelProtocolAnnounce() {
  char line[SHOWDUINO_NODE_COMMAND_MAX];
  formatAnnounce(line, sizeof(line));
  audioEspNowSend(line, 0);
}

void audioPixelProtocolApply(const char *command, uint32_t sequence, ShowduinoCmdOrigin origin) {
  if (!command || !command[0]) return;
  audioPixelNodeStateSetLastCommand(command);
  if (origin == SHOWDUINO_CMD_ORIGIN_SHOW) audioPixelNodeStateNoteComms();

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
    if (id[0] && !showduino_pixel_id_equal(id, audioPixelIdentityId())) {
      return;
    }
    work = inner;
  }

  const ShowduinoPixelCmd cmd = showduino_pixel_classify_command(work);
  const bool initialised = audioPixelEngineReady();
  ShowduinoPixelNodeState st = audioPixelNodeStateDisplay();
  if (audioPixelEngineEmergency()) st = SHOWDUINO_PIXEL_ST_EMERGENCY;

  // Round-2: show-clock commands (PIXEL:SHOW:PAUSE/RESUME/CLOCK).
  // Recorded in the show clock before the ownership gate. PAUSE is
  // acknowledged as RECORDED, not PAUSED — this engine has no freeze
  // yet (see the PARTIAL note above). RESUME refused while the
  // ESTOP-interrupted-pause latch is set, same as every other node.
  {
    const char *show = strstr(work, "SHOW:");
    if (show && (show == work || show[-1] == ':')) {
      const bool emergency = audioPixelEngineEmergency();
      uint32_t showMs = 0;
      if (ShowduinoShowClock::ShowClock::parseShowTime(show, "SHOW:PAUSE:", &showMs)) {
        char line[64];
        if (sShowClock.pause(showMs, millis(), emergency)) {
          snprintf(line, sizeof(line), "PIXEL:SHOW:PAUSE:RECORDED:%lu",
                   (unsigned long)showMs);
        } else {
          snprintf(line, sizeof(line), "PIXEL:SHOW:PAUSE:REJECTED:EMERGENCY");
        }
        report(line, sequence);
        return;
      }
      if (ShowduinoShowClock::ShowClock::parseShowTime(show, "SHOW:RESUME:", &showMs)) {
        char line[64];
        if (sShowClock.estopWhilePaused) {
          snprintf(line, sizeof(line),
                   "PIXEL:SHOW:RESUME:REJECTED:ESTOP_INTERRUPTED_PAUSE");
        } else if (sShowClock.resume(showMs, millis(), emergency)) {
          snprintf(line, sizeof(line), "PIXEL:SHOW:RESUMED:%lu", (unsigned long)showMs);
        } else {
          snprintf(line, sizeof(line), "PIXEL:SHOW:RESUME:REJECTED:EMERGENCY");
        }
        report(line, sequence);
        return;
      }
      if (ShowduinoShowClock::ShowClock::parseShowTime(show, "SHOW:CLOCK:", &showMs)) {
        if (!sShowClock.apply(show, millis(), emergency)) {
          report("PIXEL:SHOW:CLOCK:REJECTED:EMERGENCY", sequence);
        }
        return;
      }
      report("PIXEL:FAILED:0:BAD_COMMAND", sequence);
      return;
    }
  }

  if (origin == SHOWDUINO_CMD_ORIGIN_SHOW &&
      (cmd == SHOWDUINO_PIXEL_CMD_OWN_GRANT || cmd == SHOWDUINO_PIXEL_CMD_STATUS ||
       showduino_pixel_cmd_theatrical(cmd))) {
    audioPixelOwnerApplyEvent(cmd == SHOWDUINO_PIXEL_CMD_OWN_GRANT
                             ? SHOWDUINO_OWNER_EV_GRANT
                             : SHOWDUINO_OWNER_EV_KEEP);
  }

  // P4 ownership alone does not prohibit commissioning an idle output.
  const bool setup = cmd == SHOWDUINO_PIXEL_CMD_COUNT || cmd == SHOWDUINO_PIXEL_CMD_INIT;
  const bool idleSetup = setup && !audioPixelEngineEmergency() &&
      st != SHOWDUINO_PIXEL_ST_EMERGENCY && audioPixelEngineActiveSegments() == 0 &&
      !audioPixelEngineLocateActive();
  const ShowduinoPixelFail gate = showduino_pixel_can_accept_ex(
      idleSetup ? SHOWDUINO_PIXEL_ST_UNINIT : st, cmd, origin, initialised ? 1 : 0);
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
    audioPixelOwnerApplyEvent(SHOWDUINO_OWNER_EV_EMERGENCY_STOP);
    audioPixelEngineOnEmergency(true);
    sShowClock.onEmergency(millis());
    audioPixelNodeStateSet(SHOWDUINO_PIXEL_ST_EMERGENCY);
    SD_LOGI("PIXEL", "EMERGENCY ACTIVE");
    char line[48];
    snprintf(line, sizeof(line), "PIXEL:EMERGENCY:%lu", (unsigned long)sequence);
    report(line, sequence);
    return;
  }

  if (cmd == SHOWDUINO_PIXEL_CMD_EMERGENCY_CLEAR) {
    audioPixelOwnerApplyEvent(SHOWDUINO_OWNER_EV_EMERGENCY_CLEAR);
    onOwnerEdges();
    audioPixelEngineOnEmergency(false);
    // The clock latch is NOT cleared here on purpose: if ESTOP fired
    // while paused, RESUME stays refused until a fresh show.
    sShowClock.onEmergencyCleared();
    audioPixelEngineBlackout();
    SD_LOGI("PIXEL", "EMERGENCY CLEARED");
    if (audioPixelNodeState() != SHOWDUINO_PIXEL_ST_FAULT) {
      audioPixelNodeStateSet(SHOWDUINO_PIXEL_ST_SEARCHING);
    }
    char line[48];
    snprintf(line, sizeof(line), "PIXEL:IDLE:%lu", (unsigned long)sequence);
    report(line, sequence);
    return;
  }

  if (cmd == SHOWDUINO_PIXEL_CMD_ID) {
    const char *v = strstr(work, "ID:");
    if (!v || !audioPixelIdentitySetId(v + 3)) {
      report("PIXEL:ERROR:ID", sequence);
      return;
    }
    SD_LOGI("PIXEL", "NODE ID -> %s", audioPixelIdentityId());
    char line[48];
    snprintf(line, sizeof(line), "PIXEL:ID:OK:%s", audioPixelIdentityId());
    report(line, sequence);
    return;
  }

  if (cmd == SHOWDUINO_PIXEL_CMD_NAME) {
    const char *v = strstr(work, "NAME:");
    if (!v || !audioPixelIdentitySetName(v + 5)) {
      report("PIXEL:ERROR:NAME", sequence);
      return;
    }
    SD_LOGI("PIXEL", "NAME -> %s", audioPixelIdentityName());
    char line[64];
    snprintf(line, sizeof(line), "PIXEL:NAME:OK:%s", audioPixelIdentityName());
    report(line, sequence);
    return;
  }

  if (cmd == SHOWDUINO_PIXEL_CMD_STATUS) {
    if (origin != SHOWDUINO_CMD_ORIGIN_SHOW) audioPixelEnginePrintStatus();
    char line[96];
    audioPixelProtocolFormatStatus(line, sizeof(line));
    report(line, sequence);
    char caps[96];
    snprintf(caps, sizeof(caps), "PIXEL:CAPS:%s", SHOWDUINO_AUDIO_PIXEL_CAPS);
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

  // Round-2 retry deduplication: a show-origin theatrical cue with a
  // non-zero seq this line already executed is a lost-ACK retry.
  // Re-send PIXEL:ACCEPTED without re-executing the effect. A stale
  // seq is never executed. EMERGENCY_STOP / EMERGENCY_CLEAR are never
  // deduplicated (P4 resends them every reconciliation tick).
  if (origin == SHOWDUINO_CMD_ORIGIN_SHOW && sequence &&
      showduino_pixel_cmd_theatrical(cmd)) {
    const ShowduinoCueDedup::DedupResult seen =
        sDedup.shouldExecute(sequence, work);
    if (seen == ShowduinoCueDedup::DedupResult::Duplicate) {
      char accepted[48];
      snprintf(accepted, sizeof(accepted), "PIXEL:ACCEPTED:%lu", (unsigned long)sequence);
      report(accepted, sequence);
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
  if (origin == SHOWDUINO_CMD_ORIGIN_SHOW) {
    SD_LOGI("PIXEL", "RX: %s", work);
  }
  if (audioPixelEngineHandleCommand(work, reply, sizeof(reply))) {
    if (reply[0]) report(reply, sequence);
    // AUD-C01(b): per-cue delivery receipt, same wire format as the C3
    // Pixel Node. The P4-side tracking for Audio Node pixel reports is
    // a flagged follow-up (audioNodeLinkHandleReport only handles
    // PIXEL:STATUS:/CAPS: today); emitting the receipt now keeps the
    // wire format identical so that follow-up is P4-only.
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

void audioPixelProtocolLocalTest() {
  if (audioPixelEngineEmergency()) {
    Serial.println("[PIXEL] Local test blocked — emergency");
    return;
  }
  if (audioPixelNodeStateShowControlled()) {
    Serial.println("[PIXEL] Local test blocked — P4 show control");
    return;
  }
  if (!audioPixelEngineReady()) {
    Serial.println("[PIXEL] Local test blocked — NOT INITIALISED");
    return;
  }
  if (audioPixelEngineLocateActive()) {
    audioPixelProtocolApply("PIXEL:BLACKOUT", 0, SHOWDUINO_CMD_ORIGIN_LOCAL);
    return;
  }
  audioPixelProtocolApply("PIXEL:TEST", 0, SHOWDUINO_CMD_ORIGIN_LOCAL);
}

void audioPixelProtocolService() {
  audioPixelOwnerTick();
  onOwnerEdges();
  audioEspNowService();

  if (sApDueMs && (int32_t)(millis() - sApDueMs) >= 0) {
    sApDueMs = 0;
  
  }


  const uint32_t announceMs =
      (audioPixelOwnerMode() == SHOWDUINO_OWNER_SHOW_CONTROLLED)
          ? SHOWDUINO_AUDIO_ANNOUNCE_MS
          : SHOWDUINO_AUDIO_ANNOUNCE_SEARCH_MS;
  if ((millis() - sLastAnnounce) >= announceMs) {
    sLastAnnounce = millis();
    /* Audio Node discovery is authoritative; pixel capability is included in
       AUDIO:CAPS rather than advertising a second node identity. */
  }
  (void)sActiveSeq;
}
