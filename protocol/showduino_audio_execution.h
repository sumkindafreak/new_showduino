#pragma once
#include <stdint.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>

// Audio execution session: the P4 requests a fresh node-issued token.
// This is accidental replay protection, not authentication.
namespace ShowduinoAudioExecution {
constexpr char SessionRequestPrefix[] = "AUDIO:NODE:SESSION2:";
constexpr char SessionReplyPrefix[] = "AUDIO:SESSION2:";

enum class Outcome { Pending, Confirmed, Failed, Ignore };

inline Outcome classifyOutcome(bool needsStart, const char *status) {
  if (!strcmp(status, "RECEIVED")) return needsStart ? Outcome::Pending : Outcome::Confirmed;
  /* Node applied a non-asset command and reports the real outcome (N-11):
   * CONFIRMED only arrives after execution, never as a receipt. */
  if (!strcmp(status, "CONFIRMED")) return needsStart ? Outcome::Ignore : Outcome::Confirmed;
  if (!strcmp(status, "STARTED")) return needsStart ? Outcome::Confirmed : Outcome::Ignore;
  if (!strcmp(status, "FAILED") || !strcmp(status, "DUPLICATE") ||
      !strcmp(status, "STALE") || !strcmp(status, "WRONG_SESSION")) return Outcome::Failed;
  return Outcome::Ignore;
}

inline bool hex8(const char *p, uint32_t &value) {
  value = 0;
  for (unsigned i = 0; i < 8; ++i) {
    const char c = p[i];
    unsigned d;
    if (c >= '0' && c <= '9') d = c - '0';
    else if (c >= 'a' && c <= 'f') d = c - 'a' + 10;
    else if (c >= 'A' && c <= 'F') d = c - 'A' + 10;
    else return false;
    value = (value << 4) | d;
  }
  return value != 0;
}
inline bool newer(uint32_t a, uint32_t b) {
  const uint32_t delta = a - b;
  return delta != 0 && delta < 0x80000000u;
}
struct Session {
  uint32_t request = 0, token = 0, last = 0;
  bool haveLast = false;
  char previous[96] = {};
  void clear() { *this = Session{}; }
  void open(uint32_t req, uint32_t freshToken) {
    clear(); request = req; token = freshToken;
  }
  enum Result { Accepted, Duplicate, Stale, WrongSession };
  Result inspect(uint32_t presented, uint32_t seq, const char *command) {
    if (!token || presented != token || !seq || !command || !*command ||
        strlen(command) >= sizeof(previous)) return WrongSession;
    if (haveLast) {
      if (seq == last) return strcmp(previous, command) == 0 ? Duplicate : Stale;
      if (!newer(seq, last)) return Stale;
    }
    haveLast = true; last = seq;
    snprintf(previous, sizeof(previous), "%s", command);
    return Accepted;
  }
};
inline bool wrap(char *out, size_t cap, uint32_t token, const char *command) {
  if (!out || !cap || !token || !command || !*command) return false;
  const int n = snprintf(out, cap, "X:%08lx:%s", (unsigned long)token, command);
  return n > 0 && (size_t)n < cap && n < 96;
}
inline bool unwrap(const char *wire, uint32_t &token, const char *&command) {
  if (!wire || strlen(wire) < 12 || strncmp(wire, "X:", 2) ||
      wire[10] != ':' || !hex8(wire + 2, token)) return false;
  command = wire + 11;
  return *command != 0;
}
}
