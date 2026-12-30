#include "ProtocolBridge.h"
#include "CommsUart.h"
#include "EspNowTransport.h"
#include "NodeIdentity.h"
#include "web/CommsWebTunnel.h"
#include "../BoardConfig.h"
#include "../../../protocol/showduino_state_wire.h"
#include "../../../protocol/showduino_gateway_wire.h"
#include "../../../protocol/showduino_show_runtime.h"
#include "../../../protocol/showduino_legacy_strings.h"
#include "../../../protocol/showduino_log.h"
#include "../../../protocol/showduino_pixel_node.h"
#include "../../../protocol/showduino_emergency_node.h"
#include "../../../protocol/showduino_mosfet_node.h"

#include <stdlib.h>
#include <string.h>

static bool sEmergencyActive = false;
static bool sEmergencyWasActive = false;
/* N-01: boot state is UNKNOWN, not clear. Until the P4 tells us (snapshot
 * STATE line), Comms must not fan out a clear or report "not emergency"
 * as fact. Last known state is retained across P4 link loss. */
static bool sEmergencyKnown = false;
static uint32_t sEmergencyRefanoutMs = 0;
static uint32_t sSnapshotRequestMs = 0;
static bool sShowRunning = false;
static bool sMaintenance = false;

static bool sPingPending = false;
static bool sLastPingOk = false;
static uint32_t sPingDeadline = 0;

static bool sHadDirector = false;
static bool sHadP4 = false;
static bool sHadAudio = false;
static bool sHadLamp = false;
static bool sHadPixel = false;
static bool sHadEmergency = false;
static bool sHadMosfet = false;
static uint32_t sLastAudioSeenMs = 0;
static uint32_t sLastLampSeenMs = 0;
static uint32_t sLastPixelSeenMs = 0;
static uint32_t sLastEmergencySeenMs = 0;
static uint32_t sLastMosfetSeenMs = 0;
static char sLastAudioAnnounce[96] = "";
static char sLastLampAnnounce[96] = "";
static char sLastPixelAnnounce[96] = "";
static char sLastEmergencyAnnounce[96] = "";
static char sLastMosfetAnnounce[96] = "";

static bool isLocalDiag(const char *line) {
  return line && (!strcmp(line, "DIAG:PING") || !strcmp(line, "DIAG:PONG"));
}

static bool isQuietDeskCmd(const char *command) {
  if (!command) return true;
  if (!strcmp(command, "HEARTBEAT") || !strcmp(command, "OK:HEARTBEAT") ||
      !strcmp(command, "HELLO") || !strcmp(command, "DIAG:PING") ||
      !strcmp(command, "DIAG:PONG")) {
    return true;
  }
  if (!strncmp(command, "TIME:", 5) && strcmp(command, "TIME:REQUEST") != 0) return true;
  if (!strncmp(command, "STATE:GATEWAY:", 14)) return true;
  if (!strncmp(command, "STATE:UPDATE:", 13)) return true;
  if (!strncmp(command, "STATE:", 6) || !strncmp(command, "SNAPSHOT:", 9)) return true;
  return false;
}

static bool isRoutineNodeCmd(const char *command) {
  if (!command) return true;
  if (!strncmp(command, "ANNOUNCE:", 9)) return true;
  if (!strncmp(command, "SOUND:STATUS", 12)) return true;
  if (!strncmp(command, "AUDIO:OWNED:", 12)) return true;
  if (!strncmp(command, "AUDIO:OWNER:", 12)) return true;
  if (!strncmp(command, "AUDIO:CAPS:", 11)) return true;
  if (!strncmp(command, "AUDIO:META:", 11)) return true;
  if (!strncmp(command, "AUDIO:INVENTORY:", 16)) return true;
  if (!strncmp(command, "LAMP:OWNED:", 11)) return true;
  if (!strncmp(command, "PIXEL:OWNED:", 12)) return true;
  if (!strncmp(command, "OWNED:", 6)) return true;
  if (!strncmp(command, "STATUS:", 7)) return true;
  return false;
}

static void parseAnnounceMeta(const char *command, char *mac, size_t macLen,
                              char *fw, size_t fwLen) {
  if (mac && macLen) {
    strncpy(mac, "-", macLen - 1);
    mac[macLen - 1] = '\0';
  }
  if (fw && fwLen) {
    strncpy(fw, "-", fwLen - 1);
    fw[fwLen - 1] = '\0';
  }
  if (!command || strncmp(command, "ANNOUNCE:", 9) != 0) return;
  const char *p = command + 9;
  if (strlen(p) >= 17 && mac && macLen > 17) {
    memcpy(mac, p, 17);
    mac[17] = '\0';
    p += 17;
    if (*p == ':') p++;
    const char *colon = strchr(p, ':');
    size_t n = colon ? (size_t)(colon - p) : strlen(p);
    if (fw && fwLen) {
      if (n >= fwLen) n = fwLen - 1;
      memcpy(fw, p, n);
      fw[n] = '\0';
    }
  }
}

