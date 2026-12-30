#ifndef SHOWDUINO_PAIRED_SYSTEM_H
#define SHOWDUINO_PAIRED_SYSTEM_H

/*
 * Paired-system identity — Stage 1 (nodes audit N-03/N-04, Toby decision
 * 2026-12-30).
 *
 * Comms learns which nodes belong to this system. Stage 1 is observe and
 * warn only: an unknown sender is reported plainly to the Director, never
 * blocked. Enforcement is Stage 2, after bench proof, and is deliberately
 * not implemented here.
 *
 * Adoption is deliberate: the operator starts Setup Mode (time-limited,
 * clearly shown, auto-expires), sees the unknown node identify itself
 * where the hardware allows, and taps Adopt. Nothing auto-adopts.
 *
 * Identity is the ESP-NOW sender MAC plus claimed node type. That is
 * identity correctness, not authentication: a MAC can be spoofed, which is
 * exactly why Stage 1 does not pretend to enforce anything.
 *
 * Pure logic, no Arduino dependencies, so host tests cover it.
 */

#include <stdint.h>
#include <string.h>
#include <stdio.h>
#include <stdlib.h>

#define SHOWDUINO_PAIRED_MAX_NODES   24
#define SHOWDUINO_PAIRED_TYPE_MAX    12
#define SHOWDUINO_PAIRED_ID_MAX      20
#define SHOWDUINO_PAIRED_SETUP_MS    120000UL /* 2 minutes, auto-expires */
#define SHOWDUINO_PAIRED_SEEN_MS     30000UL  /* "talking now" window */

typedef struct ShowduinoPairedNode {
  uint8_t used;
  uint8_t adopted;      /* belongs to this system (persisted by Comms) */
  uint8_t seen;         /* heard from since boot */
  uint8_t mac[6];
  char type[SHOWDUINO_PAIRED_TYPE_MAX + 1]; /* AUDIO/LAMP/PIXEL/... */
  char id[SHOWDUINO_PAIRED_ID_MAX + 1];     /* claimed logical id, may be "" */
  uint32_t lastSeenMs;
} ShowduinoPairedNode;

typedef struct ShowduinoPairedRegistry {
  ShowduinoPairedNode nodes[SHOWDUINO_PAIRED_MAX_NODES];
  uint32_t setupUntilMs; /* 0 = Setup Mode off */
} ShowduinoPairedRegistry;

typedef enum ShowduinoPairedVerdict {
  SHOWDUINO_PAIRED_KNOWN = 0,   /* adopted node talking: all good */
  SHOWDUINO_PAIRED_UNKNOWN,     /* unknown sender: warn, do not block */
  SHOWDUINO_PAIRED_NEW_UNKNOWN, /* first time this unknown sender was seen */
  SHOWDUINO_PAIRED_FULL         /* registry full of adopted nodes: warn */
} ShowduinoPairedVerdict;

static inline void showduino_paired_init(ShowduinoPairedRegistry *r) {
  if (r) memset(r, 0, sizeof(*r));
}

static inline int showduino_paired_mac_equal(const uint8_t *a, const uint8_t *b) {
  return a && b && memcmp(a, b, 6) == 0;
}

static inline int showduino_paired_mac_is_zero(const uint8_t *mac) {
  if (!mac) return 1;
  for (int i = 0; i < 6; i++) if (mac[i]) return 0;
  return 1;
}

static inline void showduino_paired_mac_format(const uint8_t *mac, char *out,
                                               size_t outLen) {
  if (!out || !outLen) return;
  if (!mac) { snprintf(out, outLen, "-"); return; }
  snprintf(out, outLen, "%02X:%02X:%02X:%02X:%02X:%02X",
           mac[0], mac[1], mac[2], mac[3], mac[4], mac[5]);
}

static inline int showduino_paired_mac_parse(const char *text, uint8_t mac[6]) {
  if (!text || !mac) return 0;
  unsigned v[6];
  char tail = 0;
  if (sscanf(text, "%02x:%02x:%02x:%02x:%02x:%02x%c",
             &v[0], &v[1], &v[2], &v[3], &v[4], &v[5], &tail) != 6) return 0;
  for (int i = 0; i < 6; i++) {
    if (v[i] > 255u) return 0;
    mac[i] = (uint8_t)v[i];
  }
  return !showduino_paired_mac_is_zero(mac);
}

