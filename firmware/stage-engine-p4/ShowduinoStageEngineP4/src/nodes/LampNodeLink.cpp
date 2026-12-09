#include "LampNodeLink.h"
#include "../../../protocol/showduino_legacy_strings.h"
#include "../../../protocol/showduino_node_reconcile.h"
#include "../../../protocol/showduino_state_wire.h"
#include "../../../protocol/showduino_log.h"

extern bool emergencyLocked;
bool sendToDirector(const String &message);
void stageCommsSendLine(const char *line);

static LampNodeStatus sSt;
static uint32_t sSeq = 1;
static uint32_t sRouteDropped = 0; // AUD-M06: ROUTE lines dropped for exceeding the 180-char line
static uint32_t sKeepaliveMs = 0;
static uint32_t sPublishMs = 0;
static char sLastWire[24] = "";
static char sLastDetail[96] = "";
static char sLastSensors[120] = "";
// AUD-M08 (Round 3): reconcile handshake state (rules as in
// AudioNodeLink). Single node, so everything is file-static.
static ShowduinoNodeReconcile::ReconcileSession sReconcileSession;
static ShowduinoNodeReconcile::NodeSeqEpoch sReconcileEpoch;
static uint32_t sResumeSeqBase = 0;
static ShowduinoNodeReconcile::ShowPhase sShowPhase =
    ShowduinoNodeReconcile::ShowPhase::Stopped;
static uint32_t sLastShowMs = 0;
static uint32_t sLastClockMs = 0;
static char sWantLampFx[24] = "";
static char sWantLampCommand[96] = "";
static bool sWantLamp = false;
static ShowduinoNodeReconcile::NodeSnapshot sLastSnapshot;
static bool sHaveLastSnapshot = false;
static char sReconcileSummary[192] = "";
static uint32_t sReconcileMs = 0;
static bool sReconcileNeedsOperator = false;

static void route(uint32_t seq, const char *cmd) {
  char line[180];
  // AUD-M06: see AudioNodeLink route() — a truncated ROUTE line would
  // reach the node as a different, shorter command. Drop, count, log.
  const int n = snprintf(line, sizeof(line), "ROUTE:LAMP:%lu:%s", (unsigned long)seq, cmd ? cmd : "");
  if (n < 0 || (size_t)n >= sizeof(line)) {
    ++sRouteDropped;
    SD_LOGW("LAMP", "ROUTE dropped: command too long for 180-char line (%lu dropped)",
            (unsigned long)sRouteDropped);
    return;
  }
  stageCommsSendLine(line);
}

static const char *wireToken() {
  if (!sSt.online) return "OFFLINE";
  if (!strcmp(sSt.state, "EMERGENCY")) return "EMERGENCY";
  if (!strcmp(sSt.state, "FAULT")) return "FAULT";
  if (sSt.fxActive) return "ACTIVE";
  return "ONLINE";
}

static void publishSensors(bool force) {
  if (!sSt.sensorsValid && !force) return;
  char line[120];
  snprintf(line, sizeof(line), "%s%s:%s:%s:%s:%s:%s:%s",
           SHOWDUINO_WIRE_STATE_NODE_LAMP_SENSOR_PREFIX,
           sSt.sensors.button[0] ? sSt.sensors.button : "-",
           sSt.sensors.mic[0] ? sSt.sensors.mic : "-",
           sSt.sensors.blow[0] ? sSt.sensors.blow : "-",
           sSt.sensors.motion[0] ? sSt.sensors.motion : "-",
           sSt.sensors.light[0] ? sSt.sensors.light : "-",
           sSt.sensors.voltage[0] ? sSt.sensors.voltage : "-",
           sSt.sensors.audio[0] ? sSt.sensors.audio : "-");
  if (force || strcmp(sLastSensors, line) != 0) {
    if (sendToDirector(String(line))) {
      strncpy(sLastSensors, line, sizeof(sLastSensors) - 1);
      sLastSensors[sizeof(sLastSensors) - 1] = '\0';
    }
  }
}

