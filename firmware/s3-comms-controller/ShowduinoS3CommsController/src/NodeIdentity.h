#ifndef SHOWDUINO_COMMS_NODE_IDENTITY_H
#define SHOWDUINO_COMMS_NODE_IDENTITY_H

#include <Arduino.h>
#include "../../../protocol/showduino_paired_system.h"

/*
 * Paired-system identity, Stage 1 (observe + warn, never block).
 * Comms owns the adopted-node registry and persists it in NVS.
 * See protocol/showduino_paired_system.h for the rules.
 */

void nodeIdentityBegin();

/* Record a node sender. Returns verdict; nodeOut may be nullptr. */
ShowduinoPairedVerdict nodeIdentityNoteSender(const char *type,
                                              const uint8_t mac[6],
                                              const char *id,
                                              ShowduinoPairedNode **nodeOut);

bool nodeIdentitySetupActive();
uint32_t nodeIdentitySetupRemainingMs();
void nodeIdentitySetupStart();
void nodeIdentitySetupStop();

/* Adoption only inside Setup Mode; persists on success. */
bool nodeIdentityAdopt(const char *type, const uint8_t mac[6]);
int nodeIdentityAdoptAllSeen();

int nodeIdentityAdoptedCount();
int nodeIdentityUnknownActiveCount();
const ShowduinoPairedNode *nodeIdentityFirstUnknown();
const ShowduinoPairedRegistry *nodeIdentityRegistry();

/*
 * Director-facing status lines (plain, parseable, no placeholders):
 *   PAIR:STATUS:SETUP=<0|1>:REMAIN=<sec>:ADOPTED=<n>:UNKNOWN=<n>
 *   PAIR:NODE:<TYPE>:<MAC>:<ID|->:<ADOPTED|UNKNOWN>:<SEEN|UNSEEN>
 *   PAIR:UNKNOWN:<TYPE>:<MAC>:<ID|->
 */
void nodeIdentityFormatStatus(char *out, size_t outLen);
void nodeIdentityFormatNode(const ShowduinoPairedNode *node, char *out,
                            size_t outLen);

#endif
