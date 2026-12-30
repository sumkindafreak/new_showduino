#include "NodeIdentity.h"
#include "../../../protocol/showduino_log.h"

#include <Preferences.h>
#include <string.h>

/*
 * Adopted nodes persist in NVS as one string:
 *   TYPE|AA:BB:CC:DD:EE:FF|ID;TYPE|MAC|ID;...
 * Unknown/seen state is runtime only. Stage 1 never blocks a sender;
 * this registry exists so the Director can say plainly who is talking.
 */

static ShowduinoPairedRegistry sRegistry;
static Preferences sPrefs;
static bool sPrefsOk = false;

static void persistAdopted() {
  if (!sPrefsOk) return;
  String out;
  for (int i = 0; i < SHOWDUINO_PAIRED_MAX_NODES; i++) {
    const ShowduinoPairedNode *n = &sRegistry.nodes[i];
    if (!n->used || !n->adopted) continue;
    char mac[18];
    showduino_paired_mac_format(n->mac, mac, sizeof(mac));
    out += n->type;
    out += '|';
    out += mac;
    out += '|';
    out += n->id[0] ? n->id : "-";
    out += ';';
  }
  sPrefs.putString("adopted", out);
}

void nodeIdentityBegin() {
  showduino_paired_init(&sRegistry);
  sPrefsOk = sPrefs.begin("sdpaired", false);
  if (!sPrefsOk) {
    SD_LOGW("PAIR", "NVS unavailable: adopted nodes will not persist");
    return;
  }
  String saved = sPrefs.getString("adopted", "");
  int start = 0;
  while (start < (int)saved.length()) {
    int semi = saved.indexOf(';', start);
    if (semi < 0) semi = saved.length();
    String entry = saved.substring(start, semi);
    start = semi + 1;
    int p1 = entry.indexOf('|');
    int p2 = p1 >= 0 ? entry.indexOf('|', p1 + 1) : -1;
    if (p1 <= 0 || p2 <= p1) continue;
    String type = entry.substring(0, p1);
    String macText = entry.substring(p1 + 1, p2);
    String id = entry.substring(p2 + 1);
    uint8_t mac[6];
    if (!showduino_paired_mac_parse(macText.c_str(), mac)) continue;
    showduino_paired_restore_adopted(
        &sRegistry, type.c_str(), mac,
        (id.length() && id != "-") ? id.c_str() : nullptr);
  }
  SD_LOGI("PAIR", "Adopted nodes restored: %d", nodeIdentityAdoptedCount());
}

ShowduinoPairedVerdict nodeIdentityNoteSender(const char *type,
                                              const uint8_t mac[6],
                                              const char *id,
                                              ShowduinoPairedNode **nodeOut) {
  return showduino_paired_note_sender(&sRegistry, type, mac, id, millis(),
                                      nodeOut);
}

bool nodeIdentitySetupActive() {
  return showduino_paired_setup_active(&sRegistry, millis()) != 0;
}

uint32_t nodeIdentitySetupRemainingMs() {
  return showduino_paired_setup_remaining_ms(&sRegistry, millis());
}

void nodeIdentitySetupStart() {
  showduino_paired_setup_start(&sRegistry, millis(), SHOWDUINO_PAIRED_SETUP_MS);
  SD_LOGW("PAIR", "SETUP MODE on for %lu s: adoption window open",
          (unsigned long)(SHOWDUINO_PAIRED_SETUP_MS / 1000UL));
}

void nodeIdentitySetupStop() {
  if (nodeIdentitySetupActive()) SD_LOGI("PAIR", "SETUP MODE off");
  showduino_paired_setup_stop(&sRegistry);
}

bool nodeIdentityAdopt(const char *type, const uint8_t mac[6]) {
  if (!showduino_paired_adopt(&sRegistry, type, mac, millis())) return false;
  persistAdopted();
  char macText[18];
  showduino_paired_mac_format(mac, macText, sizeof(macText));
  SD_LOGI("PAIR", "Adopted %s %s", type ? type : "?", macText);
  return true;
}

int nodeIdentityAdoptAllSeen() {
  const int count = showduino_paired_adopt_all_seen(&sRegistry, millis());
  if (count > 0) {
    persistAdopted();
    SD_LOGI("PAIR", "Adopted %d node(s) in Setup Mode", count);
  }
  return count;
}

int nodeIdentityAdoptedCount() {
  return showduino_paired_adopted_count(&sRegistry);
}

int nodeIdentityUnknownActiveCount() {
  return showduino_paired_unknown_active_count(&sRegistry, millis());
}

const ShowduinoPairedNode *nodeIdentityFirstUnknown() {
  return showduino_paired_first_unknown(&sRegistry, millis());
}

const ShowduinoPairedRegistry *nodeIdentityRegistry() { return &sRegistry; }

void nodeIdentityFormatStatus(char *out, size_t outLen) {
  if (!out || !outLen) return;
  snprintf(out, outLen, "PAIR:STATUS:SETUP=%d:REMAIN=%lu:ADOPTED=%d:UNKNOWN=%d",
           nodeIdentitySetupActive() ? 1 : 0,
           (unsigned long)(nodeIdentitySetupRemainingMs() / 1000UL),
           nodeIdentityAdoptedCount(), nodeIdentityUnknownActiveCount());
}

void nodeIdentityFormatNode(const ShowduinoPairedNode *node, char *out,
                            size_t outLen) {
  if (!out || !outLen) return;
  if (!node) {
    snprintf(out, outLen, "PAIR:NODE:-");
    return;
  }
  char mac[18];
  showduino_paired_mac_format(node->mac, mac, sizeof(mac));
  snprintf(out, outLen, "PAIR:NODE:%s:%s:%s:%s:%s",
           node->type[0] ? node->type : "-", mac,
           node->id[0] ? node->id : "-",
           node->adopted ? "ADOPTED" : "UNKNOWN",
           node->seen ? "SEEN" : "UNSEEN");
}
