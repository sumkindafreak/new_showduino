#include <cassert>
#include <cstdio>
#include <cstring>
#include "../../protocol/showduino_reconcile_frames.h"
#include "../../protocol/showduino_node_packet.h"

using namespace ShowduinoReconcileFrames;
static char sentFrames[3][SHOWDUINO_NODE_COMMAND_MAX] = {};
static unsigned sentCount = 0;
static unsigned failAt = 4;
static uint32_t expectedRequest = 0;
static bool captureFrame(const char *frame, uint32_t request) {
  assert(request == expectedRequest);
  assert(sentCount < 3 && strlen(frame) < SHOWDUINO_NODE_COMMAND_MAX);
  if (sentCount == failAt) return false;
  strcpy(sentFrames[sentCount++], frame);
  return true;
}
int main() {
  const char *s = "RECONCILE:SNAPSHOT:AUDIO:ID=AA:BB:CC:DD:EE:FF:LASTSEQ=4294967295:SHOWMS=4294967295:EM=0:CLOCK=1:STATE=LOOPING:ASSET=long_asset_name.wav:PIXSEG=2";
  char frames[3][SHOWDUINO_NODE_COMMAND_MAX] = {};
  char output[kMaxSnapshot + 1] = {};
  const uint32_t request = 0x12345678;
  const auto count = countParts(s);
  assert(count == 3);
  expectedRequest = request;
  assert(!sendSnapshot(s, static_cast<int>(strlen(s)), strlen(s), request, captureFrame));
  assert(!sendSnapshot(s, -1, strlen(s) + 1, request, captureFrame));
  assert(!sendSnapshot(s, static_cast<int>(strlen(s)), strlen(s) + 1, 0, captureFrame));
  assert(!sendSnapshot(s, static_cast<int>(strlen(s)) - 1, strlen(s) + 1, request, captureFrame));
  assert(sentCount == 0);
  failAt = 1;
  assert(!sendSnapshot(s, static_cast<int>(strlen(s)), strlen(s) + 1, request, captureFrame));
  assert(sentCount == 1);
  sentCount = 0; failAt = 4;
  assert(sendSnapshot(s, static_cast<int>(strlen(s)), strlen(s) + 1, request, captureFrame));
  assert(sentCount == count);
  Receiver sentReceiver;
  sentReceiver.begin(request, 0);
  for (uint8_t i = 0; i < count; ++i)
    assert(sentReceiver.accept(sentFrames[i], i + 1) ==
           (i + 1 == count ? Result::Complete : Result::Partial));
  assert(sentReceiver.take(output, sizeof(output)) && !strcmp(output, s));
  assert(sizeof(ShowduinoNodePacket) == 116);
  assert(!encode(frames[0], sizeof(frames[0]), s, 0, 0));
  for (uint8_t i = 0; i < count; ++i) {
    assert(encode(frames[i], sizeof(frames[i]), s, request, i));
    assert(strlen(frames[i]) <= 95);
    ShowduinoNodePacket packet{};
    showduino_node_packet_init(&packet, "AUDIO", request);
    assert(showduino_node_set_command(&packet, frames[i]) == 0);
  }
  // The Comms bridge carries radio-supplied source identity, not a claimed ID.
  const uint8_t source[6] = {0xAA, 0xBB, 0xCC, 0xDD, 0xEE, 0xFF};
  uint8_t decoded[6] = {};
  char wrapped[kSourceCapacity] = {};
  assert(wrapSource(wrapped, sizeof(wrapped), source, frames[0]));
  assert(!strncmp(wrapped, "RS1SRC:AABBCCDDEEFF:", kSourceHeader));
  const char *inner = unwrapSource(wrapped, decoded);
  assert(inner && !strcmp(inner, frames[0]) && !memcmp(decoded, source, 6));
  assert(strlen(wrapped) + strlen("NODE:MOSFET:") < 180);
  assert(!wrapSource(wrapped, sizeof(wrapped), nullptr, frames[0]));
  assert(!wrapSource(wrapped, sizeof(wrapped), source, "RS1SRC:AABBCCDDEEFF:RS1:fake"));
  assert(!wrapSource(wrapped, 8, source, frames[0]));
  assert(wrapSource(wrapped, sizeof(wrapped), source, frames[0]));
  wrapped[7] = 'Z';
  assert(!unwrapSource(wrapped, decoded));
  assert(!unwrapSource("RS1SRC:AABBCCDDEEFF:RS1:short", decoded));

  BoundReceiver bound;
  const uint8_t other[6] = {0xAA, 0xBB, 0xCC, 0xDD, 0xEE, 0x01};
  const uint8_t zero[6] = {};
  const uint8_t broadcast[6] = {255,255,255,255,255,255};
  assert(!bound.begin(zero, request, 0));
  assert(!bound.begin(broadcast, request, 0));
  assert(!bound.begin(source, 0, 0));
  assert(bound.begin(source, request, 0));
  assert(bound.accept(frames[0], 1) == Result::Rejected); // raw radio frame
  assert(wrapSource(wrapped, sizeof(wrapped), other, frames[0]));
  assert(bound.accept(wrapped, 1) == Result::Ignored);
  for (uint8_t i = 0; i < count; ++i) {
    assert(wrapSource(wrapped, sizeof(wrapped), source, frames[i]));
    assert(bound.accept(wrapped, i + 2) ==
           (i + 1 == count ? Result::Complete : Result::Partial));
  }
  assert(bound.take(output, sizeof(output), 5) && !strcmp(output, s));
  assert(!bound.take(output, sizeof(output), 6));
  assert(bound.begin(source, request, 0));
  for (uint8_t i = 0; i < count; ++i) {
    assert(wrapSource(wrapped, sizeof(wrapped), source, frames[i]));
    bound.accept(wrapped, i + 1);
  }
  // Even a complete snapshot expires if not consumed before its deadline.
  assert(!bound.take(output, sizeof(output), kTimeoutMs));
  assert(bound.begin(source, request, 0));
  assert(wrapSource(wrapped, sizeof(wrapped), source, frames[0]));
  assert(bound.accept(wrapped, 1) == Result::Partial);
  bound.cancel();
  assert(bound.accept(wrapped, 2) == Result::Ignored);

  Receiver r;
  assert(r.accept(frames[0], 1) == Result::Ignored);
  r.begin(request, 0);
  assert(r.accept(frames[0], 1) == Result::Partial);
  assert(r.accept(frames[0], 2) == Result::Duplicate);
  assert(!r.take(output, sizeof(output)));
  assert(r.accept(frames[1], 3) == Result::Partial);
  assert(r.accept(frames[2], 4) == Result::Complete);
  assert(r.accept(frames[2], 5) == Result::Ignored);
  assert(r.take(output, sizeof(output)) && !strcmp(output, s));
  assert(!r.take(output, sizeof(output)));

  r.begin(request, 0);
  assert(r.accept(frames[1], 1) == Result::Rejected);
  assert(!r.take(output, sizeof(output)));
  r.begin(request + 1, 0);
  assert(r.accept(frames[0], 1) == Result::Ignored);
  r.begin(request, 0);
  assert(r.accept(frames[0], 1) == Result::Partial);
  assert(r.tick(2000));
  assert(r.accept(frames[1], 2001) == Result::Ignored);
  r.begin(request, 0xFFFFFF00u);
  assert(!r.tick(0xFFFFFF01u));
  assert(r.tick(0x00000800u));

  r.begin(request, 0);
  assert(r.accept(frames[0], 1) == Result::Partial);
  assert(r.accept(frames[1], 2) == Result::Partial);
  frames[2][kHeader] ^= 1;
  assert(r.accept(frames[2], 3) == Result::Rejected);
  assert(!r.take(output, sizeof(output)));
  r.begin(request, 0);
  assert(r.accept(frames[0], 1) == Result::Partial);
  r.cancel();
  assert(r.accept(frames[1], 2) == Result::Ignored);

  char limit[kMaxSnapshot + 2];
  memset(limit, 'x', sizeof(limit));
  limit[kMaxSnapshot] = '\0';
  assert(countParts(limit) == 3);
  r.begin(request, 0);
  for (uint8_t i = 0; i < 3; ++i) {
    assert(encode(frames[i], sizeof(frames[i]), limit, request, i));
    assert(r.accept(frames[i], i) ==
           (i == 2 ? Result::Complete : Result::Partial));
  }
  assert(r.take(output, sizeof(output)) && !strcmp(output, limit));
  limit[kMaxSnapshot] = 'x';
  limit[kMaxSnapshot + 1] = '\0';
  assert(countParts(limit) == 0);
  assert(countParts("bad\nline") == 0);
  assert(countParts("") == 0);
  assert(countParts("short") == 1);
  assert(encode(frames[0], sizeof(frames[0]), "short", request, 0));
  r.begin(request, 0);
  assert(r.accept(frames[0], 1) == Result::Complete);
  assert(r.take(output, sizeof(output)) && !strcmp(output, "short"));
  puts("PASS: reconciliation frames, existing packet size, integrity, ordering, timeout, replay, cancellation and bounds");
}
