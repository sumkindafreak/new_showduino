#ifndef SHOWDUINO_RADIO_H
#define SHOWDUINO_RADIO_H

/*
 * Deterministic Showduino radio policy.
 *
 * Comms S3 is the channel authority.
 *   STA associated  → operating channel = venue AP channel
 *   STA idle        → operating channel = SHOWDUINO_RADIO_HOME_CHANNEL
 * SoftAP and ESP-NOW always follow the operating channel.
 * Specialist nodes and the Director never pick a conflicting channel
 * independently; they follow the Showduino SoftAP SSID when unlinked.
 *
 * Do not deinitialise ESP-NOW, delete established peers, or restart
 * SoftAP merely because STA associated or a node joined.
 */

#define SHOWDUINO_RADIO_CHANNEL_MIN 1
#define SHOWDUINO_RADIO_CHANNEL_MAX 13

#ifndef SHOWDUINO_ESPNOW_CHANNEL
#ifdef SHOWDUINO_CHAMBER_BENCH
#define SHOWDUINO_ESPNOW_CHANNEL 11
#else
#define SHOWDUINO_ESPNOW_CHANNEL 1
#endif
#endif

#ifndef SHOWDUINO_RADIO_HOME_CHANNEL
#define SHOWDUINO_RADIO_HOME_CHANNEL SHOWDUINO_ESPNOW_CHANNEL
#endif

#if SHOWDUINO_ESPNOW_CHANNEL < SHOWDUINO_RADIO_CHANNEL_MIN || SHOWDUINO_ESPNOW_CHANNEL > SHOWDUINO_RADIO_CHANNEL_MAX
#error "Showduino ESP-NOW channel must be between 1 and 13"
#endif
#if SHOWDUINO_RADIO_HOME_CHANNEL != SHOWDUINO_ESPNOW_CHANNEL
#error "Showduino radio home and ESP-NOW channels must agree"
#endif

#define SHOWDUINO_RADIO_AP_SSID "Showduino"
#define SHOWDUINO_RADIO_FOLLOW_BOOT_MS 3500UL
#define SHOWDUINO_RADIO_FOLLOW_RETRY_MIN_MS 5000UL
#define SHOWDUINO_RADIO_FOLLOW_RETRY_MAX_MS 20000UL
#define SHOWDUINO_RADIO_LINK_FRESH_MS 8000UL

#endif /* SHOWDUINO_RADIO_H */
