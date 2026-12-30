#ifndef SHOWDUINO_S3_ESPNOW_TRANSPORT_H
#define SHOWDUINO_S3_ESPNOW_TRANSPORT_H

#include <Arduino.h>

/* Sender MAC is passed for paired-system identity (Stage 1: observe and
 * warn about unknown senders, never block). May be nullptr on old IDF. */
typedef void (*ShowduinoDeskCommandFn)(const char *command, const uint8_t senderMac[6]);
typedef void (*ShowduinoNodeCommandFn)(const char *nodeType, const char *command, uint32_t sequence, const uint8_t senderMac[6]);

bool espNowTransportBegin();
bool espNowTransportReady();
void espNowTransportSetCommandHandler(ShowduinoDeskCommandFn fn);
void espNowTransportSetNodeHandler(ShowduinoNodeCommandFn fn);
bool espNowTransportSendToDirector(const char *command);
bool espNowTransportSendToAudioNode(const char *command, uint32_t sequence);
bool espNowTransportSendToLampNode(const char *command, uint32_t sequence);
bool espNowTransportSendToPixelNode(const char *id, const char *command, uint32_t sequence);
void espNowTransportSendToAllPixelNodes(const char *command, uint32_t sequence);
bool espNowTransportSendToEmergencyNode(const char *id, const char *command, uint32_t sequence);
void espNowTransportSendToAllEmergencyNodes(const char *command, uint32_t sequence);
bool espNowTransportSendToMosfetNode(const char *id, const char *command, uint32_t sequence);
void espNowTransportSendToAllMosfetNodes(const char *command, uint32_t sequence);
bool espNowTransportHaveDirector();
bool espNowTransportHaveAudioNode();
bool espNowTransportHaveLampNode();
bool espNowTransportHavePixelNode();
bool espNowTransportHaveEmergencyNode();
bool espNowTransportHaveMosfetNode();
uint8_t espNowTransportPixelNodeCount();
uint8_t espNowTransportEmergencyNodeCount();
uint8_t espNowTransportMosfetNodeCount();
void espNowTransportDirectorMac(uint8_t out[6]);
void espNowTransportAudioNodeMac(uint8_t out[6]);
void espNowTransportLampNodeMac(uint8_t out[6]);
uint32_t espNowTransportRxCount();
uint32_t espNowTransportTxCount();
uint32_t espNowTransportRejectedCount();
uint32_t espNowTransportLastDirectorMs();
uint32_t espNowTransportLastAudioNodeMs();
uint32_t espNowTransportLastLampNodeMs();
void espNowTransportPrintMac(const uint8_t *mac);
bool espNowTransportReadStaMac(uint8_t out[6]);

#endif
