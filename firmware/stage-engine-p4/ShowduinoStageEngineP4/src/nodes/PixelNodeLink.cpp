#include "PixelNodeLink.h"
#include "../../../protocol/showduino_legacy_strings.h"
#include "../../../protocol/showduino_state_wire.h"
#include "../../../protocol/showduino_log.h"
#include "../../../protocol/showduino_node_packet.h"

extern bool emergencyLocked;
bool sendToDirector(const String &message);
void stageCommsSendLine(const char *line);

static PixelNodeStatus sNodes[SHOWDUINO_PIXEL_NODE_MAX_NODES];
static uint32_t sSeq = 1;
static uint32_t sRouteDropped = 0; // AUD-M06: ROUTE lines dropped for exceeding the 180-char line
static uint32_t sKeepaliveMs = 0;
static uint32_t sPublishMs = 0;
static char sLastWire[24] = "";
static char sLastDetail[96] = "";
// AUD-M08 (Round 3): show phase as this link sees it, shared by all
// pixel slots (one show). Rules as in AudioNodeLink: emergency wins,
// a RUNNING phase with no clock broadcast for 10 s is STOPPED.
static ShowduinoNodeReconcile::ShowPhase sShowPhase =
    ShowduinoNodeReconcile::ShowPhase::Stopped;
static uint32_t sLastShowMs = 0;
static uint32_t sLastClockMs = 0;

// AUD-C01(b): per-cue delivery receipts, mirroring AudioNodeLink. One
// pixel cue compiles to up to 11 separate commands, each tracked here
// until the node reports PIXEL:ACCEPTED:<seq> (or
// PIXEL:FAILED:<seq>:<reason>). 64 slots cover several clips landing on
// one timestamp. Unlike audio, a missing receipt only counts and
// reports - it never retries the command (a retried START could
// resurrect a segment whose STOP already fired) and never aborts the
// show (an old node sends no ACCEPTED at all). Whether a missing pixel
// receipt should abort the show like audio does is a decision for Toby.
static PixelNodeStatus *findById(const char *id);
struct PixelReceipt {
  uint32_t seq = 0;
  uint32_t sent = 0;
  char id[SHOWDUINO_PIXEL_ID_MAX + 1] = "";
};
static PixelReceipt sReceipts[64];
static void receiptFailure(uint32_t seq, const char *id) {
  PixelNodeStatus *st = id && id[0] ? findById(id) : nullptr;
  if (st) st->receiptFailures++;
  SD_LOGW("PIXEL", "Delivery receipt missing/rejected id=%s seq=%lu",
          id && id[0] ? id : "-", (unsigned long)seq);
  char line[64];
  snprintf(line, sizeof(line), "PIXEL:EXEC:UNVERIFIED:%s:%lu",
           id && id[0] ? id : "-", (unsigned long)seq);
  sendToDirector(String(line));
}
static bool trackReceipt(uint32_t seq, const char *id) {
  for (auto &r : sReceipts) {
    if (!r.seq) {
      r.seq = seq;
      r.sent = millis();
      if (id) strncpy(r.id, id, sizeof(r.id) - 1);
      return true;
    }
  }
  receiptFailure(seq, id);
  return false;
}
static PixelReceipt *findReceipt(uint32_t seq) {
  if (seq) {
    for (auto &r : sReceipts) if (r.seq == seq) return &r;
  }
  return nullptr;
}

static void routeTo(const char *id, uint32_t seq, const char *cmd) {
  char line[180];
  // AUD-M06: see AudioNodeLink route() — a truncated ROUTE line would
  // reach the node as a different, shorter command. Drop, count, log.
  const int n = snprintf(line, sizeof(line), "ROUTE:PIXEL:%s:%lu:%s",
           id && id[0] ? id : "LED-00",
           (unsigned long)seq,
           cmd ? cmd : "");
  if (n < 0 || (size_t)n >= sizeof(line)) {
    ++sRouteDropped;
    SD_LOGW("PIXEL", "ROUTE dropped: command too long for 180-char line (%lu dropped)",
            (unsigned long)sRouteDropped);
    return;
  }
  stageCommsSendLine(line);
}

