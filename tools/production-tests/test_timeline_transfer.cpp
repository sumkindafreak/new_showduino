#include <cassert>
#include <cstdio>
#include <cstring>
#include "../../protocol/showduino_timeline_transfer.h"
#include "ShowRuntimeOwner.h"

uint32_t gShowduinoTestMillis = 0;
ShowduinoTestSerial Serial;

int main() {
  using namespace ShowduinoTimelineTransfer;
  char wire[SHOWDUINO_DESK_COMMAND_MAX], reply[64], expected[64];
  Packet p;
  const uint32_t id = 0x12345678;
  char longest[64];
  memset(longest, 'X', 63); longest[63] = 0;
  static_assert(MaxCues == 512, "V1 transfer must match SHDO cue capacity");
  assert(frame(wire, sizeof(wire), 'B', id, MaxCues, 0, "Limit"));
  assert(parse(wire, p) && p.value == MaxCues);
  assert(!frame(wire, sizeof(wire), 'B', id, MaxCues + 1, 0, "Oversize"));
  assert(!parse("SHOW:TL:B:12345678:201:Oversize", p));
  assert(!frame(wire, sizeof(wire), 'I', id, MaxCues, 0, "PIXEL:OFF"));
  assert(!parse("SHOW:TL:I:12345678:200:00000000:PIXEL:OFF", p));
  assert(frame(wire, sizeof(wire), 'I', id, MaxCues - 1, UINT32_MAX, longest));
  assert(strlen(wire) == 95 && parse(wire, p));
  assert(p.value == MaxCues - 1 && p.time == UINT32_MAX && !strcmp(p.text, longest));
  assert(!parse("SHOW:TL:I:12345678:000:1234567x:PIXEL:OFF", p));
  assert(!parse("SHOW:TL:I:12345678:000:00000000:", p));
  assert(!parse("SHOW:TL:B:00000000:001:Name", p));

  ShowRuntimeOwner owner;
  ShowEngineState legacy;
  owner.begin(nullptr);
  owner.bootToIdle();
  assert(owner.handleTlBegin(false));
  assert(owner.handleTlCue(10, "PIXEL:OFF"));
  assert(owner.handleTlEnd(0, &legacy, "Previous", false));

  Session session;
  constexpr uint16_t count = 336;
  assert(frame(wire, sizeof(wire), 'B', id, count, 0, "Chamber"));
  assert(parse(wire, p));
  assert(owner.handleTlBegin(false));
  session.open(p, 1);
  assert(session.sameBegin(p)); // retransmitted begin does not clear staging
  assert(owner.timeline.cueTotal() == 1); // old show still committed
  uint32_t hash = seed(count, "Chamber");
  assert(session.hash == hash);
  for (uint16_t i = 0; i < count; ++i) {
    assert(frame(wire, sizeof(wire), 'I', id, i, i * 100u, "PIXEL:OFF"));
    assert(parse(wire, p) && session.next(p));
    assert(owner.handleTlCue(p.time, p.text));
    session.accept(p, i + 2);
    hash = append(hash, p.time, p.text);
    ack(reply, sizeof(reply), 'I', session.id, session.received, session.hash);
    ack(expected, sizeof(expected), 'I', id, i + 1, hash);
    assert(!strcmp(reply, expected));
    if (i < 10) { // ten retransmissions after simulated lost ACKs
      assert(session.duplicate(p));
      assert(!session.next(p));
    }
  }
  assert(session.received == count);
  assert(frame(wire, sizeof(wire), 'E', id, hash ^ 1u));
  assert(parse(wire, p) && !session.complete(p));
  assert(owner.timeline.cueTotal() == 1);
  assert(frame(wire, sizeof(wire), 'E', id, hash));
  assert(parse(wire, p) && session.complete(p));
  assert(owner.handleTlEnd(400, &legacy, session.name, false));
  session.finish();
  assert(session.committed && !session.active);
  assert(owner.timeline.cueTotal() == count);
  assert(!strcmp(owner.timeline.currentShowName(), "Chamber"));

  assert(frame(wire, sizeof(wire), 'B', id + 1, 2, 0, "Incomplete"));
  assert(parse(wire, p));
  assert(owner.handleTlBegin(false));
  session.open(p, UINT32_MAX - 100u);
  assert(frame(wire, sizeof(wire), 'I', id + 1, 1, 0, "PIXEL:OFF"));
  assert(parse(wire, p) && !session.next(p)); // missing index zero
  assert(frame(wire, sizeof(wire), 'I', id, 0, 0, "PIXEL:OFF"));
  assert(parse(wire, p) && !session.next(p)); // wrong session
  assert(session.expired(IdleTimeoutMs)); // uptime rollover
  owner.abortTimelineLoad();
  session.cancel();
  assert(owner.timeline.cueTotal() == count); // failed transfer never replaces old show
  puts("PASS: indexed transfer: 336 unique cues, ten duplicates, integrity, frame bounds, wrong session, timeout and atomic staging");

  // AUD-C01(a) / AUD-H18: frame-reply classification for the Director wait.
  ack(expected, sizeof(expected), 'I', id, 7, 0xdeadbeef);
  assert(classifyFrameReply(expected, expected) == FrameReply::Ack);
  ack(reply, sizeof(reply), 'I', id, 6, 0xdeadbeef);
  assert(classifyFrameReply(expected, reply) == FrameReply::Mismatch); // earlier count
  ack(reply, sizeof(reply), 'I', id + 1, 7, 0xdeadbeef);
  assert(classifyFrameReply(expected, reply) == FrameReply::Mismatch); // other session
  ack(reply, sizeof(reply), 'I', id, 7, 0xdeadbeee);
  assert(classifyFrameReply(expected, reply) == FrameReply::Mismatch); // other hash
  assert(classifyFrameReply(expected, "ERR:SHOW:TL:INDEXED_SEQUENCE") == FrameReply::Error);
  assert(classifyFrameReply(expected, "ERR:SHOW:TL:INDEXED_INTEGRITY") == FrameReply::Error);
  assert(classifyFrameReply(expected, "REJECTED:SHOW:TIMELINE_BUSY") == FrameReply::Error);
  assert(classifyFrameReply(expected, "REJECTED:SHOW:TIMELINE_LOCKED") == FrameReply::Error);
  assert(classifyFrameReply(expected, "STATE:SHOW:IDLE") == FrameReply::Other);
  assert(classifyFrameReply(expected, nullptr) == FrameReply::Other);
  assert(classifyFrameReply(nullptr, expected) == FrameReply::Other);
  puts("PASS: frame reply classification: exact ACK, stale session/count/hash, P4 ERR/REJECTED, unrelated");
}
