#include "AudioNodeLink.h"
#include <esp_random.h>
#include "../../../protocol/showduino_audio_execution.h"
#include "../storage/StageLog.h"
#include "../../../protocol/showduino_legacy_strings.h"
#include "../../../protocol/showduino_protocol_version.h"
#include "../../../protocol/showduino_state_wire.h"
#include "../../../protocol/showduino_sound_input.h"
#include "../../../protocol/showduino_log.h"

extern bool emergencyLocked;
bool sendToDirector(const String &message);
void stageCommsSendLine(const char *line);

static AudioNodeStatus sSt;
static uint32_t sSeq = 1;
static uint32_t sRouteDropped = 0; // AUD-M06: ROUTE lines dropped for exceeding the 180-char line
// AUD-M08: set on a (re)connect until the first STATUS after it arrives.
// The node may have kept playing through the outage while the P4's
// receipts were cleared and its STOP cues were lost, so the first
// STATUS is where a stale-playback mismatch is spotted.
static bool sReconnectAwaitingStatus = false;
static uint32_t sExecutionRequest = 0, sExecutionToken = 0;
static uint32_t sExecutionQueryMs = 0;
struct AudioReceipt { uint32_t seq = 0; uint32_t sent = 0; bool needsStart = false; };
static AudioReceipt sReceipts[32];
static void clearExecution() {
  sExecutionRequest = sExecutionToken = 0;
  sExecutionQueryMs = 0;
  sSt.executionReady = false;
  for (auto &r : sReceipts) r = AudioReceipt{};
}
static void receiptFailure(uint32_t seq) {
  ++sSt.executionReceiptFailures;
  SD_LOGW("AUDIO", "Execution receipt missing/rejected seq=%lu", (unsigned long)seq);
  sendToDirector(String("AUDIO:EXEC:UNVERIFIED:") + String((unsigned long)seq));
}
static bool trackReceipt(uint32_t seq, bool needsStart) {
  for (auto &r : sReceipts) {
    if (!r.seq) { r = {seq, millis(), needsStart}; return true; }
  }
  receiptFailure(seq);
  return false;
}
static AudioReceipt *findReceipt(uint32_t seq) {
  if (seq) {
    for (auto &r : sReceipts) if (r.seq == seq) return &r;
  }
  return nullptr;
}

static uint32_t sKeepaliveMs = 0;
static uint32_t sPublishMs = 0;
static uint32_t sInvMs = 0;
// AUD-H02: inventory scan state. The old code requested
// sSt.inventoryPage, which the node only echoes back, so it asked for
// page 0 forever and only ever learned one file. The scan advances
// sInvNextPage and remembers every page seen in sInvPagesSeen.
static uint16_t sInvNextPage = 0;
static uint64_t sInvPagesSeen = 0;
static char sLastWire[24] = "";
static char sLastDetail[96] = "";
static char sLastInv[96] = "";
static char sLastCaps[96] = "";
static char sLastMeta[96] = "";
static char sLastSound[96] = "";
static char sLastSoundKey[48] = "";
static uint32_t sLastSoundForceMs = 0;

static const char *shortState(const char *state, bool online) {
  if (!online) return "OFF";
  if (!state) return "IDLE";
  if (!strcmp(state, "PLAYING") || !strcmp(state, "LOADING")) return "PLAY";
  if (!strcmp(state, "LOOPING")) return "LOOP";
  if (!strcmp(state, "PAUSED")) return "PAUS";
  if (!strcmp(state, "FAULT")) return "FLT";
  if (!strcmp(state, "EMERGENCY")) return "ESTP";
  if (!strcmp(state, "NO_STORAGE")) return "NSD";
  if (!strcmp(state, "STOPPING")) return "STOP";
  if (!strcmp(state, "OFFLINE")) return "OFF";
  return "IDLE";
}

static const char *shortStorage(const char *storage, bool online) {
  if (!online) return "OFF";
  if (!strcmp(sSt.state, "NO_STORAGE")) return "OFF";
  if (!storage || !storage[0]) return "ON";
  if (!strcmp(storage, "OFFLINE") || !strcmp(storage, "NO_STORAGE")) return "OFF";
  if (!strcmp(storage, "DEGRADED") || !strcmp(storage, "FAULT") ||
      !strcmp(storage, "READ_ONLY")) {
    return "FLT";
  }
  return "ON";
}

static const char *shortFault(const char *err) {
  if (!err || !err[0] || !strcmp(err, "NONE") || !strcmp(err, "-")) return "-";
  if (!strcmp(err, "FILE_NOT_FOUND")) return "FILE";
  if (!strcmp(err, "BAD_PATH")) return "PATH";
  if (!strcmp(err, "CODEC")) return "CODEC";
  if (!strcmp(err, "NO_STORAGE") || !strcmp(err, "STORAGE")) return "STOR";
  if (!strcmp(err, "COMMS_TIMEOUT")) return "TO";
  if (!strcmp(err, "UNSUPPORTED")) return "UNSUP";
  if (!strcmp(err, "CONFIG_FAULT")) return "CFG";
  if (!strcmp(err, "BAD_COMMAND")) return "CMD";
  return "FLT";
}