static void noteAudioDiscovery(const char *command) {
  if (!command || strncmp(command, "ANNOUNCE:", 9) != 0) return;
  if (!showduino_log_changed(sLastAudioAnnounce, sizeof(sLastAudioAnnounce), command)) {
    return;
  }
  char mac[24];
  char fw[16];
  parseAnnounceMeta(command, mac, sizeof(mac), fw, sizeof(fw));
  SD_LOGI("COMMS", "Audio Node discovered");
  SD_LOGI("COMMS", "  FW: %s", fw);
  SD_LOGI("COMMS", "  MAC: %s", mac);
}

static void noteLampDiscovery(const char *command) {
  if (!command || strncmp(command, "ANNOUNCE:", 9) != 0) return;
  if (!showduino_log_changed(sLastLampAnnounce, sizeof(sLastLampAnnounce), command)) {
    return;
  }
  char mac[24];
  char fw[16];
  parseAnnounceMeta(command, mac, sizeof(mac), fw, sizeof(fw));
  SD_LOGI("COMMS", "Lamp Node discovered");
  SD_LOGI("COMMS", "  FW: %s", fw);
  SD_LOGI("COMMS", "  MAC: %s", mac);
}

static void noteEmergencyDiscovery(const char *command) {
  if (!command || strncmp(command, "ANNOUNCE:", 9) != 0) return;
  if (!showduino_log_changed(sLastEmergencyAnnounce, sizeof(sLastEmergencyAnnounce), command)) {
    return;
  }
  ShowduinoEmergencyAnnounce an{};
  if (showduino_emergency_parse_announce(command, &an)) {
    SD_LOGI("COMMS", "EMERGENCY NODE ONLINE %s %s",
            an.id[0] ? an.id : "-",
            an.name[0] ? an.name : "-");
    SD_LOGI("COMMS", "  FW: %s", an.firmware[0] ? an.firmware : "-");
  }
}

static void notePixelDiscovery(const char *command) {
  if (!command || strncmp(command, "ANNOUNCE:", 9) != 0) return;
  if (!showduino_log_changed(sLastPixelAnnounce, sizeof(sLastPixelAnnounce), command)) {
    return;
  }
  ShowduinoPixelAnnounce an{};
  if (showduino_pixel_parse_announce(command, &an)) {
    SD_LOGI("COMMS", "Pixel Node discovered ID=%s", an.id[0] ? an.id : "-");
    SD_LOGI("COMMS", "  FW: %s", an.firmware[0] ? an.firmware : "-");
    SD_LOGI("COMMS", "  MAC: %s", an.mac[0] ? an.mac : "-");
  }
}

static void noteMosfetDiscovery(const char *command) {
  if (!command || strncmp(command, "ANNOUNCE:", 9) != 0) return;
  if (!showduino_log_changed(sLastMosfetAnnounce, sizeof(sLastMosfetAnnounce), command)) {
    return;
  }
  ShowduinoMosfetAnnounce an{};
  if (showduino_mosfet_parse_announce(command, &an)) {
    SD_LOGI("COMMS", "MOSFET Node discovered ID=%s", an.id[0] ? an.id : "-");
    SD_LOGI("COMMS", "  FW: %s", an.firmware[0] ? an.firmware : "-");
    SD_LOGI("COMMS", "  MAC: %s", an.mac[0] ? an.mac : "-");
  }
}

static void forwardToAudioNode(const char *command, uint32_t sequence) {
  if (!command || !command[0]) return;
  if (espNowTransportSendToAudioNode(command, sequence)) {
    SD_LOGT("COMMS", "TX -> Audio seq=%lu cmd=%s", (unsigned long)sequence, command);
    if (!isRoutineNodeCmd(command) &&
        strncmp(command, "AUDIO:NODE:STATUS", 17) != 0 &&
        strncmp(command, "AUDIO:NODE:OWN:GRANT", 20) != 0) {
      SD_LOGD("COMMS", "P4 -> Audio: %s", command);
    }
  } else {
    static uint32_t sHoldMs = 0;
    if (showduino_log_rate_ok(&sHoldMs, millis(), 5000UL)) {
      SD_LOGW("COMMS", "Audio Node route held — no peer yet");
    }
  }
}

static void forwardToLampNode(const char *command, uint32_t sequence) {
  if (!command || !command[0]) return;
  if (espNowTransportSendToLampNode(command, sequence)) {
    SD_LOGT("COMMS", "TX -> Lamp seq=%lu cmd=%s", (unsigned long)sequence, command);
    if (!isRoutineNodeCmd(command) &&
        strncmp(command, "LAMP:STATUS", 11) != 0 &&
        strncmp(command, "LAMP:NODE:OWN:GRANT", 19) != 0 &&
        strncmp(command, "LAMP:OWN:GRANT", 14) != 0) {
      SD_LOGD("COMMS", "P4 -> Lamp: %s", command);
    }
  } else {
    static uint32_t sHoldMs = 0;
    if (showduino_log_rate_ok(&sHoldMs, millis(), 5000UL)) {
      SD_LOGW("COMMS", "Lamp Node route held — no peer yet");
    }
  }
}