static void publishExtra(bool force) {
  char line[96];
  snprintf(line, sizeof(line), "%s%s:%s:%u:%s:%s",
           SHOWDUINO_WIRE_STATE_NODE_LAMP_DETAIL_PREFIX,
           sSt.state[0] ? sSt.state : "OFFLINE",
           sSt.fx[0] ? sSt.fx : "-",
           (unsigned)sSt.brightness,
           sSt.mac[0] ? sSt.mac : "-",
           sSt.firmware[0] ? sSt.firmware : "-");
  if (force || strcmp(sLastDetail, line) != 0) {
    if (sendToDirector(String(line))) {
      strncpy(sLastDetail, line, sizeof(sLastDetail) - 1);
    }
  }
  publishSensors(force);
}

static void publishState(bool force = false) {
  char line[48];
  const char *tok = wireToken();
  if (!force && !strcmp(sLastWire, tok)) {
    publishExtra(force);
    return;
  }
  snprintf(line, sizeof(line), "%s%s", SHOWDUINO_WIRE_STATE_NODE_LAMP_PREFIX, tok);
  if (!sendToDirector(String(line))) return;
  strncpy(sLastWire, tok, sizeof(sLastWire) - 1);
  sLastWire[sizeof(sLastWire) - 1] = '\0';
  sPublishMs = millis();
  publishExtra(force);
}

void lampNodeLinkPublishToDirector() {
  publishState(true);
}

static void markRx() {
  sSt.seen = true;
  sSt.online = true;
  sSt.lastRxMs = millis();
}

void lampNodeLinkBegin() {
  sSt = LampNodeStatus();
  sLastWire[0] = '\0';
  sLastDetail[0] = '\0';
  sLastSensors[0] = '\0';
  sReconcileSession.reset();
  sReconcileEpoch = ShowduinoNodeReconcile::NodeSeqEpoch{};
  sResumeSeqBase = 0;
  sShowPhase = ShowduinoNodeReconcile::ShowPhase::Stopped;
  sLastShowMs = 0;
  sLastClockMs = 0;
  sWantLampFx[0] = '\0';
  sWantLampCommand[0] = '\0';
  sWantLamp = false;
  sHaveLastSnapshot = false;
  sReconcileSummary[0] = '\0';
  sReconcileMs = 0;
  sReconcileNeedsOperator = false;
}

// AUD-M08 (Round 3): reconcile helpers (rules as in AudioNodeLink).
static ShowduinoNodeReconcile::ShowPhase reconcilePhase() {
  using namespace ShowduinoNodeReconcile;
  if (emergencyLocked) return ShowPhase::Emergency;
  if (sShowPhase == ShowPhase::Running && sLastClockMs &&
      (millis() - sLastClockMs) > 10000UL) {
    return ShowPhase::Stopped;
  }
  return sShowPhase;
}

static void noteShowClock(const char *kind, uint32_t showMs) {
  using namespace ShowduinoNodeReconcile;
  sLastShowMs = showMs;
  sLastClockMs = millis();
  if (kind && !strcmp(kind, "PAUSE")) {
    sShowPhase = ShowPhase::Paused;
  } else {
    sShowPhase = ShowPhase::Running;  // CLOCK / RESUME
  }
}

static bool snapshotsEqual(const ShowduinoNodeReconcile::NodeSnapshot &a,
                           const ShowduinoNodeReconcile::NodeSnapshot &b) {
  return a.kind == b.kind && !strcmp(a.nodeId, b.nodeId) &&
         a.lastSeq == b.lastSeq && a.showMs == b.showMs &&
         a.emergency == b.emergency && a.lampActive == b.lampActive &&
         !strcmp(a.lampFx, b.lampFx);
}