static void publishExtra(bool force) {
  char line[96];
  char asset[SHOWDUINO_AUDIO_DETAIL_ASSET_MAX + 1];
  const char *src = (sSt.online && sSt.asset[0] && strcmp(sSt.asset, "-") != 0) ? sSt.asset : "-";
  strncpy(asset, src, sizeof(asset) - 1);
  asset[sizeof(asset) - 1] = '\0';
  snprintf(line, sizeof(line), "%s%s:%u:%s:%s:%s:%s",
           SHOWDUINO_WIRE_STATE_NODE_AUDIO_DETAIL_PREFIX,
           shortState(sSt.state, sSt.online),
           (unsigned)sSt.volume,
           shortStorage(sSt.storage, sSt.online),
           (!sSt.online) ? "-" : (!strcmp(sSt.lastError, "CODEC") ? "FLT" : "OK"),
           shortFault(sSt.lastError),
           asset);
  if (force || strcmp(sLastDetail, line) != 0) {
    if (sendToDirector(String(line))) {
      strncpy(sLastDetail, line, sizeof(sLastDetail) - 1);
    }
  }

  snprintf(line, sizeof(line), "%sWAV,PLAY,LOOP,STOP,VOL,PAUSE,FADE,DUCK,INV,MIC",
           SHOWDUINO_WIRE_STATE_NODE_AUDIO_CAPS_PREFIX);
  if (sSt.capabilities[0] && !strstr(sSt.capabilities, "PAUSE")) {
    snprintf(line, sizeof(line), "%sWAV,PLAY,LOOP,STOP,VOL,MIC",
             SHOWDUINO_WIRE_STATE_NODE_AUDIO_CAPS_PREFIX);
  }
  if (force || strcmp(sLastCaps, line) != 0) {
    if (sendToDirector(String(line))) {
      strncpy(sLastCaps, line, sizeof(sLastCaps) - 1);
    }
  }

  if (sSt.firmware[0] || sSt.mac[0]) {
    snprintf(line, sizeof(line), "%s%s,%s",
             SHOWDUINO_WIRE_STATE_NODE_AUDIO_META_PREFIX,
             sSt.firmware[0] ? sSt.firmware : "-",
             sSt.mac[0] ? sSt.mac : "-");
    if (force || strcmp(sLastMeta, line) != 0) {
      if (sendToDirector(String(line))) {
        strncpy(sLastMeta, line, sizeof(sLastMeta) - 1);
      }
    }
  }

  {
    char names[80] = "";
    size_t n = 0;
    uint8_t count = 0;
    for (uint8_t i = 0; i < SHOWDUINO_AUDIO_INV_PER_PAGE && count < SHOWDUINO_AUDIO_INV_WIRE_MAX; i++) {
      if (!sSt.inventory[i][0]) continue;
      const char *source = sSt.inventory[i];
      if (!strncmp(source, SHOWDUINO_AUDIO_SHOW_ROOT "/",
                   strlen(SHOWDUINO_AUDIO_SHOW_ROOT) + 1)) {
        source += strlen(SHOWDUINO_AUDIO_SHOW_ROOT) + 1;
      }
      char one[SHOWDUINO_AUDIO_PATH_MAX + 1];
      strncpy(one, source, sizeof(one) - 1);
      one[sizeof(one) - 1] = '\0';
      if (n < sizeof(names)) {
        n += (size_t)snprintf(names + n, sizeof(names) - n, "%s%s",
                               count ? "," : "", one);
      }
      count++;
    }
    snprintf(line, sizeof(line), "%s%u:%u:%s",
             SHOWDUINO_WIRE_STATE_NODE_AUDIO_INV_PREFIX,
             (unsigned)sSt.inventoryPage, (unsigned)sSt.inventoryTotal, names);
    if ((force || strcmp(sLastInv, line) != 0) && (count || sSt.inventoryTotal || force)) {
      if (sendToDirector(String(line))) {
        strncpy(sLastInv, line, sizeof(sLastInv) - 1);
      }
    }
  }

  snprintf(line, sizeof(line), "%s%s,L=%u,P=%u,F=%u,T=%u,A=%u,C=%u,E=%s,K=%u",
           SHOWDUINO_WIRE_STATE_NODE_AUDIO_SOUND_PREFIX,
           sSt.soundReadyTok[0] ? sSt.soundReadyTok : "OFF",
           (unsigned)sSt.soundLevel, (unsigned)sSt.soundPeak,
           (unsigned)sSt.soundFloor, (unsigned)sSt.soundThreshold,
           sSt.soundArmed ? 1 : 0, (unsigned)sSt.soundCooldown,
           sSt.soundLastType[0] ? sSt.soundLastType : "NONE",
           sSt.soundCalibrated ? 1 : 0);
  char key[48];
  snprintf(key, sizeof(key), "%s:%u:%u:%u:%s:%u",
           sSt.soundReadyTok[0] ? sSt.soundReadyTok : "OFF",
           sSt.soundArmed ? 1 : 0,
           (unsigned)sSt.soundThreshold,
           sSt.soundCalibrated ? 1 : 0,
           sSt.soundLastType[0] ? sSt.soundLastType : "NONE",
           (unsigned)sSt.soundFloor);
  const bool discreteChange = strcmp(sLastSoundKey, key) != 0;
  const bool dueForce = force && (sLastSoundForceMs == 0 ||
                                  (millis() - sLastSoundForceMs) >= 5000UL);
  if (discreteChange || dueForce) {
    if (sendToDirector(String(line))) {
      strncpy(sLastSound, line, sizeof(sLastSound) - 1);
      strncpy(sLastSoundKey, key, sizeof(sLastSoundKey) - 1);
      if (dueForce) sLastSoundForceMs = millis();
    }
  }
}

static ShowduinoAudioNodeState stateFromName(const char *name) {
  if (!name) return SHOWDUINO_AUDIO_ST_UNKNOWN;
  if (!strcmp(name, "OFFLINE")) return SHOWDUINO_AUDIO_ST_OFFLINE;
  if (!strcmp(name, "BOOTING")) return SHOWDUINO_AUDIO_ST_BOOTING;
  if (!strcmp(name, "IDLE")) return SHOWDUINO_AUDIO_ST_IDLE;
  if (!strcmp(name, "LOADING")) return SHOWDUINO_AUDIO_ST_LOADING;
  if (!strcmp(name, "PLAYING")) return SHOWDUINO_AUDIO_ST_PLAYING;
  if (!strcmp(name, "LOOPING")) return SHOWDUINO_AUDIO_ST_LOOPING;
  if (!strcmp(name, "PAUSED")) return SHOWDUINO_AUDIO_ST_PAUSED;
  if (!strcmp(name, "STOPPING")) return SHOWDUINO_AUDIO_ST_STOPPING;
  if (!strcmp(name, "EMERGENCY")) return SHOWDUINO_AUDIO_ST_EMERGENCY;
  if (!strcmp(name, "FAULT")) return SHOWDUINO_AUDIO_ST_FAULT;
  if (!strcmp(name, "NO_STORAGE")) return SHOWDUINO_AUDIO_ST_NO_STORAGE;
  return SHOWDUINO_AUDIO_ST_UNKNOWN;
}

static void publishState(bool force = false) {
  char line[48];
  const char *tok = sSt.online ? showduino_audio_wire_token(stateFromName(sSt.state))
                               : "OFFLINE";
  if (!force && !strcmp(sLastWire, tok)) return;
  snprintf(line, sizeof(line), "%s%s", SHOWDUINO_WIRE_STATE_NODE_AUDIO_PREFIX, tok);
  if (!sendToDirector(String(line))) return;
  strncpy(sLastWire, tok, sizeof(sLastWire) - 1);
  sLastWire[sizeof(sLastWire) - 1] = '\0';
  sPublishMs = millis();
  publishExtra(force);
}

void audioNodeLinkPublishToDirector() {
  publishState(true);
}

static void markRx() {
  sSt.seen = true;
  sSt.online = true;
  sSt.lastRxMs = millis();
}

static void route(uint32_t seq, const char *cmd) {
  char line[180];
  // AUD-M06: the ROUTE line is 180 chars but the incoming command can be
  // up to SHOWDUINO_COMMS_CMD_MAX (240). A truncated ROUTE line would
  // reach the node as a different, shorter command. Drop it, count it
  // and log it instead of sending a mangled line.
  const int n = snprintf(line, sizeof(line), "ROUTE:AUDIO:%lu:%s", (unsigned long)seq, cmd ? cmd : "");
  if (n < 0 || (size_t)n >= sizeof(line)) {
    ++sRouteDropped;
    SD_LOGW("AUDIO", "ROUTE dropped: command too long for 180-char line (%lu dropped)",
            (unsigned long)sRouteDropped);
    return;
  }
  stageCommsSendLine(line);
}