static void forwardToPixelNode(const char *id, const char *command, uint32_t sequence) {
  if (!id || !command || !command[0]) return;
  if (espNowTransportSendToPixelNode(id, command, sequence)) {
    SD_LOGT("COMMS", "TX -> Pixel %s seq=%lu cmd=%s", id, (unsigned long)sequence, command);
    if (!isRoutineNodeCmd(command) &&
        strncmp(command, "PIXEL:STATUS", 12) != 0 &&
        strncmp(command, "PIXEL:OWN:GRANT", 15) != 0) {
      SD_LOGD("COMMS", "P4 -> Pixel %s: %s", id, command);
    }
  } else {
    static uint32_t sHoldMs = 0;
    if (showduino_log_rate_ok(&sHoldMs, millis(), 5000UL)) {
      SD_LOGW("COMMS", "Pixel Node %s route held — no peer yet", id);
    }
  }
}

static void forwardToEmergencyNode(const char *id, const char *command, uint32_t sequence) {
  if (!id || !command || !command[0]) return;
  if (espNowTransportSendToEmergencyNode(id, command, sequence)) {
    SD_LOGT("COMMS", "TX -> Emergency %s seq=%lu cmd=%s", id, (unsigned long)sequence, command);
  } else {
    static uint32_t sHoldMs = 0;
    if (showduino_log_rate_ok(&sHoldMs, millis(), 5000UL)) {
      SD_LOGW("COMMS", "Emergency Node %s route held — no peer yet", id);
    }
  }
}

static void forwardToMosfetNode(const char *id, const char *command, uint32_t sequence) {
  if (!id || !command || !command[0]) return;
  if (espNowTransportSendToMosfetNode(id, command, sequence)) {
    SD_LOGT("COMMS", "TX -> MOSFET %s seq=%lu cmd=%s", id, (unsigned long)sequence, command);
    if (!isRoutineNodeCmd(command) &&
        strncmp(command, "MOSFET:STATUS", 13) != 0 &&
        strncmp(command, "MOSFET:OWN:GRANT", 16) != 0) {
      SD_LOGD("COMMS", "P4 -> MOSFET %s: %s", id, command);
    }
  } else {
    static uint32_t sHoldMs = 0;
    if (showduino_log_rate_ok(&sHoldMs, millis(), 5000UL)) {
      SD_LOGW("COMMS", "MOSFET Node %s route unavailable — no peer", id);
    }
  }
}

/* ---- Paired-system Stage 1: observe + warn, never block ---- */

static void claimedIdFromAnnounce(const char *nodeType, const char *command,
                                  char *out, size_t outLen) {
  if (!out || !outLen) return;
  out[0] = '\0';
  if (!nodeType || !command || strncmp(command, "ANNOUNCE:", 9) != 0) return;
  if (!strcmp(nodeType, SHOWDUINO_LEGACY_NODETYPE_PIXEL)) {
    ShowduinoPixelAnnounce an{};
    if (showduino_pixel_parse_announce(command, &an)) {
      strncpy(out, an.id, outLen - 1); out[outLen - 1] = '\0';
    }
  } else if (!strcmp(nodeType, SHOWDUINO_LEGACY_NODETYPE_EMERGENCY)) {
    ShowduinoEmergencyAnnounce an{};
    if (showduino_emergency_parse_announce(command, &an)) {
      strncpy(out, an.id, outLen - 1); out[outLen - 1] = '\0';
    }
  } else if (!strcmp(nodeType, SHOWDUINO_LEGACY_NODETYPE_MOSFET)) {
    ShowduinoMosfetAnnounce an{};
    if (showduino_mosfet_parse_announce(command, &an)) {
      strncpy(out, an.id, outLen - 1); out[outLen - 1] = '\0';
    }
  }
  /* Audio/Lamp announce carries MAC/FW/state only; type+MAC is identity. */
}

static void sendPairStatusToDirector() {
  if (!espNowTransportHaveDirector()) return;
  char line[160];
  nodeIdentityFormatStatus(line, sizeof(line));
  espNowTransportSendToDirector(line);
  const ShowduinoPairedRegistry *reg = nodeIdentityRegistry();
  for (int i = 0; i < SHOWDUINO_PAIRED_MAX_NODES; i++) {
    const ShowduinoPairedNode *n = &reg->nodes[i];
    if (!n->used) continue;
    if (!n->adopted && !n->seen) continue;
    nodeIdentityFormatNode(n, line, sizeof(line));
    espNowTransportSendToDirector(line);
  }
}

static void warnUnknownSender(const ShowduinoPairedNode *node) {
  if (!node) return;
  char mac[18];
  showduino_paired_mac_format(node->mac, mac, sizeof(mac));
  SD_LOGW("PAIR", "UNKNOWN %s node talking: %s id=%s (not blocked, Stage 1)",
          node->type[0] ? node->type : "?", mac,
          node->id[0] ? node->id : "-");
  if (espNowTransportHaveDirector()) {
    char line[160];
    snprintf(line, sizeof(line), "PAIR:UNKNOWN:%s:%s:%s",
             node->type[0] ? node->type : "-", mac,
             node->id[0] ? node->id : "-");
    espNowTransportSendToDirector(line);
  }
  sendPairStatusToDirector();
}

