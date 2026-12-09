#ifndef SHOWDUINO_MOSFET_NODE_LINK_H
#define SHOWDUINO_MOSFET_NODE_LINK_H

#include <Arduino.h>
#include "../../../protocol/showduino_mosfet_node.h"
#include "../../../protocol/showduino_node_reconcile.h"

struct MosfetNodeStatus {
  bool used = false;
  bool seen = false;
  bool online = false;
  bool owned = false;
  bool haveLevels = false;
  bool emergency = false;
  uint8_t levels[SHOWDUINO_MOSFET_OUT_COUNT] = {0, 0, 0, 0};
  uint32_t lastSeq = 0;
  uint32_t lastRxMs = 0;
  char id[SHOWDUINO_MOSFET_ID_MAX + 1] = "";
  char name[SHOWDUINO_MOSFET_NAME_MAX + 1] = "";
  char outNames[SHOWDUINO_MOSFET_OUT_COUNT][SHOWDUINO_MOSFET_OUT_NAME_MAX + 1] = {
      "OUT1", "OUT2", "OUT3", "OUT4"};
  char mac[18] = "";
  char firmware[12] = "";
  char state[20] = "OFFLINE";
  char capabilities[64] = "";
  char lastError[24] = "";
  // AUD-M08 (Round 3): per-node reconcile state. wantLevels* is the
  // P4's safety expectation (last LEVEL / PULSE / ON / OFF per
  // channel): used ONLY to tell a wanted ON channel (keep) from a
  // stale one (stop) — never re-issued. wantUntilMs is the earliest
  // pulse deadline in show time (0 = indefinite / no clock yet).
  // FADE commands are deliberately not tracked (see MosfetNodeLink.cpp).
  ShowduinoNodeReconcile::NodeSeqEpoch reconcileEpoch;
  ShowduinoNodeReconcile::ReconcileSession reconcileSession;
  uint32_t reconcileResumeBase = 0;
  uint8_t wantLevels[SHOWDUINO_MOSFET_OUT_COUNT] = {0, 0, 0, 0};
  uint32_t wantUntilMs = 0;
  bool wantMosfet = false;
  ShowduinoNodeReconcile::NodeSnapshot lastSnapshot;
  bool haveLastSnapshot = false;
  char reconcileSummary[192] = "";
  uint32_t reconcileMs = 0;
  bool reconcileNeedsOperator = false;
};

void mosfetNodeLinkBegin();
void mosfetNodeLinkLoop();
bool mosfetNodeLinkHandleReport(const char *line);
bool mosfetNodeLinkHandleCommand(const char *command, char *reply, size_t replyLen);
void mosfetNodeLinkOnEmergency(bool active);
// AUD-M08 (Round 3): show ended (SHOW:STOP / finish / controlled stop /
// load/unload) — see audioNodeLinkOnShowStopped.
void mosfetNodeLinkOnShowStopped();
// Round-2 pause/resume: broadcast a show-clock command (kind "CLOCK",
// "PAUSE" or "RESUME", show time in ms) to every known MOSFET node as
// MOSFET:SHOW:<kind>:<showMs>. Idempotent, no receipt tracked.
void mosfetNodeLinkBroadcastShow(const char *kind, uint32_t showMs);
void mosfetNodeLinkAllOff(const char *reason);
void mosfetNodeLinkPublishToDirector();
uint8_t mosfetNodeLinkOnlineCount();
uint8_t mosfetNodeLinkSeenCount();
const MosfetNodeStatus *mosfetNodeLinkFind(const char *id);
const MosfetNodeStatus *mosfetNodeLinkSlot(uint8_t i);
void mosfetNodeLinkAppendJsonArray(String &json);
void mosfetNodeLinkAppendDevicesJson(String &json, bool &first);

#endif