static void runReconcile(const ShowduinoNodeReconcile::NodeSnapshot &snap, bool force) {
  using namespace ShowduinoNodeReconcile;
  if (!force && sHaveLastSnapshot && (millis() - sReconcileMs) < 5000UL &&
      snapshotsEqual(snap, sLastSnapshot)) {
    SD_LOGD("LAMP", "Reconnect: identical snapshot re-delivered, reconcile skipped");
    return;
  }
  sLastSnapshot = snap;
  sHaveLastSnapshot = true;

  ExpectedState exp;
  exp.kind = NodeKind::Lamp;
  // The lamp's logical id when known, else its MAC: the snapshot
  // carries whichever the node reports as ID.
  strncpy(exp.nodeId, sSt.logicalId[0] ? sSt.logicalId : sSt.mac,
          sizeof(exp.nodeId) - 1);
  exp.wanted.lampWanted = sWantLamp;
  strncpy(exp.wanted.lampFx, sWantLampFx, sizeof(exp.wanted.lampFx) - 1);
  strncpy(exp.wanted.lampCommand, sWantLampCommand, sizeof(exp.wanted.lampCommand) - 1);

  ReconcileOutcome out = reconcileNode(snap, exp, reconcilePhase(), sLastShowMs,
                                       &sReconcileEpoch, sResumeSeqBase);
  strncpy(sReconcileSummary, out.summary, sizeof(sReconcileSummary) - 1);
  sReconcileMs = millis();
  sReconcileNeedsOperator = out.needsOperator;

  uint8_t resumeIdx = 0;
  for (uint8_t i = 0; i < out.actionCount; ++i) {
    const ReconcileAction &a = out.actions[i];
    if (!a.command[0]) continue;
    char wire[96];
    if (a.kind == ActionKind::ResyncClock) {
      // Translate to the lamp's clock spelling, with the node id when
      // known (mirrors lampNodeLinkBroadcastShow).
      char base[64];
      if (!translateClockLine(a.command, "LAMP", base, sizeof(base))) continue;
      if (sSt.logicalId[0]) {
        snprintf(wire, sizeof(wire), "LAMP:NODE:%s:%s", sSt.logicalId, base + 5);
      } else {
        strncpy(wire, base, sizeof(wire) - 1);
        wire[sizeof(wire) - 1] = '\0';
      }
    } else {
      strncpy(wire, a.command, sizeof(wire) - 1);
      wire[sizeof(wire) - 1] = '\0';
    }
    const uint32_t seq = (a.kind == ActionKind::ResumeOutput)
                             ? (sResumeSeqBase + resumeIdx++)
                             : sSeq++;
    route(seq, wire);
    if (a.kind == ActionKind::ResumeOutput) {
      sReconcileEpoch.noteResumeSent(seq, a.command);
    }
    sSt.pending = true;
    sSt.pendingSeq = seq;
    strncpy(sSt.lastLife, "PENDING", sizeof(sSt.lastLife) - 1);
  }
  if (out.actionCount) {
    SD_LOGI("LAMP", "Reconnect reconciled: %s", out.summary);
  }
  char line[240];
  snprintf(line, sizeof(line), "NODE:RECONCILE:LAMP:%s:%s",
           sSt.logicalId[0] ? sSt.logicalId : (sSt.mac[0] ? sSt.mac : "-"),
           out.summary);
  sendToDirector(String(line));
  publishState();
}