static void notePairedSender(const char *type, const uint8_t mac[6],
                             const char *claimedId) {
  if (!mac) return;
  ShowduinoPairedNode *node = nullptr;
  const ShowduinoPairedVerdict verdict =
      nodeIdentityNoteSender(type, mac, claimedId, &node);
  if (verdict == SHOWDUINO_PAIRED_NEW_UNKNOWN ||
      verdict == SHOWDUINO_PAIRED_FULL) {
    warnUnknownSender(node);
  }
}

static void identifyPairedNode(const char *type, const char *id) {
  /* Blink/identify where the hardware allows; never during emergency
   * for lamp/pixel paths that guard it themselves. */
  if (!type) return;
  if (!strcmp(type, SHOWDUINO_LEGACY_NODETYPE_AUDIO)) {
    forwardToAudioNode("PIXEL:LOCATE", 0);
  } else if (!strcmp(type, SHOWDUINO_LEGACY_NODETYPE_LAMP)) {
    forwardToLampNode("LAMP:IDENTIFY", 0);
  } else if (!strcmp(type, SHOWDUINO_LEGACY_NODETYPE_PIXEL)) {
    if (id && id[0] && strcmp(id, "-") != 0) {
      forwardToPixelNode(id, "PIXEL:LOCATE", 0);
    } else {
      espNowTransportSendToAllPixelNodes("PIXEL:LOCATE", 0);
    }
  } else if (!strcmp(type, SHOWDUINO_LEGACY_NODETYPE_EMERGENCY)) {
    if (id && id[0] && strcmp(id, "-") != 0) {
      forwardToEmergencyNode(id, "PIXEL:LOCATE", 0);
    } else {
      espNowTransportSendToAllEmergencyNodes("PIXEL:LOCATE", 0);
    }
  } else if (!strcmp(type, SHOWDUINO_LEGACY_NODETYPE_MOSFET)) {
    if (id && id[0] && strcmp(id, "-") != 0) {
      char cmd[64];
      snprintf(cmd, sizeof(cmd), "MOSFET:NODE:%s:IDENTIFY", id);
      forwardToMosfetNode(id, cmd, 0);
    } else {
      espNowTransportSendToAllMosfetNodes("MOSFET:IDENTIFY", 0);
    }
  }
}

/* Director PAIR:* commands are Comms-local; never forwarded to the P4. */
static bool handlePairCommand(const char *command) {
  if (!command || strncmp(command, "PAIR:", 5) != 0) return false;
  const char *rest = command + 5;
  if (!strcmp(rest, "SETUP:START")) {
    nodeIdentitySetupStart();
  } else if (!strcmp(rest, "SETUP:STOP")) {
    nodeIdentitySetupStop();
  } else if (!strcmp(rest, "ADOPT:ALL")) {
    nodeIdentityAdoptAllSeen();
  } else if (!strncmp(rest, "ADOPT:", 6)) {
    /* PAIR:ADOPT:<TYPE>:<MAC> */
    const char *typeStart = rest + 6;
    const char *colon = strchr(typeStart, ':');
    if (colon && colon > typeStart) {
      char type[SHOWDUINO_PAIRED_TYPE_MAX + 1];
      size_t n = (size_t)(colon - typeStart);
      if (n > SHOWDUINO_PAIRED_TYPE_MAX) n = SHOWDUINO_PAIRED_TYPE_MAX;
      memcpy(type, typeStart, n); type[n] = '\0';
      uint8_t mac[6];
      if (showduino_paired_mac_parse(colon + 1, mac)) {
        nodeIdentityAdopt(type, mac);
      }
    }
  } else if (!strncmp(rest, "IDENTIFY:", 9)) {
    /* PAIR:IDENTIFY:<TYPE>:<ID|-> */
    const char *typeStart = rest + 9;
    const char *colon = strchr(typeStart, ':');
    if (colon && colon > typeStart) {
      char type[SHOWDUINO_PAIRED_TYPE_MAX + 1];
      size_t n = (size_t)(colon - typeStart);
      if (n > SHOWDUINO_PAIRED_TYPE_MAX) n = SHOWDUINO_PAIRED_TYPE_MAX;
      memcpy(type, typeStart, n); type[n] = '\0';
      identifyPairedNode(type, colon + 1);
    }
  }
  /* STATUS and every action reply with fresh status. */
  sendPairStatusToDirector();
  return true;
}