static PixelNodeStatus *findById(const char *id) {
  if (!id || !id[0]) return nullptr;
  for (uint8_t i = 0; i < SHOWDUINO_PIXEL_NODE_MAX_NODES; ++i) {
    if (sNodes[i].used && showduino_pixel_id_equal(sNodes[i].id, id)) return &sNodes[i];
  }
  return nullptr;
}

static PixelNodeStatus *findByMac(const char *mac) {
  if (!mac || strlen(mac) < 17) return nullptr;
  for (uint8_t i = 0; i < SHOWDUINO_PIXEL_NODE_MAX_NODES; ++i) {
    if (sNodes[i].used && !strcasecmp(sNodes[i].mac, mac)) return &sNodes[i];
  }
  return nullptr;
}

static PixelNodeStatus *allocSlot(const char *id, const char *mac) {
  PixelNodeStatus *hit = findById(id);
  if (!hit) hit = findByMac(mac);
  if (hit) return hit;
  for (uint8_t i = 0; i < SHOWDUINO_PIXEL_NODE_MAX_NODES; ++i) {
    if (!sNodes[i].used) {
      sNodes[i] = PixelNodeStatus();
      sNodes[i].used = true;
      return &sNodes[i];
    }
  }
  return nullptr;
}

static const char *wireToken() {
  uint8_t online = 0, seen = 0, fault = 0, em = 0;
  for (uint8_t i = 0; i < SHOWDUINO_PIXEL_NODE_MAX_NODES; ++i) {
    if (!sNodes[i].used || !sNodes[i].seen) continue;
    seen++;
    if (sNodes[i].online) online++;
    if (!strcmp(sNodes[i].state, "FAULT")) fault++;
    if (!strcmp(sNodes[i].state, "EMERGENCY")) em++;
  }
  if (!seen || !online) return "OFFLINE";
  if (em) return "EMERGENCY";
  if (fault) return "FAULT";
  return "ONLINE";
}

static void publishState(bool force = false) {
  char line[48];
  const char *tok = wireToken();
  if (force || strcmp(sLastWire, tok) != 0) {
    snprintf(line, sizeof(line), "%s%s", SHOWDUINO_WIRE_STATE_NODE_PIXEL_PREFIX, tok);
    if (sendToDirector(String(line))) {
      strncpy(sLastWire, tok, sizeof(sLastWire) - 1);
      sLastWire[sizeof(sLastWire) - 1] = '\0';
    }
  }
  const char *firstId = "-";
  const char *firstSt = "OFFLINE";
  uint8_t online = 0, seen = 0;
  for (uint8_t i = 0; i < SHOWDUINO_PIXEL_NODE_MAX_NODES; ++i) {
    if (!sNodes[i].used || !sNodes[i].seen) continue;
    seen++;
    if (sNodes[i].online) {
      if (!online) {
        firstId = sNodes[i].id[0] ? sNodes[i].id : "-";
        firstSt = sNodes[i].state[0] ? sNodes[i].state : "ONLINE";
      }
      online++;
    }
  }
  char detail[96];
  snprintf(detail, sizeof(detail), "%s%u:%u:%s:%s",
           SHOWDUINO_WIRE_STATE_NODE_PIXEL_DETAIL_PREFIX,
           (unsigned)online, (unsigned)seen, firstId, firstSt);
  if (force || strcmp(sLastDetail, detail) != 0) {
    if (sendToDirector(String(detail))) {
      strncpy(sLastDetail, detail, sizeof(sLastDetail) - 1);
    }
  }
  sPublishMs = millis();
}

void pixelNodeLinkPublishToDirector() { publishState(true); }

uint8_t pixelNodeLinkOnlineCount() {
  uint8_t n = 0;
  for (uint8_t i = 0; i < SHOWDUINO_PIXEL_NODE_MAX_NODES; ++i) {
    if (sNodes[i].used && sNodes[i].online) n++;
  }
  return n;
}

uint8_t pixelNodeLinkSeenCount() {
  uint8_t n = 0;
  for (uint8_t i = 0; i < SHOWDUINO_PIXEL_NODE_MAX_NODES; ++i) {
    if (sNodes[i].used && sNodes[i].seen) n++;
  }
  return n;
}