void lampNodeLinkLoop() {
  if (sSt.online && sSt.lastRxMs && (millis() - sSt.lastRxMs) > 8000UL) {
    sSt.online = false;
    strncpy(sSt.state, "OFFLINE", sizeof(sSt.state) - 1);
    sSt.fxActive = false;
    sSt.pending = false;
    sSt.sensorsValid = false;
    SD_LOGW("LAMP", "Lamp Node offline");
    publishState();
  }
  if (sSt.online && (millis() - sKeepaliveMs) >= 2000UL) {
    sKeepaliveMs = millis();
    if (emergencyLocked) {
      route(sSeq++, "EMERGENCY:STOP");
    } else {
      route(sSeq++, "LAMP:NODE:OWN:GRANT");
    }
    route(sSeq++, "LAMP:STATUS");
  }
  if ((millis() - sPublishMs) >= 3000UL) {
    publishState(true);
  }
  // AUD-M08 (Round 3): snapshot wait timeout — see AudioNodeLink.
  if (sReconcileSession.tick(millis())) {
    SD_LOGW("LAMP", "Reconnect: node did not answer RECONCILE; STATUS poll only, state NOT reconciled");
    sendToDirector("NODE:RECONCILE:LAMP:TIMEOUT:STATUS_ONLY");
    sReconcileNeedsOperator = true;
    strncpy(sReconcileSummary, "snapshot timeout: STATUS poll only, not reconciled",
            sizeof(sReconcileSummary) - 1);
    sReconcileMs = millis();
  }
}