static void onNodeCommand(const char *nodeType, const char *command,
                          uint32_t sequence, const uint8_t senderMac[6]) {
  if (!nodeType || !command) return;
  char line[SHOWDUINO_COMMS_LINE_MAX + 1];
  snprintf(line, sizeof(line), "NODE:%s:%s", nodeType, command);

  /* Emergency assertions skip normal telemetry bookkeeping latency. */
  const bool priority =
      !strcmp(nodeType, SHOWDUINO_LEGACY_NODETYPE_EMERGENCY) &&
      showduino_emergency_is_assert(command);
  if (priority) {
    commsUartWriteLine(line);
    SD_LOGI("COMMS", "TX -> P4 PRIORITY: %s", line);
  }

  {
    char claimedId[SHOWDUINO_PAIRED_ID_MAX + 1];
    claimedIdFromAnnounce(nodeType, command, claimedId, sizeof(claimedId));
    notePairedSender(nodeType, senderMac, claimedId);
  }

  if (!strcmp(nodeType, SHOWDUINO_LEGACY_NODETYPE_AUDIO)) {
    sLastAudioSeenMs = millis();
    if (!sHadAudio) sHadAudio = true;
    noteAudioDiscovery(command);
  } else if (!strcmp(nodeType, SHOWDUINO_LEGACY_NODETYPE_LAMP)) {
    sLastLampSeenMs = millis();
    if (!sHadLamp) sHadLamp = true;
    noteLampDiscovery(command);
  } else if (!strcmp(nodeType, SHOWDUINO_LEGACY_NODETYPE_PIXEL)) {
    sLastPixelSeenMs = millis();
    if (!sHadPixel) sHadPixel = true;
    notePixelDiscovery(command);
  } else if (!strcmp(nodeType, SHOWDUINO_LEGACY_NODETYPE_EMERGENCY)) {
    sLastEmergencySeenMs = millis();
    if (!sHadEmergency) sHadEmergency = true;
    noteEmergencyDiscovery(command);
  } else if (!strcmp(nodeType, SHOWDUINO_LEGACY_NODETYPE_MOSFET)) {
    sLastMosfetSeenMs = millis();
    if (!sHadMosfet) sHadMosfet = true;
    noteMosfetDiscovery(command);
  }

  /* A node announcing during a known latched emergency is told STOP now,
   * not at the next transition (N-01). Clear is never pushed this way. */
  if (sEmergencyKnown && sEmergencyActive &&
      !strncmp(command, "ANNOUNCE:", 9)) {
    if (!strcmp(nodeType, SHOWDUINO_LEGACY_NODETYPE_AUDIO)) {
      forwardToAudioNode("EMERGENCY:STOP", 0);
    } else if (!strcmp(nodeType, SHOWDUINO_LEGACY_NODETYPE_LAMP)) {
      forwardToLampNode("EMERGENCY:STOP", 0);
    } else if (!strcmp(nodeType, SHOWDUINO_LEGACY_NODETYPE_PIXEL)) {
      espNowTransportSendToAllPixelNodes("EMERGENCY:STOP", 0);
    } else if (!strcmp(nodeType, SHOWDUINO_LEGACY_NODETYPE_MOSFET)) {
      espNowTransportSendToAllMosfetNodes("EMERGENCY:STOP", 0);
    } else if (!strcmp(nodeType, SHOWDUINO_LEGACY_NODETYPE_EMERGENCY)) {
      espNowTransportSendToAllEmergencyNodes("STATE:EMERGENCY:ACTIVE", 0);
    }
  }

  if (!priority) {
    commsUartWriteLine(line);
    SD_LOGT("COMMS", "TX -> P4: %s seq=%lu", line, (unsigned long)sequence);
  }
}

static bool handleP4Route(const char *line) {
  if (!line) return false;

  if (!strncmp(line, SHOWDUINO_LEGACY_ROUTE_AUDIO,
               strlen(SHOWDUINO_LEGACY_ROUTE_AUDIO))) {
    const char *rest = line + strlen(SHOWDUINO_LEGACY_ROUTE_AUDIO);
    uint32_t seq = 0;
    const char *cmd = rest;
    if (rest[0] >= '0' && rest[0] <= '9') {
      char *end = nullptr;
      seq = (uint32_t)strtoul(rest, &end, 10);
      if (end && *end == ':') cmd = end + 1;
    }
    forwardToAudioNode(cmd, seq);
    return true;
  }

  if (!strncmp(line, SHOWDUINO_LEGACY_ROUTE_LAMP,
               strlen(SHOWDUINO_LEGACY_ROUTE_LAMP))) {
    const char *rest = line + strlen(SHOWDUINO_LEGACY_ROUTE_LAMP);
    uint32_t seq = 0;
    const char *cmd = rest;
    if (rest[0] >= '0' && rest[0] <= '9') {
      char *end = nullptr;
      seq = (uint32_t)strtoul(rest, &end, 10);
      if (end && *end == ':') cmd = end + 1;
    }
    forwardToLampNode(cmd, seq);
    return true;
  }

  if (!strncmp(line, SHOWDUINO_LEGACY_ROUTE_PIXEL,
               strlen(SHOWDUINO_LEGACY_ROUTE_PIXEL))) {
    ShowduinoPixelRoute rt{};
    if (showduino_pixel_parse_route(line, &rt)) {
      forwardToPixelNode(rt.id, rt.command, rt.sequence);
      return true;
    }
  }

  if (!strncmp(line, SHOWDUINO_LEGACY_ROUTE_EMERGENCY,
               strlen(SHOWDUINO_LEGACY_ROUTE_EMERGENCY))) {
    ShowduinoEmergencyRoute rt{};
    if (showduino_emergency_parse_route(line, &rt)) {
      if (showduino_emergency_is_clear_token(rt.command) &&
          strcmp(rt.command, "EMERGENCY:CLEAR") != 0 &&
          strcmp(rt.command, SHOWDUINO_ESTOP_GLOBAL_OBSERVED) != 0) {
        SD_LOGW("COMMS", "Dropped Emergency Node clear token");
        return true;
      }
      forwardToEmergencyNode(rt.id, rt.command, rt.sequence);
      return true;
    }
  }

  if (!strncmp(line, SHOWDUINO_LEGACY_ROUTE_MOSFET,
               strlen(SHOWDUINO_LEGACY_ROUTE_MOSFET))) {
    ShowduinoMosfetRoute rt{};
    if (showduino_mosfet_parse_route(line, &rt)) {
      forwardToMosfetNode(rt.id, rt.command, rt.sequence);
      return true;
    }
  }

  return false;
}