void audioNodeLinkBegin() {
  sSt = AudioNodeStatus();
  clearExecution();
  sReconnectAwaitingStatus = false;
  sLastWire[0] = '\0';
  sLastDetail[0] = '\0';
  sLastInv[0] = '\0';
  sLastCaps[0] = '\0';
  sLastMeta[0] = '\0';
  sLastSound[0] = '\0';
  sLastSoundKey[0] = '\0';
  sLastSoundForceMs = 0;
}

void audioNodeLinkLoop() {
  if (sSt.online && sSt.lastRxMs &&
      (millis() - sSt.lastRxMs) > 8000UL) {
    sSt.online = false;
    clearExecution();
    strncpy(sSt.state, "OFFLINE", sizeof(sSt.state) - 1);
    sSt.pending = false;
    sSt.logicalInput[0] = '\0';
    sSt.logicalSubtype[0] = '\0';
    sSt.soundArmed = false;
    SD_LOGW("AUDIO", "Audio Node offline");
    publishState();
  }
  for (auto &r : sReceipts) {
    if (r.seq && millis() - r.sent >= 2000UL) {
      receiptFailure(r.seq);
      r = AudioReceipt{};
    }
  }
  if (sSt.online && (millis() - sKeepaliveMs) >= 2000UL) {
    sKeepaliveMs = millis();
    if (emergencyLocked) {
      route(sSeq++, "EMERGENCY:STOP");
    } else {
      route(sSeq++, "AUDIO:NODE:OWN:GRANT");
      if (!sExecutionToken && (!sExecutionRequest || millis() - sExecutionQueryMs >= 2000UL)) {
        if (!sExecutionRequest) {
          do { sExecutionRequest = esp_random(); } while (!sExecutionRequest);
        }
        char request[48];
        snprintf(request, sizeof(request), "%s%08lx",
                 ShowduinoAudioExecution::SessionRequestPrefix, (unsigned long)sExecutionRequest);
        route(sSeq++, request);
        sExecutionQueryMs = millis();
      }
      if (sSt.pixelCapable) route(sSeq++, "PIXEL:OWN:GRANT");
    }
    route(sSeq++, "AUDIO:NODE:STATUS");
    if (sSt.pixelCapable) route(sSeq++, "PIXEL:STATUS");
  }
  // AUD-H02: poll the next unscanned page every 2 s until the inventory
  // scan is complete, then keep a slow 15 s round-robin refresh so a file
  // added to (or deleted from) the node SD is picked up.
  if (sSt.online && (millis() - sInvMs) >= (sSt.inventoryScanComplete ? 15000UL : 2000UL)) {
    sInvMs = millis();
    char request[48];
    snprintf(request, sizeof(request), "AUDIO:NODE:INVENTORY:%u", (unsigned)sInvNextPage);
    route(sSeq++, request);
  }
  if ((millis() - sPublishMs) >= 3000UL) {
    publishState(true);
  }
}

