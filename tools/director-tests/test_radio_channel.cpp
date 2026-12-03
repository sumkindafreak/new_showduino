#include "showduino_radio.h"

#ifdef SHOWDUINO_CHAMBER_BENCH
static_assert(SHOWDUINO_ESPNOW_CHANNEL == 11, "Chamber bench uses channel 11");
#else
static_assert(SHOWDUINO_ESPNOW_CHANNEL == 1, "Standard build retains channel 1");
#endif
static_assert(SHOWDUINO_RADIO_HOME_CHANNEL == SHOWDUINO_ESPNOW_CHANNEL,
              "Fixed and follow-radio startup use the same channel");

int main() {}