static void sendEmergencyFanout(bool active) {
  forwardToAudioNode(active ? "EMERGENCY:STOP" : "EMERGENCY:CLEAR", 0);
  forwardToLampNode(active ? "EMERGENCY:STOP" : "EMERGENCY:CLEAR", 0);
  espNowTransportSendToAllPixelNodes(active ? "EMERGENCY:STOP" : "EMERGENCY:CLEAR", 0);
  espNowTransportSendToAllMosfetNodes(active ? "EMERGENCY:STOP" : "EMERGENCY:CLEAR", 0);
  /* Observe-only for Emergency Nodes. CLEAR here means global clear observed. */
  espNowTransportSendToAllEmergencyNodes(
      active ? SHOWDUINO_ESTOP_ACK_LATCHED : SHOWDUINO_ESTOP_GLOBAL_OBSERVED, 0);
  if (active) {
    espNowTransportSendToAllEmergencyNodes("STATE:EMERGENCY:ACTIVE", 0);
  } else {
    espNowTransportSendToAllEmergencyNodes("EMERGENCY:CLEAR", 0);
  }
}

static void fanoutEmergency() {
  if (!sEmergencyKnown) return;
  if (sEmergencyActive == sEmergencyWasActive) return;
  sEmergencyWasActive = sEmergencyActive;
  sEmergencyRefanoutMs = millis();
  SD_LOG_EMERGENCY("COMMS", sEmergencyActive);
  sendEmergencyFanout(sEmergencyActive);
}

/* While latched, re-assert STOP periodically: a node that was off, out of
 * range or rebooting at the transition still learns the state (N-01).
 * Node-side STOP handling is idempotent. Never re-send CLEAR periodically:
 * a stale clear crossing a fresh assert could unlatch a station early. */
static void serviceEmergencyRefanout() {
  if (!sEmergencyKnown || !sEmergencyActive) return;
  if ((millis() - sEmergencyRefanoutMs) < 2000UL) return;
  sEmergencyRefanoutMs = millis();
  sendEmergencyFanout(true);
}

static void onDirectorCommand(const char *command, const uint8_t senderMac[6]) {
  if (!command || !command[0]) return;
  if (isLocalDiag(command)) {
    SD_LOGD("COMMS", "DIAG from Director ignored (local UART only)");
    return;
  }
  if (!sHadDirector) {
    sHadDirector = true;
    SD_LOGI("COMMS", "Director online");
  }
  notePairedSender("DIRECTOR", senderMac, nullptr);
  if (handlePairCommand(command)) return;
  commsUartWriteLine(command);
  if (isQuietDeskCmd(command)) {
    SD_LOGT("COMMS", "TX -> P4: %s", command);
  } else {
    SD_LOGD("COMMS", "Director -> P4: %s", command);
    SD_LOGT("COMMS", "TX -> P4: %s", command);
  }
}

static void observeP4Emergency(const char *line) {
  if (!line || !line[0]) return;

  const ShowduinoEmergencyWire em = showduino_parse_state_emergency(line);
  if (em == SHOWDUINO_EMERGENCY_WIRE_ACTIVE) {
    sEmergencyActive = true;
    sEmergencyKnown = true;
    return;
  }
  if (em == SHOWDUINO_EMERGENCY_WIRE_CLEAR) {
    sEmergencyActive = false;
    sEmergencyKnown = true;
    return;
  }

  if (!strncmp(line, SHOW_STATE_WIRE_PREFIX, strlen(SHOW_STATE_WIRE_PREFIX))) {
    const char *name = line + strlen(SHOW_STATE_WIRE_PREFIX);
    if (!strcmp(name, "EMERGENCY_STOP") || !strcmp(name, "EMERGENCY")) {
      sEmergencyActive = true;
      sEmergencyKnown = true;
    }
    if (!strcmp(name, "RUNNING") || !strcmp(name, "PAUSED")) sShowRunning = true;
    else if (!strcmp(name, "IDLE") || !strcmp(name, "SHOW_LOADED") ||
             !strcmp(name, "FINISHED") || !strcmp(name, "BOOTING")) {
      sShowRunning = false;
    }
    return;
  }

  const ShowduinoShowRuntimeWire show = showduino_parse_state_show(line);
  if (show == SHOWDUINO_SHOW_WIRE_EMERGENCY) {
    sEmergencyActive = true;
    sEmergencyKnown = true;
  } else if (show == SHOWDUINO_SHOW_WIRE_PLAYING || show == SHOWDUINO_SHOW_WIRE_PAUSED) {
    sShowRunning = true;
  } else if (show == SHOWDUINO_SHOW_WIRE_IDLE || show == SHOWDUINO_SHOW_WIRE_STOPPING) {
    sShowRunning = false;
  }

  if (!strcmp(line, SHOWDUINO_LEGACY_STATUS_ELOCKED)) {
    sEmergencyActive = true;
    sEmergencyKnown = true;
    return;
  }
  if (!strcmp(line, SHOWDUINO_LEGACY_STATUS_ECLEARED) ||
      !strcmp(line, SHOWDUINO_LEGACY_EMERGENCY_CLEAR_OK)) {
    sEmergencyActive = false;
    sEmergencyKnown = true;
  }

  if (!strncmp(line, SHOWDUINO_WIRE_STATE_UPDATE_PREFIX,
               strlen(SHOWDUINO_WIRE_STATE_UPDATE_PREFIX))) {
    const char *st = line + strlen(SHOWDUINO_WIRE_STATE_UPDATE_PREFIX);
    if (!strcmp(st, "MAINTENANCE")) sMaintenance = true;
    else if (!strcmp(st, "READY")) sMaintenance = false;
  }
}

