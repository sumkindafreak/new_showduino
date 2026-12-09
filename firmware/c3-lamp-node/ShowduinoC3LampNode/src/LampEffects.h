#ifndef SHOWDUINO_LAMP_EFFECTS_H
#define SHOWDUINO_LAMP_EFFECTS_H

#include <Arduino.h>
#include <Adafruit_NeoPixel.h>
#include "../../../protocol/showduino_lamp_node.h"

void lampEffectsReset(ShowduinoLampFx fx);
void lampEffectsTick(Adafruit_NeoPixel &strip, ShowduinoLampFx fx,
                     uint8_t bri0to100, uint8_t speed, uint8_t intensity,
                     uint8_t solidR, uint8_t solidG, uint8_t solidB,
                     uint32_t nowMs);
// Round-3 (AUD-H24): re-base the wall-clock step timers on SHOW:RESUME.
// The per-tick phase state (windPhase, breathe, dimmer, glow, hue,
// fade, pulse) never advances while paused — lampEngineService returns
// early — but the timed effects gate on `now - last*`, so without this
// every gated step (gas leak, headlamp move, sputter, blink, strobe,
// random flicker, fault) would fire immediately on resume, one step
// early. Timers set before the pause shift by the paused duration;
// timers set during the pause (an effect reconfigured mid-pause)
// re-anchor at the resume; a zero timer (never fired) stays zero.
void lampEffectsOnShowResumed(uint32_t pausedMs, uint32_t pausedSinceMs,
                              uint32_t nowMs);

#endif
