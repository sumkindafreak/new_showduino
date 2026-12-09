#ifndef SHOWDUINO_RECONCILE_FRAMES_H
#define SHOWDUINO_RECONCILE_FRAMES_H

#include <stdint.h>
#include <stddef.h>
#include <stdio.h>
#include <string.h>
#include "showduino_protocol_version.h"

namespace ShowduinoReconcileFrames {

// RS1:<request hex>:<checksum hex>:<index>:<count>:<payload>
// No change to the existing ESP-NOW packet structure.
constexpr size_t kHeader = 26;
constexpr size_t kChunk = 64;
constexpr size_t kMaxSnapshot = 191;
constexpr uint8_t kMaxParts = 3;
constexpr uint32_t kTimeoutMs = 2000;
static_assert(kHeader + kChunk < SHOWDUINO_NODE_COMMAND_MAX,
              "Reconcile frame must fit existing node packet");

inline uint32_t checksum(const char *s, size_t n) {
  uint32_t h = 2166136261u;
  for (size_t i = 0; i < n; ++i) {
    h ^= static_cast<uint8_t>(s[i]);
    h *= 16777619u;
  }
  return h;
}

inline bool clean(const char *s, size_t n) {
  for (size_t i = 0; i < n; ++i)
    if (static_cast<unsigned char>(s[i]) < 32u || s[i] == 127) return false;
  return true;
}

inline uint8_t countParts(const char *snapshot) {
  if (!snapshot) return 0;
  const size_t n = strlen(snapshot);
  if (!n || n > kMaxSnapshot || !clean(snapshot, n)) return 0;
  return static_cast<uint8_t>((n + kChunk - 1) / kChunk);
}

inline bool encode(char *out, size_t cap, const char *snapshot,
                   uint32_t request, uint8_t index) {
  if (!out || !cap) return false;
  out[0] = '\0';
  const uint8_t count = countParts(snapshot);
  if (!request || !count || index >= count) return false;
  const size_t n = strlen(snapshot);
  const size_t offset = index * kChunk;
  const size_t take = n - offset > kChunk ? kChunk : n - offset;
  if (cap <= kHeader + take) return false;
  const int len = snprintf(out, cap, "RS1:%08lX:%08lX:%u:%u:",
      static_cast<unsigned long>(request),
      static_cast<unsigned long>(checksum(snapshot, n)),
      static_cast<unsigned>(index), static_cast<unsigned>(count));
  if (len != static_cast<int>(kHeader)) { out[0] = '\0'; return false; }
  memcpy(out + kHeader, snapshot + offset, take);
  out[kHeader + take] = '\0';
  return true;
}

// Send a complete, non-truncated snapshot using the existing radio API.
// A failed fragment aborts this attempt. The P4 must not act on a partial
// reply and may issue a fresh query later. No output state is changed here.
using SendFrameFn = bool (*)(const char *, uint32_t);
inline bool sendSnapshot(const char *snapshot, int formattedLength, size_t capacity,
                         uint32_t request, SendFrameFn send) {
  if (!snapshot || !send || !request || formattedLength <= 0 ||
      static_cast<size_t>(formattedLength) >= capacity ||
      static_cast<size_t>(formattedLength) > kMaxSnapshot ||
      strlen(snapshot) != static_cast<size_t>(formattedLength)) return false;
  const uint8_t count = countParts(snapshot);
  if (!count) return false;
  char frame[SHOWDUINO_NODE_COMMAND_MAX];
  for (uint8_t i = 0; i < count; ++i) {
    if (!encode(frame, sizeof(frame), snapshot, request, i) ||
        !send(frame, request)) return false;
  }
  return true;
}

inline bool hex8(const char *s, uint32_t &v) {
  v = 0;
  for (size_t i = 0; i < 8; ++i) {
    const char c = s[i];
    unsigned d;
    if (c >= '0' && c <= '9') d = c - '0';
    else if (c >= 'A' && c <= 'F') d = c - 'A' + 10;
    else if (c >= 'a' && c <= 'f') d = c - 'a' + 10;
    else return false;
    v = (v << 4) | d;
  }
  return true;
}

// Comms-only UART envelope: the MAC is supplied by the radio receive
// callback, never by the node's command payload. This is source metadata,
// not cryptographic authentication.
constexpr char kSourcePrefix[] = "RS1SRC:";
constexpr size_t kSourceHeader = 20; // prefix + 12 hex digits + colon
constexpr size_t kSourceCapacity = kSourceHeader + SHOWDUINO_NODE_COMMAND_MAX;

inline bool wrapSource(char *out, size_t cap, const uint8_t *mac,
                       const char *frame) {
  if (!out || !cap) return false;
  out[0] = '\0';
  if (!mac || !frame) return false;
  const size_t n = strlen(frame);
  if (n <= kHeader || n >= SHOWDUINO_NODE_COMMAND_MAX ||
      strncmp(frame, "RS1:", 4) || !clean(frame, n) ||
      cap <= kSourceHeader + n) return false;
  const int len = snprintf(out, cap, "RS1SRC:%02X%02X%02X%02X%02X%02X:",
      static_cast<unsigned>(mac[0]), static_cast<unsigned>(mac[1]),
      static_cast<unsigned>(mac[2]), static_cast<unsigned>(mac[3]),
      static_cast<unsigned>(mac[4]), static_cast<unsigned>(mac[5]));
  if (len != static_cast<int>(kSourceHeader)) { out[0] = '\0'; return false; }
  memcpy(out + kSourceHeader, frame, n + 1);
  return true;
}

inline int hexDigit(char c) {
  if (c >= '0' && c <= '9') return c - '0';
  if (c >= 'A' && c <= 'F') return c - 'A' + 10;
  if (c >= 'a' && c <= 'f') return c - 'a' + 10;
  return -1;
}

// Returned frame points into line; caller retains the input until consumed.
inline const char *unwrapSource(const char *line, uint8_t mac[6]) {
  if (!line || !mac) return nullptr;
  const size_t n = strlen(line);
  if (n <= kSourceHeader + kHeader || n >= kSourceCapacity ||
      strncmp(line, kSourcePrefix, sizeof(kSourcePrefix) - 1) ||
      line[kSourceHeader - 1] != ':' ||
      strncmp(line + kSourceHeader, "RS1:", 4) ||
      !clean(line, n)) return nullptr;
  uint8_t decoded[6];
  for (size_t i = 0; i < 6; ++i) {
    const int hi = hexDigit(line[7 + i * 2]);
    const int lo = hexDigit(line[8 + i * 2]);
    if (hi < 0 || lo < 0) return nullptr;
    decoded[i] = static_cast<uint8_t>((hi << 4) | lo);
  }
  memcpy(mac, decoded, sizeof(decoded));
  return line + kSourceHeader;
}

enum class Result : uint8_t { Ignored, Rejected, Partial, Duplicate, Complete };

// One instance per verified node identity. Call begin only when the P4
// sends a fresh query. A checksum detects corruption, not authentication.
// The caller must bind frames to the actual source and invalidate on
// show stop, emergency, ownership loss or a new request.
class Receiver {
 public:
  void cancel() { active_ = false; ready_ = false; data_[0] = '\0'; }
  void begin(uint32_t request, uint32_t now) {
    cancel();
    request_ = request; started_ = now; hash_ = 0;
    count_ = 0; next_ = 0; used_ = 0; active_ = request != 0;
  }
  bool tick(uint32_t now) {
    if ((active_ || ready_) && uint32_t(now - started_) >= kTimeoutMs) {
      cancel(); return true;
    }
    return false;
  }
  Result accept(const char *line, uint32_t now) {
    if (tick(now) || !active_ || !line) return Result::Ignored;
    const size_t n = strlen(line);
    if (n <= kHeader || n >= SHOWDUINO_NODE_COMMAND_MAX ||
        strncmp(line, "RS1:", 4) || line[12] != ':' ||
        line[21] != ':' || line[23] != ':' || line[25] != ':')
      return Result::Rejected;
    uint32_t request, hash;
    if (!hex8(line + 4, request) || !hex8(line + 13, hash))
      return Result::Rejected;
    if (request != request_) return Result::Ignored;
    if (line[22] < '0' || line[22] > '2' ||
        line[24] < '1' || line[24] > '3') return fail();
    const uint8_t index = static_cast<uint8_t>(line[22] - '0');
    const uint8_t count = static_cast<uint8_t>(line[24] - '0');
    const size_t len = n - kHeader;
    const size_t offset = index * kChunk;
    if (index >= count || len > kChunk || offset + len > kMaxSnapshot ||
        (index + 1 < count && len != kChunk) ||
        !clean(line + kHeader, len)) return fail();
    if (next_ == 0) { count_ = count; hash_ = hash; }
    if (count != count_ || hash != hash_) return fail();
    if (index < next_) {
      if (len == kChunk && offset + len <= used_ &&
          memcmp(data_ + offset, line + kHeader, len) == 0)
        return Result::Duplicate;
      return fail();
    }
    if (index != next_) return fail();
    memcpy(data_ + used_, line + kHeader, len);
    used_ += len; ++next_;
    data_[used_] = '\0';
    if (next_ != count_) return Result::Partial;
    if (checksum(data_, used_) != hash_) return fail();
    active_ = false; ready_ = true;
    return Result::Complete;
  }
  // A completed snapshot may be consumed exactly once.
  bool take(char *out, size_t cap) {
    if (!ready_ || !out || cap <= used_) return false;
    memcpy(out, data_, used_ + 1);
    cancel(); return true;
  }
 private:
  Result fail() { cancel(); return Result::Rejected; }
  bool active_ = false, ready_ = false;
  uint8_t count_ = 0, next_ = 0;
  uint32_t request_ = 0, started_ = 0, hash_ = 0;
  size_t used_ = 0;
  char data_[kMaxSnapshot + 1] = {};
};

// One receiver per commissioned node/slot. Only a matching radio source
// and fresh request can complete a snapshot. The caller must still cancel
// on emergency, stop, disconnect, ownership loss or replacement of a slot.
class BoundReceiver {
 public:
  bool begin(const uint8_t *expectedMac, uint32_t request, uint32_t now) {
    cancel();
    if (!expectedMac || !request) return false;
    bool nonzero = false;
    for (size_t i = 0; i < 6; ++i) nonzero |= expectedMac[i] != 0;
    if (!nonzero || (expectedMac[0] & 1u)) return false;
    memcpy(mac_, expectedMac, sizeof(mac_));
    bound_ = true;
    receiver_.begin(request, now);
    return true;
  }
  void cancel() {
    bound_ = false;
    receiver_.cancel();
  }
  bool tick(uint32_t now) {
    if (receiver_.tick(now)) { cancel(); return true; }
    return false;
  }
  Result accept(const char *wrapped, uint32_t now) {
    if (tick(now) || !bound_) return Result::Ignored;
    uint8_t source[6];
    const char *frame = unwrapSource(wrapped, source);
    if (!frame) return Result::Rejected;
    if (memcmp(source, mac_, sizeof(mac_))) return Result::Ignored;
    return receiver_.accept(frame, now);
  }
  bool take(char *out, size_t cap, uint32_t now) {
    if (tick(now) || !bound_ || !receiver_.take(out, cap)) return false;
    cancel();
    return true;
  }
 private:
  Receiver receiver_;
  uint8_t mac_[6] = {};
  bool bound_ = false;
};

}  // namespace ShowduinoReconcileFrames
#endif