void protocolBridgeBegin() {
  nodeIdentityBegin();
  commsUartBegin();
  espNowTransportSetCommandHandler(onDirectorCommand);
  espNowTransportSetNodeHandler(onNodeCommand);
  sEmergencyActive = false;
  sEmergencyWasActive = false;
  sEmergencyKnown = false;
  sEmergencyRefanoutMs = 0;
  sSnapshotRequestMs = 0;
  sHadPixel = false;
  sHadMosfet = false;
  sLastPixelSeenMs = 0;
  sLastMosfetSeenMs = 0;
  sLastPixelAnnounce[0] = '\0';
  sLastMosfetAnnounce[0] = '\0';
  sHadDirector = false;
  sHadP4 = false;
  sHadAudio = false;
  sHadLamp = false;
  sLastAudioSeenMs = 0;
  sLastLampSeenMs = 0;
  sLastAudioAnnounce[0] = '\0';
  sLastLampAnnounce[0] = '\0';
  sHadEmergency = false;
  sLastEmergencySeenMs = 0;
  sLastEmergencyAnnounce[0] = '\0';
}

static void consumeWebTunnelBody() {
  while (commsUartAvailable() > 0 && commsWebTunnelConsumingBytes()) {
    const int c = commsUartRead();
    if (c < 0) break;
    commsWebTunnelOnByte((char)c);
  }
}

static void servicePresence() {
  const uint32_t now = millis();
  const bool p4 = protocolBridgeP4Alive();
  if (p4 && !sHadP4) {
    sHadP4 = true;
    SD_LOGI("COMMS", "P4 connected");
    /* Ask for a snapshot so emergency state is known, not assumed clear
     * after a Comms reboot during a latch (N-01). */
    commsUartWriteLine("STATUS:REQUEST");
    sSnapshotRequestMs = now;
  }
  if (p4 && !sEmergencyKnown && (now - sSnapshotRequestMs) >= 5000UL) {
    sSnapshotRequestMs = now;
    commsUartWriteLine("STATUS:REQUEST");
  } else if (!p4 && sHadP4) {
    sHadP4 = false;
    SD_LOGW("COMMS", "P4 lost");
  }

  const bool director = protocolBridgeDirectorOnline();
  if (director && !sHadDirector) {
    sHadDirector = true;
    SD_LOGI("COMMS", "Director online");
  } else if (!director && sHadDirector && espNowTransportHaveDirector()) {
    /* Keep "seen" peer; only warn on stale after timeout via Online check */
    static uint32_t sDirWarnMs = 0;
    if (showduino_log_rate_ok(&sDirWarnMs, now, 10000UL)) {
      SD_LOGW("COMMS", "Director offline");
    }
    sHadDirector = false;
  }

  if (sHadAudio && sLastAudioSeenMs &&
      (now - sLastAudioSeenMs) > SHOWDUINO_COMMS_LINK_TIMEOUT_MS) {
    sHadAudio = false;
    sLastAudioAnnounce[0] = '\0';
    SD_LOGW("COMMS", "Audio Node lost");
  }
  if (sHadLamp && sLastLampSeenMs &&
      (now - sLastLampSeenMs) > SHOWDUINO_COMMS_LINK_TIMEOUT_MS) {
    sHadLamp = false;
    sLastLampAnnounce[0] = '\0';
    SD_LOGW("COMMS", "Lamp Node lost");
  }
  if (sHadPixel && sLastPixelSeenMs &&
      (now - sLastPixelSeenMs) > SHOWDUINO_COMMS_LINK_TIMEOUT_MS) {
    sHadPixel = false;
    sLastPixelAnnounce[0] = '\0';
    SD_LOGW("COMMS", "Pixel Node lost");
  }
  if (sHadEmergency && sLastEmergencySeenMs &&
      (now - sLastEmergencySeenMs) > SHOWDUINO_COMMS_LINK_TIMEOUT_MS) {
    sHadEmergency = false;
    sLastEmergencyAnnounce[0] = '\0';
    SD_LOGW("COMMS", "EMERGENCY NODE OFFLINE");
  }
}

