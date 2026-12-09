#ifndef SHOWDUINO_PIXEL_DEFAULTS_H
#define SHOWDUINO_PIXEL_DEFAULTS_H
#include <stdint.h>
// Uncommissioned programmable lines start with ten pixels, never zero.
// AUD-M29: the ten is the default for a missing/zero/invalid stored
// count only. An explicitly commissioned count of 1..maximum is
// honoured as-is — the old code floored any stored value below 10 to
// 10, so PIXEL:COUNT:3 lit 10 pixels. A stored value above the maximum
// is invalid and also falls back to the default (or the maximum when
// the maximum itself is below 10).
#define SHOWDUINO_PIXEL_DEFAULT_COUNT 10u
static inline uint16_t showduino_pixel_boot_count(uint16_t stored, uint16_t maximum) {
  if (stored >= 1 && stored <= maximum) return stored;
  return maximum < SHOWDUINO_PIXEL_DEFAULT_COUNT ? maximum : SHOWDUINO_PIXEL_DEFAULT_COUNT;
}
#endif