bool audioNodeLinkHandleReport(const char *line) {
  if (!line || strncmp(line, "NODE:AUDIO:", 11) != 0) return false;
  const char *p = line + 11;
  const bool wasOnline = sSt.online;
  markRx();
  SD_LOGT("AUDIO", "node RX %s", p);

  using namespace ShowduinoAudioExecution;
  if (!strncmp(p, SessionReplyPrefix, sizeof(SessionReplyPrefix) - 1)) {
    const char *arg = p + sizeof(SessionReplyPrefix) - 1;
    uint32_t request, token;
    if (!emergencyLocked && strlen(arg) == 17 && arg[8] == ':' &&
        ShowduinoAudioExecution::hex8(arg, request) &&
        ShowduinoAudioExecution::hex8(arg + 9, token) && request == sExecutionRequest) {
      sExecutionToken = token;
      sSt.executionReady = true;
      SD_LOGI("AUDIO", "Execution session ready");
    }
    return true;
  }
  if (!strncmp(p, "AUDIO:EXEC:", 11)) {
    const char *arg = p + 11;
    uint32_t token;
    if (strlen(arg) < 12 || arg[8] != ':' ||
        !ShowduinoAudioExecution::hex8(arg, token) || token != sExecutionToken) return true;
    char *end = nullptr;
    const uint32_t seq = (uint32_t)strtoul(arg + 9, &end, 10);
    AudioReceipt *receipt = end && *end == ':' ? findReceipt(seq) : nullptr;
    if (!receipt) return true;
    const Outcome outcome = classifyOutcome(receipt->needsStart, end + 1);
    if (outcome == Outcome::Confirmed || outcome == Outcome::Failed) {
      *receipt = AudioReceipt{};
      if (outcome == Outcome::Failed) {
        receiptFailure(seq);
        if (!strcmp(end + 1, "WRONG_SESSION")) clearExecution();
      } else {
        SD_LOGD("AUDIO", "Execution %s seq=%lu", end + 1, (unsigned long)seq);
      }
    }
    return true;
  }
  if (!strncmp(p, "ANNOUNCE:", 9)) {
    p += 9;
    if (strlen(p) >= 17) {
      memcpy(sSt.mac, p, 17);
      sSt.mac[17] = '\0';
      p += 17;
      if (*p == ':') p++;
      const char *colon = strchr(p, ':');
      if (colon) {
        size_t n = (size_t)(colon - p);
        if (n >= sizeof(sSt.firmware)) n = sizeof(sSt.firmware) - 1;
        memcpy(sSt.firmware, p, n);
        sSt.firmware[n] = '\0';
        strncpy(sSt.state, colon + 1, sizeof(sSt.state) - 1);
      }
    }
    if (!wasOnline) {
      SD_LOGI("AUDIO", "Audio Node online FW=%s MAC=%s",
              sSt.firmware[0] ? sSt.firmware : "-",
              sSt.mac[0] ? sSt.mac : "-");
      // AUD-H02: a (re)connected node may hold a different SD; restart
      // the inventory scan from page 0.
      sInvNextPage = 0;
      sInvPagesSeen = 0;
      sSt.inventoryKnownCount = 0;
      sSt.inventoryScanComplete = false;
      // AUD-M08: ask for the node's state right away instead of waiting
      // up to 2 s for the keepalive STATUS poll. The node may have kept
      // playing through the outage (its STOP cues are gone), and the P4
      // needs to know that before the next cue decision.
      sReconnectAwaitingStatus = true;
      route(sSeq++, "AUDIO:NODE:STATUS");
    }
    route(sSeq++, "AUDIO:NODE:OWN:GRANT");
    if (sInvMs == 0) {
      sInvMs = millis();
      route(sSeq++, "AUDIO:NODE:INVENTORY:0");
    }
    publishState();
    return true;
  }

  if (!strncmp(p, "STATUS:", 7)) {
    char buf[96];
    strncpy(buf, p + 7, sizeof(buf) - 1);
    buf[sizeof(buf) - 1] = '\0';
    char *save = nullptr;
    char *st = strtok_r(buf, ":", &save);
    char *vol = strtok_r(nullptr, ":", &save);
    char *asset = strtok_r(nullptr, ":", &save);
    char *fault = strtok_r(nullptr, ":", &save);
    char prevState[24];
    strncpy(prevState, sSt.state, sizeof(prevState) - 1);
    prevState[sizeof(prevState) - 1] = '\0';
    if (st) strncpy(sSt.state, st, sizeof(sSt.state) - 1);
    if (vol && vol[0] == 'V') sSt.volume = (uint8_t)atoi(vol + 1);
    if (asset && strcmp(asset, "-") != 0) strncpy(sSt.asset, asset, sizeof(sSt.asset) - 1);
    else if (asset) sSt.asset[0] = '\0';
    if (fault && strcmp(fault, "-") != 0 && strcmp(fault, "NONE") != 0) {
      strncpy(sSt.lastError, fault, sizeof(sSt.lastError) - 1);
    } else {
      sSt.lastError[0] = '\0';
    }
    if (st && strcmp(prevState, sSt.state) != 0) {
      SD_LOGI("AUDIO", "State -> %s", sSt.state);
    }
    if (sReconnectAwaitingStatus) {
      sReconnectAwaitingStatus = false;
      // AUD-M08: the node's receipts were cleared when it went offline
      // and any cues fired during the outage are gone, so playback the
      // node reports now is one the P4 has no live record of. Flag it —
      // the P4 cannot safely stop it on its own (it cannot tell a loop
      // the show still wants from one whose STOP was lost; that needs
      // the show state and a resync handshake the node protocol does
      // not have yet). The operator sees the node's state + asset in
      // /api/system and can stop it by hand; a per-clip STOP later in
      // the show will stop it if one is still scheduled.
      if (st && (!strcmp(st, "PLAYING") || !strcmp(st, "LOOPING"))) {
        SD_LOGW("AUDIO", "Reconnect: node still %s %s with no P4 playback record; check whether the show wants this sound",
                st, sSt.asset[0] ? sSt.asset : "(unknown asset)");
      }
    }
    publishState();
    return true;
  }

  if (!strncmp(p, "AUDIO:CAPS:", 11)) {
    if (strcmp(sSt.capabilities, p + 11) != 0) {
      strncpy(sSt.capabilities, p + 11, sizeof(sSt.capabilities) - 1);
      sSt.capabilities[sizeof(sSt.capabilities) - 1] = '\0';
      SD_LOGD("AUDIO", "Caps: %s", sSt.capabilities);
    }
    if (strstr(sSt.capabilities, "PIXEL")) sSt.pixelCapable = true;
    return true;
  }
  if (!strncmp(p, "PIXEL:CAPS:", 11)) {
    strncpy(sSt.pixelCaps, p + 11, sizeof(sSt.pixelCaps) - 1);
    sSt.pixelCaps[sizeof(sSt.pixelCaps) - 1] = '\0';
    sSt.pixelCapable = true;
    SD_LOGD("AUDIO", "Pixel caps: %s", sSt.pixelCaps);
    return true;
  }
  if (!strncmp(p, "PIXEL:STATUS:", 13)) {
    /* PIXEL:STATUS:READY:GPIO=22:CONFIGURED=10:COUNT=10:MAX=512:BRIGHTNESS=255:EMERGENCY=0 */
    sSt.pixelCapable = true;
    const char *body = p + 13;
    sSt.pixelReady = (strncmp(body, "READY", 5) == 0);
    const char *gpio = strstr(body, "GPIO=");
    const char *cfg = strstr(body, "CONFIGURED=");
    const char *cnt = strstr(body, "COUNT=");
    const char *mx = strstr(body, "MAX=");
    const char *bri = strstr(body, "BRIGHTNESS=");
    const char *em = strstr(body, "EMERGENCY=");
    if (gpio) sSt.pixelPin = (uint8_t)atoi(gpio + 5);
    if (cfg) sSt.pixelConfigured = (uint16_t)atoi(cfg + 11);
    if (cnt) sSt.pixelCount = (uint16_t)atoi(cnt + 6);
    if (mx) sSt.pixelMax = (uint16_t)atoi(mx + 4);
    if (bri) sSt.pixelBrightness = (uint8_t)atoi(bri + 11);
    if (em) sSt.pixelEmergency = atoi(em + 10) != 0;
    return true;
  }
  if (!strncmp(p, "AUDIO:META:", 11)) {
    char buf[64];
    strncpy(buf, p + 11, sizeof(buf) - 1);
    buf[sizeof(buf) - 1] = '\0';
    char *save = nullptr;
    char *codec = strtok_r(buf, ":", &save);
    char *storage = strtok_r(nullptr, ":", &save);
    char *output = strtok_r(nullptr, ":", &save);
    const bool changed =
        (codec && strcmp(sSt.codec, codec) != 0) ||
        (storage && strcmp(sSt.storage, storage) != 0) ||
        (output && strcmp(sSt.output, output) != 0);
    if (codec) strncpy(sSt.codec, codec, sizeof(sSt.codec) - 1);
    if (storage) strncpy(sSt.storage, storage, sizeof(sSt.storage) - 1);
    if (output) strncpy(sSt.output, output, sizeof(sSt.output) - 1);
    if (changed) {
      SD_LOGI("AUDIO", "%s %s | %s",
              sSt.codec[0] ? sSt.codec : "-",
              sSt.storage[0] ? sSt.storage : "-",
              sSt.output[0] ? sSt.output : "-");
    }
    return true;
  }
  if (!strncmp(p, "AUDIO:OWNED:", 12) || !strncmp(p, "AUDIO:OWNER:", 12)) {
    SD_LOGT("AUDIO", "%s", p);
    return true;
  }
  if (!strncmp(p, "AUDIO:INVENTORY:", 16)) {
    char buf[SHOWDUINO_NODE_COMMAND_MAX];
    strncpy(buf, p + 16, sizeof(buf) - 1);
    buf[sizeof(buf) - 1] = '\0';
    char *save = nullptr;
    char *page = strtok_r(buf, ":", &save);
    char *total = strtok_r(nullptr, ":", &save);
    char *list = strtok_r(nullptr, ":", &save);
    sSt.inventoryRevision++;
    const uint16_t prevTotal = sSt.inventoryTotal;
    if (page) sSt.inventoryPage = (uint16_t)atoi(page);
    if (total) sSt.inventoryTotal = (uint16_t)atoi(total);
    for (uint8_t i = 0; i < SHOWDUINO_AUDIO_INV_PER_PAGE; i++) sSt.inventory[i][0] = '\0';
    if (list && list[0]) {
      uint8_t i = 0;
      char *item = list;
      while (item && *item && i < SHOWDUINO_AUDIO_INV_PER_PAGE) {
        char *comma = strchr(item, ',');
        if (comma) *comma = '\0';
        strncpy(sSt.inventory[i], item, sizeof(sSt.inventory[i]) - 1);
        sSt.inventory[i][sizeof(sSt.inventory[i]) - 1] = '\0';
        i++;
        item = comma ? comma + 1 : nullptr;
      }
    }
    // AUD-H02: accumulate this page into the known-file cache. A changed
    // total means files were added or removed on the node SD since the
    // scan started, so the cache restarts from this page. Entries from a
    // re-polled page are dropped first, so a deleted file stops being
    // "known" when its page is refreshed.
    const uint16_t pageIdx = page ? (uint16_t)atoi(page) : 0;
    const uint16_t newTotal = total ? (uint16_t)atoi(total) : sSt.inventoryTotal;
    if (total && newTotal != prevTotal) {
      sSt.inventoryKnownCount = 0;
      sInvPagesSeen = 0;
      sSt.inventoryScanComplete = false;
    }
    for (uint16_t k = 0; k < sSt.inventoryKnownCount;) {
      if (sSt.inventoryKnownPage[k] == pageIdx) {
        const uint16_t last = (uint16_t)(sSt.inventoryKnownCount - 1);
        if (k != last) {
          strncpy(sSt.inventoryKnown[k], sSt.inventoryKnown[last],
                  SHOWDUINO_AUDIO_REL_MAX);
          sSt.inventoryKnown[k][SHOWDUINO_AUDIO_REL_MAX] = '\0';
          sSt.inventoryKnownPage[k] = sSt.inventoryKnownPage[last];
        }
        sSt.inventoryKnownCount--;
      } else {
        k++;
      }
    }
    for (uint8_t i = 0; i < SHOWDUINO_AUDIO_INV_PER_PAGE; i++) {
      if (!sSt.inventory[i][0]) continue;
      bool seen = false;
      for (uint16_t k = 0; k < sSt.inventoryKnownCount; k++) {
        if (!strcmp(sSt.inventoryKnown[k], sSt.inventory[i])) { seen = true; break; }
      }
      if (!seen && sSt.inventoryKnownCount < SHOWDUINO_AUDIO_INV_MAX) {
        strncpy(sSt.inventoryKnown[sSt.inventoryKnownCount], sSt.inventory[i],
                SHOWDUINO_AUDIO_REL_MAX);
        sSt.inventoryKnown[sSt.inventoryKnownCount][SHOWDUINO_AUDIO_REL_MAX] = '\0';
        sSt.inventoryKnownPage[sSt.inventoryKnownCount] = pageIdx;
        sSt.inventoryKnownCount++;
      }
    }
    if (pageIdx < 64) sInvPagesSeen |= (1ULL << pageIdx);
    const uint16_t pages =
        (uint16_t)((newTotal + SHOWDUINO_AUDIO_INV_PER_PAGE - 1) / SHOWDUINO_AUDIO_INV_PER_PAGE);
    const uint64_t want = pages == 0 ? 0 : (pages >= 64 ? ~0ULL : ((1ULL << pages) - 1));
    sSt.inventoryScanComplete = pages == 0 || (sInvPagesSeen & want) == want;
    sInvNextPage = pages ? (uint16_t)((pageIdx + 1) % pages) : 0;
    sSt.pending = false;
    publishExtra(true);
    return true;
  }

  if (!strncmp(p, "AUDIO:ACCEPTED:", 15)) {
    sSt.lastSeq = (uint32_t)strtoul(p + 15, nullptr, 10);
    strncpy(sSt.lastLife, "ACCEPTED", sizeof(sSt.lastLife) - 1);
    sSt.pending = true;
    return true;
  }
  if (!strncmp(p, "AUDIO:STARTED:", 14)) {
    char *end = nullptr;
    sSt.lastSeq = (uint32_t)strtoul(p + 14, &end, 10);
    if (end && *end == ':') strncpy(sSt.asset, end + 1, sizeof(sSt.asset) - 1);
    strncpy(sSt.state, "PLAYING", sizeof(sSt.state) - 1);
    strncpy(sSt.lastLife, "STARTED", sizeof(sSt.lastLife) - 1);
    sSt.pending = false;
    SD_LOGI("AUDIO", "Playing: %s", sSt.asset[0] ? sSt.asset : "-");
    publishState();
    return true;
  }
  if (!strncmp(p, "AUDIO:COMPLETED:", 16)) {
    char *end = nullptr;
    sSt.lastSeq = (uint32_t)strtoul(p + 16, &end, 10);
    strncpy(sSt.state, "IDLE", sizeof(sSt.state) - 1);
    strncpy(sSt.lastLife, "COMPLETED", sizeof(sSt.lastLife) - 1);
    sSt.pending = false;
    SD_LOGI("AUDIO", "Stopped");
    publishState();
    return true;
  }
  if (!strncmp(p, "AUDIO:FAILED:", 13)) {
    char *end = nullptr;
    sSt.lastSeq = (uint32_t)strtoul(p + 13, &end, 10);
    if (end && *end == ':') strncpy(sSt.lastError, end + 1, sizeof(sSt.lastError) - 1);
    strncpy(sSt.lastLife, "FAILED", sizeof(sSt.lastLife) - 1);
    if (!strcmp(sSt.lastError, "NO_STORAGE")) {
      strncpy(sSt.state, "NO_STORAGE", sizeof(sSt.state) - 1);
    } else if (strcmp(sSt.state, "EMERGENCY") != 0 && strcmp(sSt.state, "FAULT") != 0) {
      strncpy(sSt.state, "IDLE", sizeof(sSt.state) - 1);
    }
    sSt.pending = false;
    SD_LOGW("AUDIO", "Failed: %s", sSt.lastError[0] ? sSt.lastError : "-");
    publishState();
    return true;
  }
  if (!strncmp(p, "AUDIO:VOLUME:", 13)) {
    sSt.volume = (uint8_t)atoi(p + 13);
    sSt.pending = false;
    strncpy(sSt.lastLife, "VOLUME", sizeof(sSt.lastLife) - 1);
    /* Volume does not change the coarse playback state, so publish the detail\n     * frame explicitly. Otherwise the Director can remain VOLUME PENDING until\n     * the next periodic state refresh. */
    publishExtra(true);
    return true;
  }
  if (!strncmp(p, "AUDIO:PAUSED:", 13)) {
    strncpy(sSt.state, "PAUSED", sizeof(sSt.state) - 1);
    strncpy(sSt.lastLife, "PAUSED", sizeof(sSt.lastLife) - 1);
    sSt.pending = false;
    publishState();
    return true;
  }
  if (!strncmp(p, "AUDIO:IDLE:", 11)) {
    strncpy(sSt.state, "IDLE", sizeof(sSt.state) - 1);
    strncpy(sSt.lastLife, "IDLE", sizeof(sSt.lastLife) - 1);
    sSt.pending = false;
    publishState();
    return true;
  }
  if (!strncmp(p, "AUDIO:EMERGENCY:", 16)) {
    strncpy(sSt.state, "EMERGENCY", sizeof(sSt.state) - 1);
    strncpy(sSt.lastLife, "EMERGENCY", sizeof(sSt.lastLife) - 1);
    sSt.pending = false;
    sSt.logicalInput[0] = '\0';
    sSt.logicalSubtype[0] = '\0';
    sSt.soundArmed = false;
    publishState();
    return true;
  }

  if (!strncmp(p, "SOUND:STATUS:", 13)) {
    const char *q = p + 13;
    char prevTok[12];
    strncpy(prevTok, sSt.soundReadyTok, sizeof(prevTok) - 1);
    prevTok[sizeof(prevTok) - 1] = '\0';
    const char *comma = strchr(q, ',');
    size_t n = comma ? (size_t)(comma - q) : strlen(q);
    if (n >= sizeof(sSt.soundReadyTok)) n = sizeof(sSt.soundReadyTok) - 1;
    memcpy(sSt.soundReadyTok, q, n);
    sSt.soundReadyTok[n] = '\0';
    sSt.soundReady = strcmp(sSt.soundReadyTok, "RDY") == 0 ||
                     strcmp(sSt.soundReadyTok, "CAL") == 0;
    sSt.soundEnabled = strcmp(sSt.soundReadyTok, "OFF") != 0;
    uint32_t v = 0;
    if (showduino_parse_kv_u32(q, "L", &v)) sSt.soundLevel = (uint8_t)v;
    if (showduino_parse_kv_u32(q, "P", &v)) sSt.soundPeak = (uint8_t)v;
    if (showduino_parse_kv_u32(q, "F", &v)) sSt.soundFloor = (uint8_t)v;
    if (showduino_parse_kv_u32(q, "T", &v)) sSt.soundThreshold = (uint8_t)v;
    if (showduino_parse_kv_u32(q, "A", &v)) sSt.soundArmed = v != 0;
    if (showduino_parse_kv_u32(q, "C", &v)) sSt.soundCooldown = (uint16_t)v;
    if (showduino_parse_kv_u32(q, "K", &v)) sSt.soundCalibrated = v != 0;
    const char *e = strstr(q, "E=");
    if (e) {
      e += 2;
      comma = strchr(e, ',');
      n = comma ? (size_t)(comma - e) : strlen(e);
      if (n >= sizeof(sSt.soundLastType)) n = sizeof(sSt.soundLastType) - 1;
      memcpy(sSt.soundLastType, e, n);
      sSt.soundLastType[n] = '\0';
    }
    if (strcmp(prevTok, sSt.soundReadyTok) != 0) {
      if (!strcmp(sSt.soundReadyTok, "FLT") || !strcmp(sSt.soundReadyTok, "FAULT")) {
        SD_LOGW("AUDIO", "Sound input FAULT");
      } else {
        SD_LOGI("AUDIO", "Sound input %s", sSt.soundReadyTok);
      }
    }
    publishExtra(false);
    return true;
  }

  if (!strncmp(p, "SOUND:TRIGGER:", 14)) {
    if (emergencyLocked) {
      sSt.logicalInput[0] = '\0';
      sSt.logicalSubtype[0] = '\0';
      return true;
    }
    const char *q = p + 14;
    char type[12] = "";
    const char *comma = strchr(q, ',');
    size_t n = comma ? (size_t)(comma - q) : strlen(q);
    if (n >= sizeof(type)) n = sizeof(type) - 1;
    memcpy(type, q, n);
    type[n] = '\0';
    uint32_t v = 0;
    if (showduino_parse_kv_u32(q, "ID", &v)) sSt.soundLastId = v;
    if (showduino_parse_kv_u32(q, "L", &v)) sSt.soundLevel = (uint8_t)v;
    if (showduino_parse_kv_u32(q, "P", &v)) sSt.soundPeak = (uint8_t)v;
    if (showduino_parse_kv_u32(q, "F", &v)) sSt.soundFloor = (uint8_t)v;
    if (showduino_parse_kv_u32(q, "TH", &v)) sSt.soundThreshold = (uint8_t)v;
    strncpy(sSt.soundLastType, type, sizeof(sSt.soundLastType) - 1);
    sSt.soundLastMs = millis();
    strncpy(sSt.logicalInput, SHOWDUINO_LOGICAL_INPUT_SOUND, sizeof(sSt.logicalInput) - 1);
    strncpy(sSt.logicalSubtype, type, sizeof(sSt.logicalSubtype) - 1);
    char log[96];
    snprintf(log, sizeof(log), "[SOUND] Audio Node %s level=%u floor=%u",
             type[0] ? type : "EVENT",
             (unsigned)sSt.soundLevel, (unsigned)sSt.soundFloor);
    stageLogWrite(StageLogChannel::System, "INFO", log);
    SD_LOGI("AUDIO", "Sound trigger %s L=%u F=%u",
            type[0] ? type : "EVENT",
            (unsigned)sSt.soundLevel, (unsigned)sSt.soundFloor);
    publishExtra(true);
    return true;
  }

  if (!strncmp(p, "SOUND:CALIBRATE:", 16)) {
    strncpy(sSt.soundReadyTok, "CAL", sizeof(sSt.soundReadyTok) - 1);
    if (strstr(p, "DONE")) {
      strncpy(sSt.soundReadyTok, "RDY", sizeof(sSt.soundReadyTok) - 1);
      sSt.soundCalibrated = true;
      uint32_t v = 0;
      if (showduino_parse_kv_u32(p, "F", &v)) sSt.soundFloor = (uint8_t)v;
    }
    publishExtra(true);
    return true;
  }
  return true;
}

