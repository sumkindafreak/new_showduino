#ifndef SHOWDUINO_SHOW_PIXELS_H
#define SHOWDUINO_SHOW_PIXELS_H

#include <Arduino.h>
#include <algorithm>
#include "../BoardConfig.h"
#include "../../../protocol/showduino_pixel_fx.h"

/* Arduino's legacy min/max macros do not expand for explicit template calls
 * such as min<uint32_t>(). Make the standard templates visible as well. */
using std::min;
using std::max;

#if SHOWDUINO_SHOW_PIXEL_ENABLED

bool showPixelsBegin();
void showPixelsApplyPersisted();
void showPixelsService();
// AUD-H24: freeze the P4-local show-pixel effects on the show clock. While
// paused, showPixelsService() keeps the last frame on the strip and does
// not advance any segment; on resume every segment's startedMs/lastStepMs
// is shifted by the paused duration, so fades, pulses and chases continue
// from the frozen point instead of jumping ahead. Remote pixel nodes run
// on their own wall clocks and are NOT frozen by this — see ShowRuntimeOwner
// scene reconstruction for what the P4 can and cannot do about them.
void showPixelsOnShowPaused(uint32_t nowMs);
void showPixelsOnShowResumed(uint32_t nowMs);
void showPixelsOnEmergency(bool active);
void showPixelsBlackout();
bool showPixelsReady();
bool showPixelsEmergencyOverride();
uint16_t showPixelsCount();
uint16_t showPixelsConfiguredCount();
uint16_t showPixelsMax();
uint8_t showPixelsGlobalBrightness();
void showPixelsPrintStatus();
bool showPixelsHandleCommand(const char *command, char *reply, size_t replyLen);

#else

inline bool showPixelsBegin() { return false; }
inline void showPixelsApplyPersisted() {}
inline void showPixelsService() {}
inline void showPixelsOnShowPaused(uint32_t) {}
inline void showPixelsOnShowResumed(uint32_t) {}
inline void showPixelsOnEmergency(bool) {}
inline void showPixelsBlackout() {}
inline bool showPixelsReady() { return false; }
inline bool showPixelsEmergencyOverride() { return false; }
inline uint16_t showPixelsCount() { return 0; }
inline uint16_t showPixelsConfiguredCount() { return 0; }
inline uint16_t showPixelsMax() { return 0; }
inline uint8_t showPixelsGlobalBrightness() { return 0; }
inline void showPixelsPrintStatus() {}
inline bool showPixelsHandleCommand(const char *, char *, size_t) { return false; }

#endif

#endif /* SHOWDUINO_SHOW_PIXELS_H */
