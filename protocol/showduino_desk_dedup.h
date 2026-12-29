#ifndef SHOWDUINO_DESK_DEDUP_H
#define SHOWDUINO_DESK_DEDUP_H

#include <stdint.h>
#include <stdbool.h>
#include <string.h>
#include "showduino_desk_packet.h"

#ifdef __cplusplus
extern "C" {
#endif

/*
 * Desk-packet duplicate suppression (Director <-> Comms ESP-NOW).
 *
 * The only legitimate same-sequence resend is the sender's bounded retry,
 * which retransmits the byte-identical packet. A packet is therefore a
 * duplicate only when sender MAC, sequence, sentMillis AND command all
 * match the last accepted packet, inside a short window. Reboot sequence
 * resets (sentMillis differs), sequence wrap (window expired) and sender
 * bugs (same sequence, different command) are accepted, never silently
 * dropped. Application-level resends with a new sequence are not deduped.
 *
 * This is mis-pairing/accident protection, not authentication: ESP-NOW
 * here is unencrypted and MAC addresses can be spoofed.
 */
#define SHOWDUINO_DESK_DEDUP_WINDOW_MS 5000u

typedef struct ShowduinoDeskDedup {
  uint8_t mac[6];
  uint16_t sequence;
  uint32_t sentMillis;
  char command[SHOWDUINO_DESK_COMMAND_MAX];
  uint32_t seenMs;
  bool valid;
} ShowduinoDeskDedup;

static inline void showduino_desk_dedup_init(ShowduinoDeskDedup *s) {
  if (s) memset(s, 0, sizeof(*s));
}

/* Returns true when the packet is an exact duplicate and must be dropped.
 * On accept, records the packet as the new last-seen entry. */
static inline bool showduino_desk_is_duplicate(ShowduinoDeskDedup *s,
                                               const uint8_t mac[6],
                                               const ShowduinoDeskPacket *p,
                                               uint32_t nowMs) {
  if (!s || !mac || !p) return false;
  if (s->valid && memcmp(s->mac, mac, 6) == 0 &&
      s->sequence == p->sequence && s->sentMillis == p->sentMillis &&
      strncmp(s->command, p->command, SHOWDUINO_DESK_COMMAND_MAX) == 0 &&
      (uint32_t)(nowMs - s->seenMs) <= SHOWDUINO_DESK_DEDUP_WINDOW_MS) {
    return true;
  }
  memcpy(s->mac, mac, 6);
  s->sequence = p->sequence;
  s->sentMillis = p->sentMillis;
  memcpy(s->command, p->command, SHOWDUINO_DESK_COMMAND_MAX);
  s->command[SHOWDUINO_DESK_COMMAND_MAX - 1] = '\0';
  s->seenMs = nowMs;
  s->valid = true;
  return false;
}

#ifdef __cplusplus
} /* extern "C" */
#endif

#endif /* SHOWDUINO_DESK_DEDUP_H */