const PixelNodeStatus *pixelNodeLinkFind(const char *id) { return findById(id); }

const PixelNodeStatus *pixelNodeLinkSlot(uint8_t i) {
  if (i >= SHOWDUINO_PIXEL_NODE_MAX_NODES) return nullptr;
  if (!sNodes[i].used) return nullptr;
  return &sNodes[i];
}

// AUD-M08 (Round 3): reconcile helpers (see AudioNodeLink for the
// rules; the pixel variants are per-slot).
static ShowduinoNodeReconcile::ShowPhase reconcilePhase() {
  using namespace ShowduinoNodeReconcile;
  if (emergencyLocked) return ShowPhase::Emergency;
  if (sShowPhase == ShowPhase::Running && sLastClockMs &&
      (millis() - sLastClockMs) > 10000UL) {
    return ShowPhase::Stopped;
  }
  return sShowPhase;
}

static bool snapshotsEqual(const ShowduinoNodeReconcile::NodeSnapshot &a,
                           const ShowduinoNodeReconcile::NodeSnapshot &b) {
  return a.kind == b.kind && !strcmp(a.nodeId, b.nodeId) &&
         a.lastSeq == b.lastSeq && a.showMs == b.showMs &&
         a.emergency == b.emergency &&
         a.pixelActiveSegments == b.pixelActiveSegments &&
         a.pixelBrightness == b.pixelBrightness;
}

static void runReconcileFor(PixelNodeStatus *st,
                            const ShowduinoNodeReconcile::NodeSnapshot &snap,
                            bool force) {
  using namespace ShowduinoNodeReconcile;
  if (!st) return;
  if (!force && st->haveLastSnapshot && (millis() - st->reconcileMs) < 5000UL &&
      snapshotsEqual(snap, st->lastSnapshot)) {
    SD_LOGD("PIXEL", "Reconnect: identical snapshot re-delivered, reconcile skipped");
    return;
  }
  st->lastSnapshot = snap;
  st->haveLastSnapshot = true;

  ExpectedState exp;
  exp.kind = NodeKind::Pixel;
  strncpy(exp.nodeId, st->id, sizeof(exp.nodeId) - 1);
  exp.wanted.pixelWanted = st->wantPixel;
  strncpy(exp.wanted.pixelCommand, st->wantPixelCommand,
          sizeof(exp.wanted.pixelCommand) - 1);

  ReconcileOutcome out = reconcileNode(snap, exp, reconcilePhase(), sLastShowMs,
                                       &st->reconcileEpoch, st->reconcileResumeBase);
  strncpy(st->reconcileSummary, out.summary, sizeof(st->reconcileSummary) - 1);
  st->reconcileMs = millis();
  st->reconcileNeedsOperator = out.needsOperator;

  uint8_t resumeIdx = 0;
  for (uint8_t i = 0; i < out.actionCount; ++i) {
    const ReconcileAction &a = out.actions[i];
    if (!a.command[0]) continue;
    char wire[96];
    if (a.kind == ActionKind::ResyncClock) {
      // The reconciler emits audio-spelled clock lines; translate.
      if (!translateClockLine(a.command, "PIXEL", wire, sizeof(wire))) continue;
    } else {
      strncpy(wire, a.command, sizeof(wire) - 1);
      wire[sizeof(wire) - 1] = '\0';
    }
    const uint32_t seq = (a.kind == ActionKind::ResumeOutput)
                             ? (st->reconcileResumeBase + resumeIdx++)
                             : sSeq++;
    routeTo(st->id, seq, wire);
    if (a.kind == ActionKind::ResumeOutput) {
      st->reconcileEpoch.noteResumeSent(seq, a.command);
    }
    // Receipts are tracked for stops and resumes only: a clock line
    // gets no ACCEPTED, so tracking it would count a false delivery
    // failure.
    if (a.kind == ActionKind::ResumeOutput || a.kind == ActionKind::StopOutput) {
      trackReceipt(seq, st->id);
    }
    st->pending = true;
    st->pendingSeq = seq;
    strncpy(st->lastLife, "PENDING", sizeof(st->lastLife) - 1);
  }
  if (out.actionCount) {
    SD_LOGI("PIXEL", "Reconnect reconciled %s: %s", st->id, out.summary);
  }
  char line[240];
  snprintf(line, sizeof(line), "NODE:RECONCILE:PIXEL:%s:%s", st->id, out.summary);
  sendToDirector(String(line));
  publishState();
}