void protocolBridgeLoop() {
  servicePresence();
  serviceEmergencyRefanout();
  {
    static uint32_t sPairStatusMs = 0;
    static bool sPairSetupWasActive = false;
    const bool setupActive = nodeIdentitySetupActive(); /* auto-expires */
    if (setupActive != sPairSetupWasActive) {
      sPairSetupWasActive = setupActive;
      if (!setupActive) SD_LOGI("PAIR", "SETUP MODE expired/off");
      sendPairStatusToDirector();
    }
    if ((millis() - sPairStatusMs) >= 5000UL) {
      sPairStatusMs = millis();
      if (espNowTransportHaveDirector() &&
          (nodeIdentityUnknownActiveCount() > 0 || setupActive)) {
        sendPairStatusToDirector();
      }
    }
  }

  if (commsWebTunnelConsumingBytes()) {
    consumeWebTunnelBody();
    return;
  }

  char line[SHOWDUINO_COMMS_LINE_MAX + 1];
  while (!commsWebTunnelConsumingBytes() && commsUartReadLine(line, sizeof(line))) {
    if (commsWebTunnelOnLine(line)) {
      consumeWebTunnelBody();
      break;
    }
    if (!strncmp(line, SHOWDUINO_WEB_TUNNEL_RESP_PREFIX,
                 strlen(SHOWDUINO_WEB_TUNNEL_RESP_PREFIX))) {
      /* Orphan WEBR (no waiter) — never forward web payloads to Director. */
      continue;
    }
    if (commsWebTunnelWaiting()) {
      /* Desk status may arrive before WEBR; keep forwarding. Web frames only
       * via OnLine above. */
    }
    if (!strcmp(line, "DIAG:PING")) {
      SD_LOGT("COMMS", "UART RX: DIAG:PING");
      commsUartWriteLine("DIAG:PONG");
      SD_LOGT("COMMS", "UART TX: DIAG:PONG");
      continue;
    }
    if (!strcmp(line, "DIAG:PONG")) {
      SD_LOGT("COMMS", "UART RX: DIAG:PONG");
      if (sPingPending) {
        sPingPending = false;
        sLastPingOk = true;
        SD_LOGI("COMMS", "PING:P4 OK");
      }
      continue;
    }

    SD_LOGT("COMMS", "UART RX: %s", line);
    observeP4Emergency(line);
    fanoutEmergency();
    if (handleP4Route(line)) {
      continue;
    }
    if (espNowTransportHaveDirector()) {
      if (espNowTransportSendToDirector(line)) {
        if (isQuietDeskCmd(line)) {
          SD_LOGT("COMMS", "TX -> Director: %s", line);
        } else {
          SD_LOGT("COMMS", "TX -> Director: %s", line);
        }
      }
    } else {
      static uint32_t sHoldDirMs = 0;
      if (showduino_log_rate_ok(&sHoldDirMs, millis(), 5000UL)) {
        SD_LOGW("COMMS", "P4 line held — no Director peer yet");
      }
    }
  }

  if (sPingPending && (int32_t)(millis() - sPingDeadline) >= 0) {
    sPingPending = false;
    sLastPingOk = false;
    SD_LOGW("COMMS", "PING:P4 timeout — no DIAG:PONG");
  }
}

bool protocolBridgePingP4() {
  if (!commsUartReady()) {
    SD_LOGE("COMMS", "PING:P4 failed — UART not ready");
    return false;
  }
  sPingPending = true;
  sLastPingOk = false;
  sPingDeadline = millis() + SHOWDUINO_COMMS_PING_TIMEOUT_MS;
  commsUartWriteLine("DIAG:PING");
  SD_LOGT("COMMS", "UART TX: DIAG:PING");
  return true;
}

bool protocolBridgePingPending() { return sPingPending; }
bool protocolBridgeLastPingOk() { return sLastPingOk; }

bool protocolBridgeP4Alive() {
  if (!commsUartEverRx()) return false;
  return (millis() - commsUartLastRxMs()) < SHOWDUINO_COMMS_LINK_TIMEOUT_MS;
}

bool protocolBridgeDirectorOnline() {
  if (!espNowTransportHaveDirector()) return false;
  uint32_t last = espNowTransportLastDirectorMs();
  if (last == 0) return false;
  return (millis() - last) < SHOWDUINO_COMMS_LINK_TIMEOUT_MS;
}

bool protocolBridgeEmergencyActive() {
  /* Last known state, retained across P4 link loss. Unknown (never heard
   * from the P4) is reported via protocolBridgeEmergencyKnown(), never
   * dressed up as a confirmed clear (N-01). */
  return sEmergencyKnown && sEmergencyActive;
}

bool protocolBridgeEmergencyKnown() {
  return sEmergencyKnown;
}

bool protocolBridgeShowRunning() {
  return sShowRunning;
}

bool protocolBridgeMaintenanceObserved() {
  return sMaintenance;
}

void protocolBridgeNoteMaintenance(bool on) {
  sMaintenance = on;
}
