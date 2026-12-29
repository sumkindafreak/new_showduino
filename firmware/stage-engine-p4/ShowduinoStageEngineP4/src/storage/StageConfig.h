#ifndef SHOWDUINO_STAGE_CONFIG_H
#define SHOWDUINO_STAGE_CONFIG_H

#include <Arduino.h>
#include "../../../protocol/showduino_pixel_defaults.h"

struct StageSystemConfig {
  uint8_t formatVersion = 1;
  char systemName[32] = "Showduino";
  char lastLoadedProductionId[48] = "";
  char bootBehaviour[16] = "idle";
  bool diagnosticsVerbose = false;
  bool featureEthernet = true;
  bool featureE131Receive = true;
};

struct StageE131Persist {
  uint8_t formatVersion = 1;
  bool enabled = true;
  uint16_t universe = 1;
  bool multicast = true;
  uint16_t sourceTimeoutMs = 2500;
};

struct StagePixelsConfig {
  uint8_t formatVersion = 1;
  bool enabled = true;
  int16_t gpio = 23;
  uint16_t pixelCount = SHOWDUINO_PIXEL_DEFAULT_COUNT;
  char colourOrder[8] = "GRB";
  uint8_t brightnessLimit = 128;
  char defaultState[8] = "off";
};

/* No P4-side Director config: Director settings live on the Director SD
 * card and are written only by the Director. The former P4
 * config/director.json (statusPublishMs) had no consumer and was removed
 * 2026-12-29; an existing file on a bench SD is a harmless orphan. */

void stageConfigBegin();
const StageSystemConfig &stageConfigSystem();
const StageE131Persist &stageConfigE131();
const StagePixelsConfig &stageConfigPixels();
bool stageConfigSaveSystem();
bool stageConfigSaveE131();
bool stageConfigSavePixels();
void stageConfigSetPixelCount(uint16_t count);
void stageConfigSetPixelsEnabled(bool enabled);
void stageConfigSetLastProduction(const char *id);
void stageConfigApplyE131To(bool *enabled, uint16_t *universe);
void stageConfigTakeE131From(bool enabled, uint16_t universe);
bool stageConfigFileHealthy(const char *path, size_t maxBytes);

#endif