void pixelNodeLinkBegin() {
  for (uint8_t i = 0; i < SHOWDUINO_PIXEL_NODE_MAX_NODES; ++i) sNodes[i] = PixelNodeStatus();
  for (auto &r : sReceipts) r = PixelReceipt{};
  sLastWire[0] = '\0';
  sLastDetail[0] = '\0';
  sShowPhase = ShowduinoNodeReconcile::ShowPhase::Stopped;
  sLastShowMs = 0;
  sLastClockMs = 0;
}

void pixelNodeLinkLoop() {
  for (uint8_t i = 0; i < SHOWDUINO_PIXEL_NODE_MAX_NODES; ++i) {
    PixelNodeStatus &st = sNodes[i];
    if (!st.used || !st.online || !st.lastRxMs) continue;
    if ((millis() - st.lastRxMs) > 8000UL) {
      st.online = false;
      strncpy(st.state, "OFFLINE", sizeof(st.state) - 1);
      st.pending = false;
      SD_LOGW("PIXEL", "Pixel Node %s offline", st.id[0] ? st.id : "-");
      publishState();
    }
  }
  // AUD-C01(b): a theatrical command with no ACCEPTED within 2 s is a
  // lost cue. Count it and tell the Director; do not retry or abort.
  for (auto &r : sReceipts) {
    if (r.seq && millis() - r.sent >= 2000UL) {
      receiptFailure(r.seq, r.id);
      r = PixelReceipt{};
    }
  }
  // AUD-M08 (Round 3): snapshot wait timeout per node — the node never
  // answered RECONCILE (old firmware, or the reply was lost). Fall
  // back to the Round-2 behaviour: the keepalive STATUS poll below
  // keeps reporting state, and the operator is told the node was NOT
  // reconciled.
  for (uint8_t i = 0; i < SHOWDUINO_PIXEL_NODE_MAX_NODES; ++i) {
    PixelNodeStatus &st = sNodes[i];
    if (!st.used || !st.online) continue;
    if (st.reconcileSession.tick(millis())) {
      SD_LOGW("PIXEL", "Reconnect: node %s did not answer RECONCILE; STATUS poll only, state NOT reconciled",
              st.id[0] ? st.id : "-");
      char line[96];
      snprintf(line, sizeof(line), "NODE:RECONCILE:PIXEL:%s:TIMEOUT:STATUS_ONLY",
               st.id[0] ? st.id : "-");
      sendToDirector(String(line));
      st.reconcileNeedsOperator = true;
      strncpy(st.reconcileSummary, "snapshot timeout: STATUS poll only, not reconciled",
              sizeof(st.reconcileSummary) - 1);
      st.reconcileMs = millis();
    }
  }
  if ((millis() - sKeepaliveMs) >= 2000UL) {
    sKeepaliveMs = millis();
    for (uint8_t i = 0; i < SHOWDUINO_PIXEL_NODE_MAX_NODES; ++i) {
      if (!sNodes[i].used || !sNodes[i].online) continue;
      routeTo(sNodes[i].id, sSeq++, "PIXEL:OWN:GRANT");
      routeTo(sNodes[i].id, sSeq++, "PIXEL:STATUS");
    }
  }
  if ((millis() - sPublishMs) >= 3000UL) publishState(true);
}