bool lampNodeLinkHandleReport(const char *line) {
  if (!line || strncmp(line, "NODE:LAMP:", 10) != 0) return false;
  const char *p = line + 10;
  const bool wasOnline = sSt.online;
  markRx();
  SD_LOGT("LAMP", "node RX %s", p);

  if (!strncmp(p, "ANNOUNCE:", 9)) {
    p += 9;
    if (strlen(p) >= 17) {
      memcpy(sSt.mac, p, 17);
      sSt.mac[17] = '\0';
      p += 17;
      if (*p == ':') p++;
      const char *colon = strchr(p, ':');
      if (colon) {
        size_t n = (size_t)(colon - p);
        if (n >= sizeof(sSt.firmware)) n = sizeof(sSt.firmware) - 1;
        memcpy(sSt.firmware, p, n);
        sSt.firmware[n] = '\0';
        strncpy(sSt.state, colon + 1, sizeof(sSt.state) - 1);
      }
    }
    if (!wasOnline) {
      SD_LOGI("LAMP", "Lamp Node online FW=%s MAC=%s",
              sSt.firmware[0] ? sSt.firmware : "-",
              sSt.mac[0] ? sSt.mac : "-");
      // AUD-M08 (Round 3): reconcile handshake — new epoch, per-epoch
      // resume block, snapshot query. ANNOUNCE is periodic, so this
      // runs only on the offline -> online transition. STATUS follows
      // as the fallback.
      sReconcileEpoch.noteReconnect();
      sResumeSeqBase = sSeq;
      sSeq += 8;
      sReconcileSession.begin(millis());
      route(sSeq++, "LAMP:RECONCILE");
    }
    route(sSeq++, "LAMP:NODE:OWN:GRANT");
    route(sSeq++, "LAMP:STATUS");
    publishState();
    return true;
  }

  // AUD-M08 (Round 3): the reconcile snapshot for the lamp node.
  if (!strncmp(p, "RECONCILE:SNAPSHOT:", 19)) {
    ShowduinoNodeReconcile::NodeSnapshot snap;
    if (!ShowduinoNodeReconcile::parseSnapshot(p, snap)) {
      SD_LOGW("LAMP", "Reconnect: unparseable snapshot (%s)",
              snap.parseError[0] ? snap.parseError : "?");
      sendToDirector("NODE:RECONCILE:LAMP:SNAPSHOT_UNPARSEABLE");
      return true;
    }
    sReconcileSession.onSnapshot(millis());
    runReconcile(snap, false);
    publishState();
    return true;
  }

  if (!strncmp(p, "STATUS:", 7)) {
    char buf[96];
    strncpy(buf, p + 7, sizeof(buf) - 1);
    buf[sizeof(buf) - 1] = '\0';
    char *save = nullptr;
    char *st = strtok_r(buf, ":", &save);
    char *bri = strtok_r(nullptr, ":", &save);
    char *fx = strtok_r(nullptr, ":", &save);
    char *fault = strtok_r(nullptr, ":", &save);
    char prev[20];
    strncpy(prev, sSt.state, sizeof(prev) - 1);
    prev[sizeof(prev) - 1] = '\0';
    if (st) strncpy(sSt.state, st, sizeof(sSt.state) - 1);
    if (bri && bri[0] == 'B') sSt.brightness = (uint8_t)atoi(bri + 1);
    if (fx && strcmp(fx, "-") != 0) {
      strncpy(sSt.fx, fx, sizeof(sSt.fx) - 1);
      sSt.fxActive = true;
    } else if (fx) {
      sSt.fx[0] = '\0';
      sSt.fxActive = false;
    }
    if (fault && strcmp(fault, "-") != 0 && strcmp(fault, "NONE") != 0) {
      strncpy(sSt.lastError, fault, sizeof(sSt.lastError) - 1);
    } else {
      sSt.lastError[0] = '\0';
    }
    if (st && strcmp(prev, sSt.state) != 0) {
      SD_LOGI("LAMP", "State -> %s", sSt.state);
    }
    publishState();
    return true;
  }

  if (!strncmp(p, "SENSORS:", 8)) {
    char wire[120];
    snprintf(wire, sizeof(wire), "%s%s", SHOWDUINO_WIRE_STATE_NODE_LAMP_SENSOR_PREFIX, p + 8);
    if (showduino_parse_state_node_lamp_sensors(wire, &sSt.sensors)) {
      sSt.sensorsValid = true;
      publishSensors(false);
    }
    return true;
  }

  if (!strncmp(p, "LAMP:ID:", 8) || !strncmp(p, "ID:", 3)) {
    const char *id = strchr(p, ':');
    if (id && id[1]) {
      strncpy(sSt.logicalId, id + 1, sizeof(sSt.logicalId) - 1);
    }
    return true;
  }

  if (!strncmp(p, "LAMP:OWNED:", 11) || !strncmp(p, "OWNED:", 6)) {
    SD_LOGT("LAMP", "%s", p);
    return true;
  }

  if (!strncmp(p, "LAMP:ACCEPTED:", 14) || !strncmp(p, "ACCEPTED:", 9)) {
    sSt.pending = false;
    strncpy(sSt.lastLife, "ACCEPTED", sizeof(sSt.lastLife) - 1);
    sendToDirector(String("LAMP:ACCEPTED:") + String(sSt.pendingSeq));
    publishState();
    return true;
  }

  if (!strncmp(p, "LAMP:STARTED:", 13) || !strncmp(p, "STARTED:", 8)) {
    const char *fx = strchr(p, ':');
    if (fx) fx = strchr(fx + 1, ':');
    if (fx && fx[1]) strncpy(sSt.fx, fx + 1, sizeof(sSt.fx) - 1);
    sSt.fxActive = true;
    strncpy(sSt.lastLife, "STARTED", sizeof(sSt.lastLife) - 1);
    sSt.pending = false;
    SD_LOGI("LAMP", "FX: %s", sSt.fx[0] ? sSt.fx : "-");
    publishState();
    return true;
  }

  if (!strncmp(p, "LAMP:IDLE:", 10) || !strncmp(p, "IDLE:", 5) ||
      !strncmp(p, "LAMP:STOPPED:", 13) || !strncmp(p, "STOPPED:", 8)) {
    sSt.fxActive = false;
    sSt.fx[0] = '\0';
    strncpy(sSt.lastLife, "IDLE", sizeof(sSt.lastLife) - 1);
    sSt.pending = false;
    SD_LOGI("LAMP", "FX stopped");
    publishState();
    return true;
  }

  if (!strncmp(p, "LAMP:EMERGENCY:", 15) || !strncmp(p, "EMERGENCY:", 10)) {
    strncpy(sSt.state, "EMERGENCY", sizeof(sSt.state) - 1);
    sSt.fxActive = false;
    sSt.pending = false;
    SD_LOG_EMERGENCY("LAMP", true);
    publishState();
    return true;
  }

  if (!strncmp(p, "LAMP:FAILED:", 12) || !strncmp(p, "FAILED:", 7)) {
    const char *reason = strrchr(p, ':');
    if (reason && reason[1]) strncpy(sSt.lastError, reason + 1, sizeof(sSt.lastError) - 1);
    sSt.pending = false;
    strncpy(sSt.lastLife, "FAILED", sizeof(sSt.lastLife) - 1);
    SD_LOGW("LAMP", "Failed: %s", sSt.lastError[0] ? sSt.lastError : "-");
    char failLine[64];
    snprintf(failLine, sizeof(failLine), "LAMP:FAILED:%s",
             sSt.lastError[0] ? sSt.lastError : "FAULT");
    sendToDirector(String(failLine));
    publishState();
    return true;
  }

  return true;
}