/* Setup Mode: deliberate, time-limited, auto-expires. */
static inline void showduino_paired_setup_start(ShowduinoPairedRegistry *r,
                                                uint32_t nowMs,
                                                uint32_t durationMs) {
  if (!r) return;
  if (!durationMs) durationMs = SHOWDUINO_PAIRED_SETUP_MS;
  r->setupUntilMs = nowMs + durationMs;
  if (!r->setupUntilMs) r->setupUntilMs = 1; /* keep 0 meaning "off" */
}

static inline void showduino_paired_setup_stop(ShowduinoPairedRegistry *r) {
  if (r) r->setupUntilMs = 0;
}

static inline int showduino_paired_setup_active(ShowduinoPairedRegistry *r,
                                                uint32_t nowMs) {
  if (!r || !r->setupUntilMs) return 0;
  if ((int32_t)(nowMs - r->setupUntilMs) >= 0) {
    r->setupUntilMs = 0; /* auto-expire */
    return 0;
  }
  return 1;
}

static inline uint32_t showduino_paired_setup_remaining_ms(
    ShowduinoPairedRegistry *r, uint32_t nowMs) {
  if (!showduino_paired_setup_active(r, nowMs)) return 0;
  return r->setupUntilMs - nowMs;
}

static inline ShowduinoPairedNode *showduino_paired_find(
    ShowduinoPairedRegistry *r, const char *type, const uint8_t *mac) {
  if (!r || !mac) return NULL;
  for (int i = 0; i < SHOWDUINO_PAIRED_MAX_NODES; i++) {
    ShowduinoPairedNode *n = &r->nodes[i];
    if (!n->used || !showduino_paired_mac_equal(n->mac, mac)) continue;
    if (type && type[0] && strcmp(n->type, type) != 0) continue;
    return n;
  }
  return NULL;
}

static inline ShowduinoPairedNode *showduino_paired_slot(
    ShowduinoPairedRegistry *r) {
  ShowduinoPairedNode *oldestUnknown = NULL;
  for (int i = 0; i < SHOWDUINO_PAIRED_MAX_NODES; i++) {
    ShowduinoPairedNode *n = &r->nodes[i];
    if (!n->used) return n;
    if (!n->adopted &&
        (!oldestUnknown || (int32_t)(n->lastSeenMs - oldestUnknown->lastSeenMs) < 0)) {
      oldestUnknown = n;
    }
  }
  /* Adopted nodes are never evicted; an unknown may replace the stalest
   * unknown so a flood of strangers cannot hide the adopted set. */
  return oldestUnknown;
}

/*
 * Record a sender. Never blocks anything (Stage 1). Returns the verdict so
 * Comms can warn the Director about unknown senders, once per new sender
 * and in the periodic status.
 */
static inline ShowduinoPairedVerdict showduino_paired_note_sender(
    ShowduinoPairedRegistry *r, const char *type, const uint8_t *mac,
    const char *id, uint32_t nowMs, ShowduinoPairedNode **outNode) {
  if (outNode) *outNode = NULL;
  if (!r || showduino_paired_mac_is_zero(mac)) return SHOWDUINO_PAIRED_UNKNOWN;
  ShowduinoPairedNode *n = showduino_paired_find(r, type, mac);
  if (!n) {
    /* Same MAC claiming a different type is a different identity claim:
     * keep both so the change is visible, not silently merged. */
    n = showduino_paired_slot(r);
    if (!n) return SHOWDUINO_PAIRED_FULL;
    memset(n, 0, sizeof(*n));
    n->used = 1;
    memcpy(n->mac, mac, 6);
    if (type) {
      strncpy(n->type, type, SHOWDUINO_PAIRED_TYPE_MAX);
      n->type[SHOWDUINO_PAIRED_TYPE_MAX] = '\0';
    }
    n->seen = 1;
    n->lastSeenMs = nowMs;
    if (id && id[0]) {
      strncpy(n->id, id, SHOWDUINO_PAIRED_ID_MAX);
      n->id[SHOWDUINO_PAIRED_ID_MAX] = '\0';
    }
    if (outNode) *outNode = n;
    return SHOWDUINO_PAIRED_NEW_UNKNOWN;
  }
  const int wasSeen = n->seen;
  n->seen = 1;
  n->lastSeenMs = nowMs;
  if (id && id[0] && strcmp(n->id, id) != 0) {
    strncpy(n->id, id, SHOWDUINO_PAIRED_ID_MAX);
    n->id[SHOWDUINO_PAIRED_ID_MAX] = '\0';
  }
  if (outNode) *outNode = n;
  if (n->adopted) return SHOWDUINO_PAIRED_KNOWN;
  return wasSeen ? SHOWDUINO_PAIRED_UNKNOWN : SHOWDUINO_PAIRED_NEW_UNKNOWN;
}