bool pixelNodeLinkHandleReport(const char *line) {
  if (!line || strncmp(line, "NODE:PIXEL:", 11) != 0) return false;
  const char *p = line + 11;
  SD_LOGT("PIXEL", "node RX %s", p);

  if (!strncmp(p, "ANNOUNCE:", 9)) {
    ShowduinoPixelAnnounce an{};
    if (!showduino_pixel_parse_announce(p, &an)) return true;
    PixelNodeStatus *st = allocSlot(an.id, an.mac);
    if (!st) {
      SD_LOGW("PIXEL", "No slot for %s — max %u Pixel Nodes",
              an.id[0] ? an.id : an.mac, (unsigned)SHOWDUINO_PIXEL_NODE_MAX_NODES);
      return true;
    }
    const bool wasOnline = st->online;
    st->seen = true;
    st->online = true;
    st->lastRxMs = millis();
    if (an.id[0]) strncpy(st->id, an.id, sizeof(st->id) - 1);
    if (an.name[0]) strncpy(st->name, an.name, sizeof(st->name) - 1);
    if (an.mac[0]) strncpy(st->mac, an.mac, sizeof(st->mac) - 1);
    if (an.firmware[0]) strncpy(st->firmware, an.firmware, sizeof(st->firmware) - 1);
    if (an.state[0]) strncpy(st->state, an.state, sizeof(st->state) - 1);
    st->pixelCount = an.pixelCount;
    st->initialised = an.initialised != 0;
    st->segments = an.segments;
    if (!wasOnline) {
      SD_LOGI("PIXEL", "Pixel Node online ID=%s FW=%s MAC=%s",
              st->id[0] ? st->id : "-",
              st->firmware[0] ? st->firmware : "-",
              st->mac[0] ? st->mac : "-");
      // AUD-M08 (Round 3): reconcile handshake — new epoch, per-epoch
      // resume block, snapshot query. ANNOUNCE is periodic, so this
      // runs only on the offline -> online transition, never on a
      // routine re-announce. STATUS follows as the fallback.
      st->reconcileEpoch.noteReconnect();
      st->reconcileResumeBase = sSeq;
      sSeq += 8;
      st->reconcileSession.begin(millis());
      if (st->id[0]) routeTo(st->id, sSeq++, "PIXEL:RECONCILE");
    }
    if (st->id[0]) {
      routeTo(st->id, sSeq++, "PIXEL:OWN:GRANT");
      routeTo(st->id, sSeq++, "PIXEL:STATUS");
    }
    publishState();
    return true;
  }

  // AUD-M08 (Round 3): the reconcile snapshot for one pixel node.
  // The snapshot carries the node's id, so the slot is found by id —
  // unlike STATUS, which falls back to the single online node.
  if (!strncmp(p, "RECONCILE:SNAPSHOT:", 19)) {
    ShowduinoNodeReconcile::NodeSnapshot snap;
    if (!ShowduinoNodeReconcile::parseSnapshot(p, snap)) {
      SD_LOGW("PIXEL", "Reconnect: unparseable snapshot (%s)",
              snap.parseError[0] ? snap.parseError : "?");
      sendToDirector("NODE:RECONCILE:PIXEL:SNAPSHOT_UNPARSEABLE");
      return true;
    }
    PixelNodeStatus *st = snap.nodeId[0] ? findById(snap.nodeId) : nullptr;
    if (!st) {
      SD_LOGW("PIXEL", "Reconnect: snapshot for unknown node %s",
              snap.nodeId[0] ? snap.nodeId : "-");
      return true;
    }
    st->reconcileSession.onSnapshot(millis());
    runReconcileFor(st, snap, false);
    publishState();
    return true;
  }

  /* STATUS / PIXEL:* reports without announce still refresh last-seen if we can
   * match a single online node; otherwise keep the report as TRACE. */
  PixelNodeStatus *only = nullptr;
  uint8_t nOn = 0;
  for (uint8_t i = 0; i < SHOWDUINO_PIXEL_NODE_MAX_NODES; ++i) {
    if (sNodes[i].used && sNodes[i].online) {
      nOn++;
      only = &sNodes[i];
    }
  }
  if (nOn == 1 && only) {
    only->lastRxMs = millis();
  }

  if (!strncmp(p, "STATUS:", 7)) {
    if (nOn == 1 && only) {
      char buf[96];
      strncpy(buf, p + 7, sizeof(buf) - 1);
      buf[sizeof(buf) - 1] = '\0';
      char *save = nullptr;
      char *stt = strtok_r(buf, ":", &save);
      char *pc = strtok_r(nullptr, ":", &save);
      char *ini = strtok_r(nullptr, ":", &save);
      char *sg = strtok_r(nullptr, ":", &save);
      char *fault = strtok_r(nullptr, ":", &save);
      char *bri = strtok_r(nullptr, ":", &save);
      if (stt) strncpy(only->state, stt, sizeof(only->state) - 1);
      if (pc && pc[0] == 'P') only->pixelCount = (uint16_t)atoi(pc + 1);
      if (ini && ini[0] == 'I') only->initialised = ini[1] == '1';
      if (sg && sg[0] == 'S') only->segments = (uint8_t)atoi(sg + 1);
      // AUD-M33: B<brightness> follows the fault token; an older node
      // that never sends it keeps the 255 default.
      if (bri && bri[0] == 'B') only->brightness = (uint8_t)atoi(bri + 1);
      if (fault && strcmp(fault, "-") != 0 && strcmp(fault, "NONE") != 0) {
        strncpy(only->lastError, fault, sizeof(only->lastError) - 1);
      } else if (fault) {
        only->lastError[0] = '\0';
      }
    }
    publishState();
    return true;
  }

  if (!strncmp(p, "PIXEL:OWNED:", 12) || !strncmp(p, "OWNED:", 6)) return true;
  if (!strncmp(p, "PIXEL:EMERGENCY:", 16) || !strncmp(p, "EMERGENCY:", 10)) {
    if (nOn == 1 && only) strncpy(only->state, "EMERGENCY", sizeof(only->state) - 1);
    SD_LOG_EMERGENCY("PIXEL", true);
    publishState();
    return true;
  }
  if (!strncmp(p, "PIXEL:FAILED:", 13) || !strncmp(p, "FAILED:", 7)) {
    // AUD-C01(b): a FAILED report carries the routed seq
    // (PIXEL:FAILED:<seq>:<reason>). Clear the waiting receipt and
    // count it as a delivery failure.
    const char *after = !strncmp(p, "PIXEL:FAILED:", 13) ? p + 13 : p + 7;
    char *end = nullptr;
    const uint32_t seq = (uint32_t)strtoul(after, &end, 10);
    PixelReceipt *receipt = end && *end == ':' ? findReceipt(seq) : nullptr;
    if (receipt) {
      receiptFailure(seq, receipt->id);
      *receipt = PixelReceipt{};
    }
    if (nOn == 1 && only) {
      const char *reason = strrchr(p, ':');
      if (reason && reason[1]) strncpy(only->lastError, reason + 1, sizeof(only->lastError) - 1);
      only->pending = false;
    }
    publishState();
    return true;
  }
  if (!strncmp(p, "PIXEL:ACCEPTED:", 15)) {
    // AUD-C01(b): delivery receipt for one routed theatrical command.
    const uint32_t seq = (uint32_t)strtoul(p + 15, nullptr, 10);
    PixelReceipt *receipt = findReceipt(seq);
    if (receipt) {
      PixelNodeStatus *st = findById(receipt->id);
      if (st && st->pendingSeq == seq) st->pending = false;
      *receipt = PixelReceipt{};
    }
    return true;
  }
  return true;
}

