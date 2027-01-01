#include <cassert>
#include <cstdio>
#include <cstring>
#include "../../protocol/showduino_audio_execution.h"
int main() {
  using namespace ShowduinoAudioExecution;
  Session node;
  node.open(0x11111111, 0x22222222);
  const uint32_t token = node.token;
  unsigned executions = 0;
  auto receive = [&](uint32_t epoch, uint32_t seq, const char *cmd) {
    auto result = node.inspect(epoch, seq, cmd);
    if (result == Session::Accepted) ++executions;
    return result;
  };
  assert(receive(token, 10, "AUDIO:NODE:PLAY:machine.wav") == Session::Accepted);
  assert(receive(token, 10, "AUDIO:NODE:PLAY:machine.wav") == Session::Duplicate);
  assert(receive(token, 10, "AUDIO:NODE:STOP") == Session::Stale);
  assert(receive(token, 11, "AUDIO:NODE:STOP") == Session::Accepted);
  assert(receive(token, 10, "AUDIO:NODE:PLAY:machine.wav") == Session::Stale);
  assert(receive(token, 12, "AUDIO:NODE:PLAY:next.wav") == Session::Accepted);
  assert(receive(token, 11, "AUDIO:NODE:STOP") == Session::Stale);
  assert(executions == 3);
  node.clear();
  assert(receive(token, 13, "AUDIO:NODE:PLAY:old.wav") == Session::WrongSession);
  node.open(0x33333333, 0x44444444);
  assert(receive(token, 14, "AUDIO:NODE:PLAY:old.wav") == Session::WrongSession);
  assert(receive(node.token, 1, "AUDIO:NODE:PLAY:new.wav") == Session::Accepted);
  assert(receive(node.token, 0, "AUDIO:NODE:PLAY:new.wav") == Session::WrongSession);
  node.open(0x55555555, 0x66666666);
  assert(receive(node.token, UINT32_MAX, "AUDIO:NODE:STOP") == Session::Accepted);
  assert(receive(node.token, 1, "AUDIO:NODE:PLAY:new.wav") == Session::Accepted);
  assert(receive(node.token, UINT32_MAX, "AUDIO:NODE:STOP") == Session::Stale);
  char wire[96];
  uint32_t parsed = 0;
  const char *cmd = nullptr;
  char longest[85]; memset(longest, 'x', 84); longest[84] = 0;
  assert(wrap(wire, sizeof(wire), node.token, longest));
  assert(strlen(wire) == 95 && unwrap(wire, parsed, cmd));
  assert(parsed == node.token && !strcmp(cmd, longest));
  assert(!unwrap("X:00000000:AUDIO:NODE:STOP", parsed, cmd));
  assert(!unwrap("X:gggggggg:AUDIO:NODE:STOP", parsed, cmd));
  assert(!wrap(wire, 12, node.token, longest));
  assert(classifyOutcome(true, "RECEIVED") == Outcome::Pending);
  assert(classifyOutcome(true, "STARTED") == Outcome::Confirmed);
  assert(classifyOutcome(true, "FAILED") == Outcome::Failed);
  assert(classifyOutcome(true, "DUPLICATE") == Outcome::Failed);
  assert(classifyOutcome(true, "WRONG_SESSION") == Outcome::Failed);
  assert(classifyOutcome(true, "STARTED:extra") == Outcome::Ignore);
  assert(classifyOutcome(false, "RECEIVED") == Outcome::Confirmed); /* legacy node */
  assert(classifyOutcome(false, "CONFIRMED") == Outcome::Confirmed);
  assert(classifyOutcome(true, "CONFIRMED") == Outcome::Ignore);
  assert(classifyOutcome(false, "STARTED") == Outcome::Ignore);
  puts("PASS: audio replay guard, duplicate, old PLAY/STOP, session rotation, zero sequence, wraparound and wire bounds");
}