bool lampNodeLinkHandleCommand(const char *command, char *reply, size_t replyLen) {
  if (!command) return false;
  const bool lampCmd =
      !strncmp(command, "LAMP:", 5) ||
      !strncmp(command, "LAMP:NODE:", 10);
  if (!lampCmd) return false;
  if (reply && replyLen) reply[0] = '\0';

  const bool alwaysOk =
      !strcmp(command, "LAMP:STATUS") ||
      !strcmp(command, "LAMP:NODE:STATUS") ||
      !strcmp(command, "LAMP:OFF") ||
      !strcmp(command, "LAMP:STOP") ||
      !strcmp(command, "LAMP:NODE:STOP") ||
      !strcmp(command, "LAMP:EXTINGUISH") ||
      !strcmp(command, "LAMP:NODE:EXTINGUISH") ||
      (strstr(command, ":EXTINGUISH") != nullptr) ||
      (strstr(command, ":STATUS") != nullptr);
  if (emergencyLocked && !alwaysOk) {
    if (reply && replyLen) strncpy(reply, "REJECTED:LAMP:EMERGENCY_ACTIVE", replyLen - 1);
    return true;
  }
  if (!sSt.online && !alwaysOk) {
    if (reply && replyLen) strncpy(reply, "REJECTED:LAMP:OFFLINE", replyLen - 1);
    return true;
  }

  const uint32_t seq = sSeq++;
  sSt.pending = true;
  sSt.pendingSeq = seq;
  strncpy(sSt.lastLife, "PENDING", sizeof(sSt.lastLife) - 1);
  // AUD-M08 (Round 3): remember the last lamp cue — the P4's lamp
  // expectation at reconcile time. FX records its name + full command;
  // IGNITE records the command with an empty fx (any flame matches —
  // the reconciler only compares fx names when both sides know one);
  // EXTINGUISH / OFF / STOP clear it.
  if (strstr(command, ":EXTINGUISH") != nullptr ||
      !strcmp(command, "LAMP:OFF") || !strcmp(command, "LAMP:STOP") ||
      !strcmp(command, "LAMP:NODE:OFF") || !strcmp(command, "LAMP:NODE:STOP")) {
    sWantLamp = false;
    sWantLampFx[0] = '\0';
    sWantLampCommand[0] = '\0';
  } else if (strstr(command, ":IGNITE") != nullptr) {
    sWantLamp = true;
    sWantLampFx[0] = '\0';
    strncpy(sWantLampCommand, command, sizeof(sWantLampCommand) - 1);
  } else if (const char *fx = strstr(command, ":FX:")) {
    sWantLamp = true;
    const char *name = fx + 4;  // fx name runs to the next ':' or end
    size_t n = strcspn(name, ":");
    if (n >= sizeof(sWantLampFx)) n = sizeof(sWantLampFx) - 1;
    memcpy(sWantLampFx, name, n);
    sWantLampFx[n] = '\0';
    strncpy(sWantLampCommand, command, sizeof(sWantLampCommand) - 1);
  }
  route(seq, command);
  if (reply && replyLen) {
    snprintf(reply, replyLen, "LAMP:PENDING:%lu", (unsigned long)seq);
  }
  return true;
}