bool pixelNodeLinkHandleCommand(const char *command, char *reply, size_t replyLen) {
  if (!command || strncmp(command, "PIXEL:NODE:", 11) != 0) return false;
  if (reply && replyLen) reply[0] = '\0';

  char id[SHOWDUINO_PIXEL_ID_MAX + 1] = "";
  char inner[SHOWDUINO_NODE_COMMAND_MAX];
  if (!showduino_pixel_inner_command(command, id, sizeof(id), inner, sizeof(inner))) {
    if (reply && replyLen) strncpy(reply, "REJECTED:PIXEL:BAD_ID", replyLen - 1);
    return true;
  }

  const bool alwaysOk =
      !strcmp(inner, "PIXEL:STATUS") ||
      !strcmp(inner, "PIXEL:OFF") ||
      !strcmp(inner, "PIXEL:BLACKOUT");
  if (emergencyLocked && !alwaysOk) {
    if (reply && replyLen) strncpy(reply, "REJECTED:PIXEL:EMERGENCY_ACTIVE", replyLen - 1);
    return true;
  }

  PixelNodeStatus *st = findById(id);
  if ((!st || !st->online) && !alwaysOk) {
    SD_LOGW("PIXEL", "NODE_UNAVAILABLE %s — timeline continues", id);
    sendToDirector(String(SHOWDUINO_WIRE_NODE_UNAVAILABLE_PREFIX) + "PIXEL:" + id);
    if (reply && replyLen) {
      showduino_pixel_format_offline(reply, replyLen, id);
    }
    return true;
  }

  const uint32_t seq = sSeq++;
  if (st) {
    st->pending = true;
    st->pendingSeq = seq;
    strncpy(st->lastLife, "PENDING", sizeof(st->lastLife) - 1);
  }
  // AUD-M08 (Round 3): remember the last theatrical command for this
  // node — the P4's pixel expectation at reconcile time. BLACKOUT /
  // OFF clear it. Limitation: only the most recent command is kept, so
  // a multi-segment line resumes its last segment only (see the spec).
  if (st) {
    if (!strcmp(inner, "PIXEL:BLACKOUT") || !strcmp(inner, "PIXEL:OFF")) {
      st->wantPixel = false;
      st->wantPixelCommand[0] = '\0';
    } else if (!strncmp(inner, "PIXEL:SEGMENT:", 14) ||
               !strcmp(inner, "PIXEL:START")) {
      st->wantPixel = true;
      strncpy(st->wantPixelCommand, inner, sizeof(st->wantPixelCommand) - 1);
    }
  }
  routeTo(id, seq, inner);
  // AUD-C01(b): track theatrical commands for their delivery receipt.
  // STATUS has no receipt (the node answers with a status report, not
  // ACCEPTED); OFF/BLACKOUT are theatrical and do report ACCEPTED.
  // Keepalive OWN:GRANT/STATUS never pass through here.
  if (showduino_pixel_cmd_theatrical(showduino_pixel_classify_command(inner))) {
    trackReceipt(seq, id);
  }
  if (reply && replyLen) {
    snprintf(reply, replyLen, "PIXEL:PENDING:%s:%lu", id, (unsigned long)seq);
  }
  return true;
}

