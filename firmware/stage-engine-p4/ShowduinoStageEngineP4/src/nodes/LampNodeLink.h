#ifndef SHOWDUINO_LAMP_NODE_LINK_H
#define SHOWDUINO_LAMP_NODE_LINK_H

#include <Arduino.h>
#include "../../../protocol/showduino_lamp_node.h"
#include "../../../protocol/showduino_state_wire.h"

struct LampNodeStatus {
  bool seen = false;
  bool online = false;
  bool pending = false;
  bool fxActive = false;
  bool sensorsValid = false;
  uint8_t brightness = 100;
  uint32_t lastSeq = 0;
  uint32_t pendingSeq = 0;
  uint32_t lastRxMs = 0;
  char mac[18] = "";
  char firmware[12] = "";
  char state[20] = "OFFLINE";
  char fx[24] = "-";
  char lastLife[16] = "";
  char lastError[24] = "";
  char logicalId[16] = "";
  ShowduinoLampSensorWire sensors{};
};

void lampNodeLinkBegin();
void lampNodeLinkLoop();
bool lampNodeLinkHandleReport(const char *line);
bool lampNodeLinkHandleCommand(const char *command, char *reply, size_t replyLen);
void lampNodeLinkOnEmergency(bool active);
// AUD-M08 (Round 3): show ended (SHOW:STOP / finish / controlled stop /
// load/unload) — see audioNodeLinkOnShowStopped.
void lampNodeLinkOnShowStopped();
// Round-2 pause/resume: broadcast a show-clock command (kind "CLOCK",
// "PAUSE" or "RESUME", show time in ms) to the lamp node as
// LAMP[:NODE:<id>]:SHOW:<kind>:<showMs>. Idempotent, no receipt tracked.
void lampNodeLinkBroadcastShow(const char *kind, uint32_t showMs);
void lampNodeLinkPublishToDirector();
const LampNodeStatus &lampNodeLinkStatus();
void lampNodeLinkAppendJson(String &json);

#endif
