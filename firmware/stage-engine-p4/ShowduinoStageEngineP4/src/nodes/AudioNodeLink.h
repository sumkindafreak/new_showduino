#ifndef SHOWDUINO_AUDIO_NODE_LINK_H
#define SHOWDUINO_AUDIO_NODE_LINK_H

#include <Arduino.h>
#include "../../../protocol/showduino_audio_node.h"

struct AudioNodeStatus {
  bool seen = false;
  bool online = false;
  bool pending = false;
  bool executionReady = false;
  uint32_t executionReceiptFailures = 0;
  uint8_t volume = 80;
  uint32_t lastSeq = 0;
  uint32_t pendingSeq = 0;
  uint32_t lastRxMs = 0;
  uint32_t inventoryRevision = 0;
  uint16_t inventoryTotal = 0;
  uint16_t inventoryPage = 0;
  char mac[18] = "";
  char firmware[12] = "";
  char state[16] = "OFFLINE";
  char asset[64] = "";
  char lastLife[16] = "";
  char lastError[24] = "";
  char capabilities[160] = SHOWDUINO_AUDIO_CAPS;
  char codec[12] = "ES8388";
  char storage[16] = "UNKNOWN";
  char output[12] = "SPEAKER";
  char inventory[SHOWDUINO_AUDIO_INV_PER_PAGE][SHOWDUINO_AUDIO_REL_MAX + 1] = {};
  // AUD-H02: deploy-time audio validation cache. inventory[] holds only
  // the most recently polled page; inventoryKnown accumulates every page
  // seen so a load/start check can answer "is this file on the node?"
  // without waiting for a fresh poll. inventoryKnownPage records which
  // page each entry came from, so a re-polled page drops files deleted
  // from the node SD. inventoryScanComplete is true once every page of
  // the node's current total has been seen.
  char inventoryKnown[SHOWDUINO_AUDIO_INV_MAX][SHOWDUINO_AUDIO_REL_MAX + 1] = {};
  uint16_t inventoryKnownPage[SHOWDUINO_AUDIO_INV_MAX] = {};
  uint16_t inventoryKnownCount = 0;
  bool inventoryScanComplete = false;
  /* GPIO22 NeoPixel line on the same physical Audio Node (not a second peer). */
  bool pixelCapable = false;
  bool pixelReady = false;
  bool pixelEmergency = false;
  uint8_t pixelPin = 22;
  uint16_t pixelConfigured = 0;
  uint16_t pixelCount = 0;
  uint16_t pixelMax = 512;
  uint8_t pixelBrightness = 255;
  char pixelCaps[96] = "";
  bool soundReady = false;
  bool soundArmed = false;
  bool soundCalibrated = false;
  bool soundEnabled = false;
  uint8_t soundLevel = 0;
  uint8_t soundPeak = 0;
  uint8_t soundFloor = 0;
  uint8_t soundThreshold = 0;
  uint16_t soundCooldown = 0;
  uint32_t soundLastId = 0;
  uint32_t soundLastMs = 0;
  char soundReadyTok[6] = "OFF";
  char soundLastType[12] = "NONE";
  char logicalInput[32] = "";
  char logicalSubtype[12] = "";
};

void audioNodeLinkBegin();
void audioNodeLinkLoop();
bool audioNodeLinkHandleReport(const char *line);
bool audioNodeLinkHandleCommand(const char *command, char *reply, size_t replyLen);
// AUD-H02: true when rel is in the accumulated inventory cache. The
// comparison ignores a leading '/' on either side; the compiler's
// clip file (effects/door.wav) and the node's inventory names share
// the same relative form.
bool audioNodeLinkInventoryKnown(const char *rel);
void audioNodeLinkOnEmergency(bool active);
void audioNodeLinkOnShowStopped();
void audioNodeLinkPublishToDirector();
const AudioNodeStatus &audioNodeLinkStatus();
void audioNodeLinkAppendJson(String &json);

#endif