bool audioNodeLinkHandleCommand(const char *command, char *reply, size_t replyLen) {
  if (!command || strncmp(command, "AUDIO:NODE:", 11) != 0) return false;
  if (reply && replyLen) reply[0] = '\0';

  /* Audio Node GPIO22 pixel engine â€” same ESP-NOW peer, not a fake LED-XX identity. */
  if (!strncmp(command, "AUDIO:NODE:PIXEL:", 17)) {
    const char *pixelCmd = command + 17; /* "PIXEL:..." expected */
    char forwarded[96];
    if (!pixelCmd[0]) {
      if (reply && replyLen) strncpy(reply, "ERR:AUDIO:NODE:PIXEL:BAD_COMMAND", replyLen - 1);
      return true;
    }
    if (!strncmp(pixelCmd, "PIXEL:", 6)) {
      strncpy(forwarded, pixelCmd, sizeof(forwarded) - 1);
    } else {
      snprintf(forwarded, sizeof(forwarded), "PIXEL:%s", pixelCmd);
    }
    forwarded[sizeof(forwarded) - 1] = '\0';

    const bool alwaysOk =
        !strcmp(forwarded, "PIXEL:STATUS") ||
        !strcmp(forwarded, "PIXEL:OFF") ||
        !strcmp(forwarded, "PIXEL:BLACKOUT");
    if (emergencyLocked && !alwaysOk) {
      if (reply && replyLen) strncpy(reply, "REJECTED:AUDIO:NODE:PIXEL:EMERGENCY_ACTIVE", replyLen - 1);
      return true;
    }
    if (!sSt.online && !alwaysOk) {
      if (reply && replyLen) strncpy(reply, "REJECTED:AUDIO:NODE:PIXEL:OFFLINE", replyLen - 1);
      return true;
    }
    if (!sSt.pixelCapable && !alwaysOk) {
      /* Still forward STATUS so the node can advertise capability. */
      if (strcmp(forwarded, "PIXEL:STATUS") != 0 &&
          strncmp(forwarded, "PIXEL:COUNT:", 12) != 0 &&
          strcmp(forwarded, "PIXEL:INIT") != 0) {
        /* Allow COUNT/INIT/STATUS before CAPS observed; reject theatrical FX only if clearly offline. */
      }
    }

    const uint32_t seq = sSeq++;
    sSt.pending = true;
    sSt.pendingSeq = seq;
    strncpy(sSt.lastLife, "PENDING", sizeof(sSt.lastLife) - 1);
    route(seq, forwarded);
    if (reply && replyLen) {
      snprintf(reply, replyLen, "AUDIO:NODE:PIXEL:PENDING:%lu", (unsigned long)seq);
    }
    return true;
  }

  if (!strncmp(command, "AUDIO:NODE:SOUND:", 17)) {
    const char *sub = command + 17;
    if (!strncmp(sub, "LOCAL_TEST_TRIGGER", 18)) {
      if (reply && replyLen) strncpy(reply, "ERR:AUDIO:NODE:SOUND:SHOW_ONLY", replyLen - 1);
      return true;
    }
    const bool diagOk = !strcmp(sub, "STATUS") || !strcmp(sub, "LEVEL") ||
                        !strcmp(sub, "CONFIG") || !strcmp(sub, "CALIBRATE") ||
                        !strcmp(sub, "DISABLE") || !strncmp(sub, "THRESHOLD:", 10);
    if (emergencyLocked && !diagOk) {
      if (reply && replyLen) strncpy(reply, "REJECTED:AUDIO:NODE:EMERGENCY_ACTIVE", replyLen - 1);
      return true;
    }
    if (!sSt.online && strcmp(sub, "STATUS") != 0) {
      if (reply && replyLen) strncpy(reply, "REJECTED:AUDIO:NODE:OFFLINE", replyLen - 1);
      return true;
    }
    const uint32_t seq = sSeq++;
    sSt.pending = true;
    sSt.pendingSeq = seq;
    strncpy(sSt.lastLife, "PENDING", sizeof(sSt.lastLife) - 1);
    route(seq, command);
    if (reply && replyLen) {
      snprintf(reply, replyLen, "AUDIO:NODE:PENDING:%lu", (unsigned long)seq);
    }
    return true;
  }

  // Round-2 pause/resume: show-clock commands (AUDIO:NODE:SHOW:CLOCK /
  // PAUSE / RESUME:<showMs>) are routed directly, with no execution
  // token and no receipt tracking — they are idempotent, and they must
  // work even before the execution session is ready. Rejected under
  // emergency (a pause must never mask an ESTOP) and when offline.
  if (!strncmp(command, "AUDIO:NODE:SHOW:", 17)) {
    if (emergencyLocked) {
      if (reply && replyLen) strncpy(reply, "REJECTED:AUDIO:NODE:SHOW:EMERGENCY_ACTIVE", replyLen - 1);
      return true;
    }
    if (!sSt.online) {
      if (reply && replyLen) strncpy(reply, "REJECTED:AUDIO:NODE:OFFLINE", replyLen - 1);
      return true;
    }
    const uint32_t showSeq = sSeq++;
    route(showSeq, command);
    if (reply && replyLen) {
      snprintf(reply, replyLen, "AUDIO:NODE:SHOW:PENDING:%lu", (unsigned long)showSeq);
    }
    return true;
  }

  char arg[80];
  int vol = -1;
  int fade = -1;
  int pri = -1;
  const ShowduinoAudioCmd cmd =
      showduino_audio_parse_command_ex(command, arg, sizeof(arg), &vol, &fade, &pri);
  if (cmd == SHOWDUINO_AUDIO_CMD_NONE || cmd == SHOWDUINO_AUDIO_CMD_LOCAL_REJECT) {
    if (reply && replyLen) strncpy(reply, "ERR:AUDIO:NODE:BAD_COMMAND", replyLen - 1);
    return true;
  }

  const bool alwaysOk = (cmd == SHOWDUINO_AUDIO_CMD_STOP ||
                         cmd == SHOWDUINO_AUDIO_CMD_STATUS ||
                         cmd == SHOWDUINO_AUDIO_CMD_INVENTORY);
  if (emergencyLocked && !alwaysOk) {
    if (reply && replyLen) strncpy(reply, "REJECTED:AUDIO:NODE:EMERGENCY_ACTIVE", replyLen - 1);
    return true;
  }
  if (!sSt.online && !alwaysOk) {
    if (reply && replyLen) strncpy(reply, "REJECTED:AUDIO:NODE:OFFLINE", replyLen - 1);
    return true;
  }

  if ((cmd == SHOWDUINO_AUDIO_CMD_PLAY || cmd == SHOWDUINO_AUDIO_CMD_LOOP ||
       cmd == SHOWDUINO_AUDIO_CMD_TEST) && arg[0]) {
    char absPath[SHOWDUINO_AUDIO_PATH_MAX + 1];
    if (showduino_audio_resolve_asset_path(arg, absPath, sizeof(absPath)) != SHOWDUINO_AUDIO_PATH_OK) {
      if (reply && replyLen) strncpy(reply, "ERR:AUDIO:NODE:BAD_PATH", replyLen - 1);
      return true;
    }
  }

  uint32_t seq = sSeq++;
  if (!seq) seq = sSeq++;
  if (showduino_audio_cmd_theatrical(cmd)) {
    char wrapped[96];
    const bool safetyStop = cmd == SHOWDUINO_AUDIO_CMD_STOP && (emergencyLocked || !sExecutionToken);
    if (safetyStop) {
      clearExecution();
      route(seq, command);
    } else {
      if (!sSt.executionReady || !ShowduinoAudioExecution::wrap(wrapped, sizeof(wrapped), sExecutionToken, command)) {
        if (reply && replyLen) snprintf(reply, replyLen, "REJECTED:AUDIO:NODE:EXECUTION_NOT_READY");
        return true;
      }
      if (!trackReceipt(seq, showduino_audio_cmd_starts_asset(cmd))) {
        if (reply && replyLen) snprintf(reply, replyLen, "REJECTED:AUDIO:NODE:EXECUTION_QUEUE_FULL");
        return true;
      }
      route(seq, wrapped);
    }
  } else route(seq, command);
  sSt.pending = true;
  sSt.pendingSeq = seq;
  strncpy(sSt.lastLife, "PENDING", sizeof(sSt.lastLife) - 1);
  if (reply && replyLen) {
    snprintf(reply, replyLen, "AUDIO:NODE:PENDING:%lu", (unsigned long)seq);
  }
  return true;
}