void lampNodeLinkOnEmergency(bool active) {
  route(0, active ? "EMERGENCY:STOP" : "EMERGENCY:CLEAR");
  if (active) {
    strncpy(sSt.state, "EMERGENCY", sizeof(sSt.state) - 1);
    sSt.fxActive = false;
    sSt.pending = false;
    // AUD-M08 (Round 3): an active emergency is its own phase.
    sShowPhase = ShowduinoNodeReconcile::ShowPhase::Emergency;
  } else {
    // AUD-M08 (Round 3): conservative Paused after a clear — see
    // audioNodeLinkOnEmergency.
    sShowPhase = ShowduinoNodeReconcile::ShowPhase::Paused;
  }
  publishState();
}

// AUD-M08 (Round 3): show ended — see audioNodeLinkOnShowStopped.
void lampNodeLinkOnShowStopped() {
  sShowPhase = ShowduinoNodeReconcile::ShowPhase::Stopped;
  sLastShowMs = 0;
  sWantLamp = false;
  sWantLampFx[0] = '\0';
  sWantLampCommand[0] = '\0';
}

const LampNodeStatus &lampNodeLinkStatus() { return sSt; }

// Round-2 pause/resume: show-clock broadcast to the lamp node. Uses the
// node's logical id when known, else the bare broadcast form; the node
// accepts both (its SHOW: handling runs before command parsing).
void lampNodeLinkBroadcastShow(const char *kind, uint32_t showMs) {
  if (!kind || !*kind) return;
  // AUD-M08 (Round 3): the show-clock broadcasts are this link's phase
  // + show-time source at reconcile time. Recorded even when the node
  // is offline: the phase is the show's phase, and a node that
  // reconnects later is reconciled against it.
  noteShowClock(kind, showMs);
  if (!sSt.online) return;
  char cmd[96];
  if (sSt.logicalId[0]) {
    snprintf(cmd, sizeof(cmd), "LAMP:NODE:%s:SHOW:%s:%lu", sSt.logicalId, kind,
             (unsigned long)showMs);
  } else {
    snprintf(cmd, sizeof(cmd), "LAMP:SHOW:%s:%lu", kind, (unsigned long)showMs);
  }
  route(sSeq++, cmd);
}

void lampNodeLinkAppendJson(String &json) {
  const uint32_t age = (sSt.lastRxMs && sSt.online) ? (millis() - sSt.lastRxMs) : 0;
  json += "{\n";
  json += "    \"name\": \"Lamp Node\",\n";
  json += "    \"type\": \"LAMP\",\n";
  json += "    \"seen\": ";
  json += sSt.seen ? "true" : "false";
  json += ",\n    \"online\": ";
  json += sSt.online ? "true" : "false";
  json += ",\n    \"pending\": ";
  json += sSt.pending ? "true" : "false";
  json += ",\n    \"routeDropped\": ";
  json += String((unsigned long)sRouteDropped);
  // AUD-M08 (Round 3): last reconcile outcome (Director/Studio diagnostics).
  json += ",\n    \"reconcile\": {\n";
  json += "      \"summary\": \"";
  json += sReconcileSummary;
  json += "\",\n      \"needsOperator\": ";
  json += sReconcileNeedsOperator ? "true" : "false";
  json += "\n    }";
  json += ",\n    \"state\": \"";
  json += sSt.state;
  json += "\",\n    \"fx\": \"";
  json += sSt.fx;
  json += "\",\n    \"fxActive\": ";
  json += sSt.fxActive ? "true" : "false";
  json += ",\n    \"brightness\": ";
  json += String((unsigned)sSt.brightness);
  json += ",\n    \"mac\": \"";
  json += sSt.mac;
  json += "\",\n    \"firmware\": \"";
  json += sSt.firmware;
  json += "\",\n    \"lastLife\": \"";
  json += sSt.lastLife;
  json += "\",\n    \"lastError\": \"";
  json += sSt.lastError;
  json += "\",\n    \"lastContactMs\": ";
  json += String((unsigned long)age);
  json += "\n  }";
}
