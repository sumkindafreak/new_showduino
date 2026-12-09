#pragma once
#include <stdint.h>
#include <stddef.h>
#include <string.h>
#include <stdio.h>
#include "showduino_protocol_version.h"
#include "showduino_scene_recovery.h"

// Indexed RAM upload: application ACKs are only for staging, never live effects.
// Fixed-width hex leaves room for the complete 63-byte command in a 95-byte frame.
namespace ShowduinoTimelineTransfer {
// Proposed V1 limit: match the P4 SHDO parser and Studio; reject excess, never truncate.
constexpr uint16_t MaxCues = 512;
constexpr uint32_t IdleTimeoutMs = 10000;
inline bool hex(const char *p, size_t n, uint32_t &value) {
  value = 0;
  for (size_t i = 0; i < n; ++i) {
    char c = p[i];
    unsigned d;
    if (c >= '0' && c <= '9') d = c - '0';
    else if (c >= 'a' && c <= 'f') d = c - 'a' + 10;
    else if (c >= 'A' && c <= 'F') d = c - 'A' + 10;
    else return false;
    value = (value << 4) | d;
  }
  return true;
}
inline uint32_t seed(uint16_t count, const char *name) {
  return showduinoSceneFingerprint(2166136261u, count, name);
}
inline uint32_t append(uint32_t hash, uint32_t time, const char *cmd) {
  return showduinoSceneFingerprint(hash, time, cmd);
}
inline bool frame(char *out, size_t cap, char kind, uint32_t session,
                  uint32_t indexOrHash = 0, uint32_t time = 0, const char *text = "") {
  if (!out || !cap || !session || !text) return false;
  int n = -1;
  if (kind == 'B' && indexOrHash > 0 && indexOrHash <= MaxCues && strlen(text) <= 63 && *text)
    n = snprintf(out, cap, "SHOW:TL:B:%08lx:%03lx:%s", (unsigned long)session, (unsigned long)indexOrHash, text);
  else if (kind == 'I' && indexOrHash < MaxCues && strlen(text) <= 63 && *text)
    n = snprintf(out, cap, "SHOW:TL:I:%08lx:%03lx:%08lx:%s", (unsigned long)session, (unsigned long)indexOrHash, (unsigned long)time, text);
  else if (kind == 'E')
    n = snprintf(out, cap, "SHOW:TL:E:%08lx:%08lx", (unsigned long)session, (unsigned long)indexOrHash);
  else if (kind == 'A')
    n = snprintf(out, cap, "SHOW:TL:A:%08lx", (unsigned long)session);
  return n > 0 && (size_t)n < cap && n < SHOWDUINO_DESK_COMMAND_MAX;
}
struct Packet {
  char kind = 0;
  uint32_t session = 0, value = 0, time = 0;
  const char *text = nullptr;
};
inline bool parse(const char *s, Packet &p) {
  if (!s) return false;
  const size_t n = strlen(s);
  if (n < 18 || n >= SHOWDUINO_DESK_COMMAND_MAX ||
      strncmp(s, "SHOW:TL:", 8) || s[9] != ':') return false;
  p = Packet{};
  p.kind = s[8];
  if (!hex(s + 10, 8, p.session) || !p.session) return false;
  if (p.kind == 'A') return n == 18;
  if (n < 20 || s[18] != ':') return false;
  if (p.kind == 'E') return n == 27 && hex(s + 19, 8, p.value);
  if (n < 24 || s[22] != ':' || !hex(s + 19, 3, p.value)) return false;
  if (p.kind == 'B') {
    p.text = s + 23;
    return p.value > 0 && p.value <= MaxCues && strlen(p.text) <= 63;
  }
  if (p.kind != 'I' || n < 33 || s[31] != ':' ||
      p.value >= MaxCues || !hex(s + 23, 8, p.time)) return false;
  p.text = s + 32;
  return strlen(p.text) <= 63;
}
inline void ack(char *out, size_t cap, char kind, uint32_t session,
                uint16_t count, uint32_t hash) {
  snprintf(out, cap, "ACK:SHOW:TL:%c:%08lx:%03x:%08lx", kind,
           (unsigned long)session, (unsigned)count, (unsigned long)hash);
}

// AUD-C01(a) / AUD-H18: classify a reply received while waiting for one
// indexed-transfer ACK. Only an exact match proves delivery. A different
// ACK:SHOW:TL: line is a stale reply (wrong session/count/hash - the P4
// dedups retransmitted frames, so a late ACK from an earlier frame can
// still arrive after its wait ended). An ERR/REJECTED line is a
// deterministic P4 refusal: retrying the same frame would only get the
// same refusal, so the caller must abort the frame instead.
enum class FrameReply { Ack, Mismatch, Error, Other };
inline FrameReply classifyFrameReply(const char *expected, const char *line) {
  if (!expected || !line) return FrameReply::Other;
  if (!strcmp(line, expected)) return FrameReply::Ack;
  if (strncmp(line, "ACK:SHOW:TL:", 12) == 0) return FrameReply::Mismatch;
  if (strncmp(line, "ERR:SHOW:TL:", 12) == 0) return FrameReply::Error;
  if (strncmp(line, "REJECTED:SHOW:", 14) == 0) return FrameReply::Error;
  return FrameReply::Other;
}
struct Session {
  uint32_t id = 0, hash = 0, touched = 0, lastTime = 0;
  uint16_t expected = 0, received = 0;
  bool active = false, committed = false;
  char name[64] = {}, lastCommand[64] = {};
  void open(const Packet &p, uint32_t now) {
    *this = Session{};
    id = p.session; expected = (uint16_t)p.value;
    snprintf(name, sizeof(name), "%s", p.text);
    hash = seed(expected, name); touched = now; active = true;
  }
  bool sameBegin(const Packet &p) const {
    return active && p.session == id && p.value == expected && !strcmp(name, p.text);
  }
  bool next(const Packet &p) const {
    return active && p.session == id && p.value == received && received < expected;
  }
  bool duplicate(const Packet &p) const {
    return active && p.session == id && received && p.value == received - 1 &&
      p.time == lastTime && !strcmp(lastCommand, p.text);
  }
  void accept(const Packet &p, uint32_t now) {
    hash = append(hash, p.time, p.text); ++received; lastTime = p.time;
    snprintf(lastCommand, sizeof(lastCommand), "%s", p.text); touched = now;
  }
  bool complete(const Packet &p) const {
    return active && p.session == id && received == expected && p.value == hash;
  }
  bool expired(uint32_t now) const { return active && now - touched >= IdleTimeoutMs; }
  void cancel() { active = false; committed = false; }
  void finish() { active = false; committed = true; }
};
}
