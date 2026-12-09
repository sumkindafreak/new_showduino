#ifndef SHOWDUINO_PIXEL_NODE_LINK_H
#define SHOWDUINO_PIXEL_NODE_LINK_H

#include <Arduino.h>
#include "../../../protocol/showduino_pixel_node.h"
#include "../../../protocol/showduino_node_reconcile.h"

struct PixelNodeStatus {
  bool used = false;
  bool seen = false;
  bool online = false;
  bool initialised = false;
  bool pending = false;
  uint8_t segments = 0;
  uint16_t pixelCount = 0;
  uint8_t brightness = 255; // AUD-M33: persistent global brightness from
                            // the node's keepalive STATUS (B<0-255>);
                            // 255 until a node reports otherwise.
  uint32_t lastSeq = 0;
  uint32_t pendingSeq = 0;
  uint32_t lastRxMs = 0;
  uint32_t receiptFailures = 0;
  char id[SHOWDUINO_PIXEL_ID_MAX + 1] = "";
  char name[SHOWDUINO_PIXEL_NAME_MAX + 1] = "";
  char mac[18] = "";
  char firmware[12] = "";
  char state[20] = "OFFLINE";
  char lastLife[16] = "";
  char lastError[24] = "";
  // AUD-M08 (Round 3): per-node reconcile state. The epoch turns on
  // every reconnect (pre-outage seqs are dead); the session waits for
  // the snapshot; the resume-seq block (8 seqs) is allocated once per
  // epoch; wantPixel* is the last theatrical command this link
  // dispatched for the node (the P4's pixel expectation).
  ShowduinoNodeReconcile::NodeSeqEpoch reconcileEpoch;
  ShowduinoNodeReconcile::ReconcileSession reconcileSession;
  uint32_t reconcileResumeBase = 0;
  char wantPixelCommand[96] = "";
  bool wantPixel = false;
  ShowduinoNodeReconcile::NodeSnapshot lastSnapshot;
  bool haveLastSnapshot = false;
  char reconcileSummary[192] = "";
  uint32_t reconcileMs = 0;
  bool reconcileNeedsOperator = false;
};

void pixelNodeLinkBegin();
void pixelNodeLinkLoop();
bool pixelNodeLinkHandleReport(const char *line);
bool pixelNodeLinkHandleCommand(const char *command, char *reply, size_t replyLen);
void pixelNodeLinkOnEmergency(bool active);
// AUD-M08 (Round 3): show ended (SHOW:STOP / finish / controlled stop /
// load/unload) — see audioNodeLinkOnShowStopped.
void pixelNodeLinkOnShowStopped();
// Round-2 pause/resume: broadcast a show-clock command (kind "CLOCK",
// "PAUSE" or "RESUME", show time in ms) to every known pixel node as
// PIXEL:SHOW:<kind>:<showMs>. No receipt is tracked: the commands are
// idempotent, and a lost one is corrected by the next periodic CLOCK.
void pixelNodeLinkBroadcastShow(const char *kind, uint32_t showMs);
void pixelNodeLinkPublishToDirector();
uint8_t pixelNodeLinkOnlineCount();
uint8_t pixelNodeLinkSeenCount();
const PixelNodeStatus *pixelNodeLinkFind(const char *id);
const PixelNodeStatus *pixelNodeLinkSlot(uint8_t i);
void pixelNodeLinkAppendJsonArray(String &json);
void pixelNodeLinkAppendDevicesJson(String &json, bool &first);

#endif