void audioNodeLinkOnEmergency(bool active) {
  clearExecution();
  route(0, active ? "EMERGENCY:STOP" : "EMERGENCY:CLEAR");
  if (active) {
    strncpy(sSt.state, "EMERGENCY", sizeof(sSt.state) - 1);
    sSt.pending = false;
    sSt.logicalInput[0] = '\0';
    sSt.logicalSubtype[0] = '\0';
    sSt.soundArmed = false;
  }
  publishState();
}

const AudioNodeStatus &audioNodeLinkStatus() { return sSt; }

// AUD-H02: deploy-time audio validation lookup. The compiler's clip
// file (effects/door.wav) and the node's inventory names share the same
// relative form; a leading '/' on either side is ignored.
bool audioNodeLinkInventoryKnown(const char *rel) {
  if (!rel || !rel[0]) return false;
  if (*rel == '/') rel++;
  for (uint16_t i = 0; i < sSt.inventoryKnownCount; i++) {
    const char *known = sSt.inventoryKnown[i];
    if (*known == '/') known++;
    if (!strcmp(known, rel)) return true;
  }
  return false;
}

void audioNodeLinkAppendJson(String &json) {
  const uint32_t age = (sSt.lastRxMs && sSt.online) ? (millis() - sSt.lastRxMs) : 0;
  json += "{\n";
  json += "    \"name\": \"Audio Node\",\n";
  json += "    \"type\": \"AUDIO\",\n";
  json += "    \"seen\": ";
  json += sSt.seen ? "true" : "false";
  json += ",\n    \"online\": ";
  json += sSt.online ? "true" : "false";
  json += ",\n    \"pending\": ";
  json += sSt.pending ? "true" : "false";
  json += ",\n    \"executionReady\": ";
  json += sSt.executionReady ? "true" : "false";
  json += ",\n    \"executionReceiptFailures\": ";
  json += String((unsigned long)sSt.executionReceiptFailures);
  json += ",\n    \"routeDropped\": ";
  json += String((unsigned long)sRouteDropped);
  json += ",\n    \"state\": \"";
  json += sSt.state;
  json += "\",\n    \"mac\": \"";
  json += sSt.mac;
  json += "\",\n    \"firmware\": \"";
  json += sSt.firmware;
  json += "\",\n    \"protocol\": \"";
  json += SHOWDUINO_AUDIO_PROTOCOL;
  json += "\",\n    \"codec\": \"";
  json += sSt.codec;
  json += "\",\n    \"storage\": \"";
  json += sSt.storage;
  json += "\",\n    \"output\": \"";
  json += sSt.output;
  json += "\",\n    \"volume\": ";
  json += String((unsigned)sSt.volume);
  json += ",\n    \"asset\": \"";
  json += sSt.asset;
  json += "\",\n    \"lastLife\": \"";
  json += sSt.lastLife;
  json += "\",\n    \"lastError\": \"";
  json += sSt.lastError;
  json += "\",\n    \"lastContactMs\": ";
  json += String((unsigned long)age);
  json += ",\n    \"lastSeq\": ";
  json += String((unsigned long)sSt.lastSeq);
  json += ",\n    \"capabilities\": \"";
  json += sSt.capabilities;
  json += "\",\n    \"pixel\": {\n";
  json += "      \"capable\": ";
  json += sSt.pixelCapable ? "true" : "false";
  json += ",\n      \"ready\": ";
  json += sSt.pixelReady ? "true" : "false";
  json += ",\n      \"pin\": ";
  json += String((unsigned)sSt.pixelPin);
  json += ",\n      \"configured\": ";
  json += String((unsigned)sSt.pixelConfigured);
  json += ",\n      \"count\": ";
  json += String((unsigned)sSt.pixelCount);
  json += ",\n      \"max\": ";
  json += String((unsigned)sSt.pixelMax);
  json += ",\n      \"brightness\": ";
  json += String((unsigned)sSt.pixelBrightness);
  json += ",\n      \"emergency\": ";
  json += sSt.pixelEmergency ? "true" : "false";
  json += ",\n      \"caps\": \"";
  json += sSt.pixelCaps;
  json += "\"\n    }";
  json += ",\n    \"inventoryRevision\": ";
  json += String((unsigned long)sSt.inventoryRevision);
  json += ",\n    \"inventoryPageSize\": ";
  json += String((unsigned)SHOWDUINO_AUDIO_INV_PER_PAGE);
  json += ",\n    \"inventoryTotal\": ";
  json += String((unsigned)sSt.inventoryTotal);
  json += ",\n    \"inventoryPage\": ";
  json += String((unsigned)sSt.inventoryPage);
  json += ",\n    \"inventoryScanComplete\": ";
  json += sSt.inventoryScanComplete ? "true" : "false";
  json += ",\n    \"inventoryKnownCount\": ";
  json += String((unsigned)sSt.inventoryKnownCount);
  json += ",\n    \"soundInput\": {\n";
  json += "      \"ready\": ";
  json += sSt.soundReady ? "true" : "false";
  json += ",\n      \"enabled\": ";
  json += sSt.soundEnabled ? "true" : "false";
  json += ",\n      \"state\": \"";
  json += sSt.soundReadyTok;
  json += "\",\n      \"level\": ";
  json += String((unsigned)sSt.soundLevel);
  json += ",\n      \"peak\": ";
  json += String((unsigned)sSt.soundPeak);
  json += ",\n      \"noiseFloor\": ";
  json += String((unsigned)sSt.soundFloor);
  json += ",\n      \"threshold\": ";
  json += String((unsigned)sSt.soundThreshold);
  json += ",\n      \"armed\": ";
  json += sSt.soundArmed ? "true" : "false";
  json += ",\n      \"calibrated\": ";
  json += sSt.soundCalibrated ? "true" : "false";
  json += ",\n      \"cooldownMs\": ";
  json += String((unsigned)sSt.soundCooldown);
  json += ",\n      \"lastEvent\": \"";
  json += sSt.soundLastType;
  json += "\",\n      \"logicalInput\": \"";
  json += sSt.logicalInput;
  json += "\",\n      \"logicalSubtype\": \"";
  json += sSt.logicalSubtype;
  json += "\"\n    }";
  json += ",\n    \"inventory\": [";
  bool first = true;
  for (uint8_t i = 0; i < SHOWDUINO_AUDIO_INV_PER_PAGE; i++) {
    if (!sSt.inventory[i][0]) continue;
    if (!first) json += ", ";
    first = false;
    json += "\"";
    json += sSt.inventory[i];
    json += "\"";
  }
  json += "]\n  }";
}