/* Restore a persisted adopted node at boot (not yet seen). */
static inline int showduino_paired_restore_adopted(
    ShowduinoPairedRegistry *r, const char *type, const uint8_t *mac,
    const char *id) {
  if (!r || showduino_paired_mac_is_zero(mac)) return 0;
  ShowduinoPairedNode *n = showduino_paired_find(r, type, mac);
  if (!n) {
    n = showduino_paired_slot(r);
    if (!n || n->adopted) return 0;
    memset(n, 0, sizeof(*n));
    n->used = 1;
    memcpy(n->mac, mac, 6);
    if (type) {
      strncpy(n->type, type, SHOWDUINO_PAIRED_TYPE_MAX);
      n->type[SHOWDUINO_PAIRED_TYPE_MAX] = '\0';
    }
  }
  n->adopted = 1;
  if (id && id[0]) {
    strncpy(n->id, id, SHOWDUINO_PAIRED_ID_MAX);
    n->id[SHOWDUINO_PAIRED_ID_MAX] = '\0';
  }
  return 1;
}

/*
 * Adopt one node. Only inside Setup Mode: adoption is a deliberate
 * operator act, never a side effect of a node merely talking.
 */
static inline int showduino_paired_adopt(ShowduinoPairedRegistry *r,
                                         const char *type,
                                         const uint8_t *mac,
                                         uint32_t nowMs) {
  if (!showduino_paired_setup_active(r, nowMs)) return 0;
  ShowduinoPairedNode *n = showduino_paired_find(r, type, mac);
  if (!n || !n->seen) return 0;
  n->adopted = 1;
  return 1;
}

/* One-tap adoption of every unknown node currently talking (Setup Mode). */
static inline int showduino_paired_adopt_all_seen(ShowduinoPairedRegistry *r,
                                                  uint32_t nowMs) {
  if (!showduino_paired_setup_active(r, nowMs)) return 0;
  int count = 0;
  for (int i = 0; i < SHOWDUINO_PAIRED_MAX_NODES; i++) {
    ShowduinoPairedNode *n = &r->nodes[i];
    if (n->used && n->seen && !n->adopted &&
        (uint32_t)(nowMs - n->lastSeenMs) <= SHOWDUINO_PAIRED_SEEN_MS) {
      n->adopted = 1;
      count++;
    }
  }
  return count;
}

static inline int showduino_paired_adopted_count(const ShowduinoPairedRegistry *r) {
  int count = 0;
  if (!r) return 0;
  for (int i = 0; i < SHOWDUINO_PAIRED_MAX_NODES; i++) {
    if (r->nodes[i].used && r->nodes[i].adopted) count++;
  }
  return count;
}

/* Unknown senders heard from inside the "talking now" window. */
static inline int showduino_paired_unknown_active_count(
    const ShowduinoPairedRegistry *r, uint32_t nowMs) {
  int count = 0;
  if (!r) return 0;
  for (int i = 0; i < SHOWDUINO_PAIRED_MAX_NODES; i++) {
    const ShowduinoPairedNode *n = &r->nodes[i];
    if (n->used && n->seen && !n->adopted &&
        (uint32_t)(nowMs - n->lastSeenMs) <= SHOWDUINO_PAIRED_SEEN_MS) {
      count++;
    }
  }
  return count;
}

/* First currently-talking unknown, for the plain-English warning. */
static inline const ShowduinoPairedNode *showduino_paired_first_unknown(
    const ShowduinoPairedRegistry *r, uint32_t nowMs) {
  if (!r) return NULL;
  for (int i = 0; i < SHOWDUINO_PAIRED_MAX_NODES; i++) {
    const ShowduinoPairedNode *n = &r->nodes[i];
    if (n->used && n->seen && !n->adopted &&
        (uint32_t)(nowMs - n->lastSeenMs) <= SHOWDUINO_PAIRED_SEEN_MS) {
      return n;
    }
  }
  return NULL;
}

#endif /* SHOWDUINO_PAIRED_SYSTEM_H */