void pixelNodeLinkOnEmergency(bool active) {
  const char *cmd = active ? "EMERGENCY:STOP" : "EMERGENCY:CLEAR";
  for (uint8_t i = 0; i < SHOWDUINO_PIXEL_NODE_MAX_NODES; ++i) {
    if (!sNodes[i].used || !sNodes[i].id[0]) continue;
    routeTo(sNodes[i].id, 0, cmd);
    if (active && sNodes[i].online) {
      strncpy(sNodes[i].state, "EMERGENCY", sizeof(sNodes[i].state) - 1);
      sNodes[i].pending = false;
    }
  }
  // AUD-M08 (Round 3): emergency phase tracking (conservative Paused
  // after a clear — see audioNodeLinkOnEmergency).
  sShowPhase = active ? ShowduinoNodeReconcile::ShowPhase::Emergency
                      : ShowduinoNodeReconcile::ShowPhase::Paused;
  publishState();
}

// AUD-M08 (Round 3): show ended — see audioNodeLinkOnShowStopped.
void pixelNodeLinkOnShowStopped() {
  sShowPhase = ShowduinoNodeReconcile::ShowPhase::Stopped;
  sLastShowMs = 0;
  for (uint8_t i = 0; i < SHOWDUINO_PIXEL_NODE_MAX_NODES; ++i) {
    sNodes[i].wantPixel = false;
    sNodes[i].wantPixelCommand[0] = '\0';
  }
}

// Round-2 pause/resume: show-clock broadcast, one ROUTE per known node.
void pixelNodeLinkBroadcastShow(const char *kind, uint32_t showMs) {
  if (!kind || !*kind) return;
  // AUD-M08 (Round 3): the show-clock broadcasts are this link's phase
  // + show-time source at reconcile time.
  sLastShowMs = showMs;
  sLastClockMs = millis();
  if (!strcmp(kind, "PAUSE")) {
    sShowPhase = ShowduinoNodeReconcile::ShowPhase::Paused;
  } else {
    sShowPhase = ShowduinoNodeReconcile::ShowPhase::Running;
  }
  char inner[64];
  snprintf(inner, sizeof(inner), "PIXEL:SHOW:%s:%lu", kind, (unsigned long)showMs);
  for (uint8_t i = 0; i < SHOWDUINO_PIXEL_NODE_MAX_NODES; ++i) {
    if (!sNodes[i].used || !sNodes[i].id[0] || !sNodes[i].online) continue;
    routeTo(sNodes[i].id, sSeq++, inner);
  }
}

void pixelNodeLinkAppendJsonArray(String &json) {
  json += "[\n";
  bool first = true;
  for (uint8_t i = 0; i < SHOWDUINO_PIXEL_NODE_MAX_NODES; ++i) {
    const PixelNodeStatus &st = sNodes[i];
    if (!st.used || !st.seen) continue;
    if (!first) json += ",\n";
    first = false;
    const uint32_t age = (st.lastRxMs && st.online) ? (millis() - st.lastRxMs) : 0;
    json += "    {\n";
    json += "      \"id\": \"";
    json += st.id;
    json += "\",\n      \"name\": \"";
    json += st.name[0] ? st.name : st.id;
    json += "\",\n      \"type\": \"PIXEL\",\n";
    json += "      \"seen\": true,\n      \"online\": ";
    json += st.online ? "true" : "false";
    json += ",\n      \"initialised\": ";
    json += st.initialised ? "true" : "false";
    json += ",\n      \"pixelCount\": ";
    json += String((unsigned)st.pixelCount);
    json += ",\n      \"brightness\": ";
    json += String((unsigned)st.brightness);
    json += ",\n      \"maxPixels\": ";
    json += String((unsigned)SHOWDUINO_PIXEL_NODE_MAX_PIXELS);
    json += ",\n      \"segments\": ";
    json += String((unsigned)st.segments);
    json += ",\n      \"state\": \"";
    json += st.state;
    json += "\",\n      \"mac\": \"";
    json += st.mac;
    json += "\",\n      \"firmware\": \"";
    json += st.firmware;
    json += "\",\n      \"lastError\": \"";
    json += st.lastError;
    json += "\",\n      \"receiptFailures\": ";
    json += String((unsigned long)st.receiptFailures);
    // AUD-M08 (Round 3): last reconcile outcome (Director/Studio diagnostics).
    json += ",\n      \"reconcile\": {\n";
    json += "        \"summary\": \"";
    json += st.reconcileSummary;
    json += "\",\n        \"needsOperator\": ";
    json += st.reconcileNeedsOperator ? "true" : "false";
    json += "\n      }";
    json += ",\n      \"lastContactMs\": ";
    json += String((unsigned long)age);
    json += "\n    }";
  }
  json += "\n  ]";
}

void pixelNodeLinkAppendDevicesJson(String &json, bool &first) {
  for (uint8_t i = 0; i < SHOWDUINO_PIXEL_NODE_MAX_NODES; ++i) {
    const PixelNodeStatus &st = sNodes[i];
    if (!st.used || !st.seen) continue;
    if (!first) json += ",\n";
    first = false;
    json += "    {\n";
    json += "      \"id\": \"";
    json += st.id;
    json += "\",\n      \"name\": \"Pixel Node\",\n";
    json += "      \"friendlyName\": \"";
    json += st.name[0] ? st.name : st.id;
    json += "\",\n      \"board\": \"ESP32-C3\",\n";
    json += "      \"role\": \"PIXEL\",\n";
    json += "      \"online\": ";
    json += st.online ? "true" : "false";
    json += ",\n      \"connectionStatus\": \"espnow-node\",\n";
    json += "      \"mac\": \"";
    json += st.mac;
    json += "\",\n      \"firmwareVersion\": \"";
    json += st.firmware;
    json += "\",\n      \"state\": \"";
    json += st.state;
    json += "\",\n      \"pixelCount\": ";
    json += String((unsigned)st.pixelCount);
    json += ",\n      \"initialised\": ";
    json += st.initialised ? "true" : "false";
    json += "\n    }";
  }
}
