// Round-2 cue policy host tests: classification / retries / failure
// decisions, retry deduplication, and the remote show clock.
// Pure protocol headers only — no Arduino, no hardware. Run via
// tools/production-tests/run_tests.sh (cue_policy_tests).
#include <cassert>
#include <cstdio>
#include <cstring>
#include "../../protocol/showduino_cue_policy.h"
#include "../../protocol/showduino_cue_dedup.h"
#include "../../protocol/showduino_show_clock.h"
#include "../../protocol/showduino_mosfet_engine.h"

using namespace ShowduinoCuePolicy;
using namespace ShowduinoCueDedup;
using namespace ShowduinoShowClock;

static int checks = 0;
#define CHECK(x) do { ++checks; assert(x); } while (0)

int main() {
  // ---- 1. Cue failure policy: defaults per command -------------------
  CHECK(classifyCommand("PIXEL:SEGMENT:0:RANGE:0:10") == CueClass::Decorative);
  CHECK(classifyCommand("PIXEL:START") == CueClass::Decorative);
  CHECK(classifyCommand("PIXEL:BLACKOUT") == CueClass::ProductionCritical);
  CHECK(classifyCommand("PIXEL:OFF") == CueClass::ProductionCritical);
  CHECK(classifyCommand("AUDIO:NODE:PLAY:roar.wav:VOL=80") == CueClass::ProductionCritical);
  CHECK(classifyCommand("AUDIO:NODE:LOOP:bed.wav") == CueClass::ProductionCritical);
  CHECK(classifyCommand("AUDIO:NODE:STOP:roar.wav") == CueClass::ProductionCritical);
  CHECK(classifyCommand("AUDIO:NODE:VOLUME:50") == CueClass::Decorative);
  CHECK(classifyCommand("AUDIO:NODE:PIXEL:SEGMENT:0:RANGE:0:4") == CueClass::Decorative);
  CHECK(classifyCommand("AMBIENCE:PLAY:/showduino/audio/ambience/wind.wav") == CueClass::Decorative);
  CHECK(classifyCommand("AMBIENCE:STOP:/showduino/audio/ambience/wind.wav") == CueClass::ProductionCritical);
  CHECK(classifyCommand("LAMP:NODE:LAMP-01:IGNITE") == CueClass::ProductionCritical);
  CHECK(classifyCommand("LAMP:NODE:LAMP-01:FX:FLARE:BRI=100") == CueClass::ProductionCritical);
  CHECK(classifyCommand("MOSFET:NODE:MOSFET-01:OUT:1:LEVEL:80") == CueClass::SafetyCritical);
  CHECK(classifyCommand("MOSFET:NODE:MOSFET-01:OUT:2:PULSE:25:500") == CueClass::SafetyCritical);
  CHECK(classifyCommand("MOSFET:NODE:MOSFET-01:OUT:1:OFF") == CueClass::SafetyCritical);
  CHECK(classifyCommand("ESTOP:NODE:PIXEL:SEGMENT:0:RANGE:0:10") == CueClass::SafetyCritical);
  CHECK(classifyCommand("ESTOP:NODE:PIXEL:START") == CueClass::SafetyCritical);
  CHECK(classifyCommand("EMERGENCY:STOP") == CueClass::SafetyCritical);
  CHECK(classifyCommand("INTERNAL:LOG:show-end:complete") == CueClass::Decorative);
  CHECK(classifyCommand("INTERNAL:TEST:x:y") == CueClass::Decorative);
  CHECK(classifyCommand("WAT:UNKNOWN") == CueClass::ProductionCritical);  // fail safe
  CHECK(classifyCommand("") == CueClass::ProductionCritical);

  // ---- defaults per clip type / route --------------------------------
  CHECK(classifyClipType("pixel", "p4-show-pixels") == CueClass::Decorative);
  CHECK(classifyClipType("pixel", "estop-node-pixels") == CueClass::SafetyCritical);
  CHECK(classifyClipType("pixel", "pixel-node") == CueClass::Decorative);
  CHECK(classifyClipType("audio", "audio-node") == CueClass::ProductionCritical);
  CHECK(classifyClipType("audio", "p4-ambience") == CueClass::Decorative);
  CHECK(classifyClipType("mosfet", "mosfet-node") == CueClass::SafetyCritical);
  CHECK(classifyClipType("lamp", "lamp-node") == CueClass::ProductionCritical);
  CHECK(classifyClipType("lighting", "lamp-node") == CueClass::ProductionCritical);
  CHECK(classifyClipType("test", "") == CueClass::Decorative);
  CHECK(classifyClipType("log", "") == CueClass::Decorative);

  // ---- parse / names --------------------------------------------------
  CueClass parsed;
  CHECK(parseClass("decorative", parsed) && parsed == CueClass::Decorative);
  CHECK(parseClass("production-critical", parsed) && parsed == CueClass::ProductionCritical);
  CHECK(parseClass("production", parsed) && parsed == CueClass::ProductionCritical);
  CHECK(parseClass("safety-critical", parsed) && parsed == CueClass::SafetyCritical);
  CHECK(parseClass("safety", parsed) && parsed == CueClass::SafetyCritical);
  CHECK(!parseClass("urgent", parsed));
  CHECK(!parseClass("", parsed));
  CHECK(!strcmp(className(CueClass::Decorative), "decorative"));
  CHECK(!strcmp(className(CueClass::ProductionCritical), "production-critical"));
  CHECK(!strcmp(className(CueClass::SafetyCritical), "safety-critical"));

  // ---- retries ---------------------------------------------------------
  CHECK(maxRetries(CueClass::Decorative) == 2);
  CHECK(maxRetries(CueClass::ProductionCritical) == 3);
  CHECK(maxRetries(CueClass::SafetyCritical) == 0);

  // ---- failure decisions (the settled pixel-receipt question) ---------
  // Missing pixel receipt: decorative -> continue, never abort.
  CHECK(decideFailure(CueClass::Decorative, FailureKind::ReceiptTimeout) == FailureAction::Continue);
  CHECK(decideFailure(CueClass::Decorative, FailureKind::NodeLoss) == FailureAction::Continue);
  CHECK(decideFailure(CueClass::Decorative, FailureKind::Rejected) == FailureAction::Continue);
  // Foreground audio unverified: production -> controlled stop.
  CHECK(decideFailure(CueClass::ProductionCritical, FailureKind::ReceiptTimeout) == FailureAction::ControlledStop);
  CHECK(decideFailure(CueClass::ProductionCritical, FailureKind::NodeLoss) == FailureAction::ControlledStop);
  CHECK(decideFailure(CueClass::ProductionCritical, FailureKind::OfflineAtStart) == FailureAction::ControlledStop);
  // MOSFET / ESTOP pixel failure: safety -> fail-safe immediately.
  CHECK(decideFailure(CueClass::SafetyCritical, FailureKind::ReceiptTimeout) == FailureAction::FailSafe);
  CHECK(decideFailure(CueClass::SafetyCritical, FailureKind::NodeLoss) == FailureAction::FailSafe);
  CHECK(decideFailure(CueClass::SafetyCritical, FailureKind::Rejected) == FailureAction::FailSafe);
  // Node-loss ESTOP streak: only production counts; decorative never does.
  CHECK(!countsTowardNodeLossEstop(CueClass::Decorative));
  CHECK(countsTowardNodeLossEstop(CueClass::ProductionCritical));
  CHECK(!countsTowardNodeLossEstop(CueClass::SafetyCritical));  // escalates directly
  // Declaration rules: upgrades allowed, safety downgrade forbidden.
  CHECK(declarationAllowed(CueClass::ProductionCritical, CueClass::Decorative));
  CHECK(declarationAllowed(CueClass::SafetyCritical, CueClass::Decorative));
  CHECK(declarationAllowed(CueClass::SafetyCritical, CueClass::SafetyCritical));
  CHECK(!declarationAllowed(CueClass::Decorative, CueClass::SafetyCritical));
  CHECK(!declarationAllowed(CueClass::ProductionCritical, CueClass::SafetyCritical));

  // ---- 2. Retry deduplication -----------------------------------------
  {
    CueDedup dedup;
    // Unsequenced (local/manual) commands always execute.
    CHECK(dedup.shouldExecute(0, "PIXEL:START") == DedupResult::Execute);
    CHECK(dedup.shouldExecute(0, "PIXEL:START") == DedupResult::Execute);
    // First sight executes.
    CHECK(dedup.shouldExecute(7, "AUDIO:NODE:PLAY:roar.wav") == DedupResult::Execute);
    // Duplicate sequence delivered twice (lost ACK -> sender retries):
    // second delivery is a Duplicate, must NOT execute again.
    CHECK(dedup.shouldExecute(7, "AUDIO:NODE:PLAY:roar.wav") == DedupResult::Duplicate);
    CHECK(dedup.shouldExecute(7, "AUDIO:NODE:PLAY:roar.wav") == DedupResult::Duplicate);
    // Same seq, different command: stale replay, never execute.
    CHECK(dedup.shouldExecute(7, "AUDIO:NODE:STOP") == DedupResult::Stale);
    // Older seq after newer ones: stale.
    CHECK(dedup.shouldExecute(8, "AUDIO:NODE:STOP:roar.wav") == DedupResult::Execute);
    CHECK(dedup.shouldExecute(7, "AUDIO:NODE:PLAY:roar.wav") == DedupResult::Duplicate);
    CHECK(dedup.shouldExecute(6, "AUDIO:NODE:PLAY:old.wav") == DedupResult::Stale);
    // Retry-after-timeout: a fresh seq executes once, its retry duplicates.
    CHECK(dedup.shouldExecute(9, "MOSFET:NODE:MOSFET-01:OUT:1:PULSE:25:500") == DedupResult::Execute);
    CHECK(dedup.shouldExecute(9, "MOSFET:NODE:MOSFET-01:OUT:1:PULSE:25:500") == DedupResult::Duplicate);
    // Sequence wraparound: UINT32_MAX then 1 is newer, not stale.
    CueDedup wrap;
    CHECK(wrap.shouldExecute(0xFFFFFFFFu, "PIXEL:START") == DedupResult::Execute);
    CHECK(wrap.shouldExecute(1, "PIXEL:STOP") == DedupResult::Execute);
    CHECK(wrap.shouldExecute(0xFFFFFFFFu, "PIXEL:START") == DedupResult::Duplicate);
    // Ring still remembers after 32 distinct seqs? The oldest falls out
    // of the ring and is then Stale via the high-water mark, never executed.
    CueDedup ring;
    CHECK(ring.shouldExecute(100, "PIXEL:START") == DedupResult::Execute);
    for (uint32_t s = 101; s <= 132; ++s) {
      CHECK(ring.shouldExecute(s, "PIXEL:SEGMENT:0:RANGE:0:10") == DedupResult::Execute);
    }
    CHECK(ring.shouldExecute(100, "PIXEL:START") == DedupResult::Stale);
    CHECK(ring.shouldExecute(132, "PIXEL:SEGMENT:0:RANGE:0:10") == DedupResult::Duplicate);
  }
  {
    // Sender-side retry pacing: bounded, 500 ms apart, then exhausted.
    CueRetry retry;
    retry.begin(maxRetries(CueClass::ProductionCritical), 1000);
    CHECK(!retry.exhausted());
    CHECK(retry.attemptsRemaining() == 3);
    CHECK(!retry.retryDue(1200));   // too soon
    CHECK(retry.retryDue(1500));    // 500 ms elapsed
    retry.noteRetry(1500);
    CHECK(retry.attemptsRemaining() == 2);
    retry.noteRetry(2000);
    CHECK(retry.attemptsRemaining() == 1);
    retry.noteRetry(2500);
    CHECK(retry.exhausted());
    CHECK(!retry.retryDue(10000));
    CHECK(retry.attemptsRemaining() == 0);
    // Safety cues: no retries at all.
    CueRetry safe;
    safe.begin(maxRetries(CueClass::SafetyCritical), 1000);
    CHECK(safe.exhausted());
    CHECK(!safe.retryDue(2000));
    // Decorative: 2 retries = 3 attempts total.
    CueRetry deco;
    deco.begin(maxRetries(CueClass::Decorative), 0);
    deco.noteRetry(500);
    deco.noteRetry(1000);
    CHECK(deco.exhausted());
  }

  // ---- 3. Remote show clock -------------------------------------------
  {
    ShowClock clock;
    CHECK(!clock.synced);
    CHECK(clock.now(5000) == 0);  // unknown before first sync
    char wire[32];
    CHECK(ShowClock::format(wire, sizeof(wire), "CLOCK", 12345));
    CHECK(!strcmp(wire, "SHOW:CLOCK:12345"));
    CHECK(ShowClock::format(wire, sizeof(wire), "PAUSE", 7000));
    CHECK(!strcmp(wire, "SHOW:PAUSE:7000"));
    uint32_t t = 0;
    CHECK(ShowClock::parseShowTime("SHOW:PAUSE:7000", "SHOW:PAUSE:", &t) && t == 7000);
    CHECK(!ShowClock::parseShowTime("SHOW:PAUSE:7x00", "SHOW:PAUSE:", &t));
    CHECK(!ShowClock::parseShowTime("SHOW:PAUSE:", "SHOW:PAUSE:", &t));
    CHECK(!ShowClock::parseShowTime("SHOW:PAUSE:4294967296", "SHOW:PAUSE:", &t));

    // Sync + wall-clock advance: show time tracks, not wall time.
    CHECK(clock.apply("SHOW:CLOCK:10000", 20000, false));
    CHECK(clock.synced && !clock.paused);
    CHECK(clock.now(20500) == 10500);
    CHECK(clock.now(22000) == 12000);

    // Pause freezes the show time; wall time keeps moving.
    CHECK(clock.apply("SHOW:PAUSE:12000", 22000, false));
    CHECK(clock.paused);
    CHECK(clock.now(23000) == 12000);
    CHECK(clock.now(28000) == 12000);  // frozen for 6 s of wall time
    // A repeated PAUSE (lost ACK) is idempotent, still frozen.
    CHECK(clock.apply("SHOW:PAUSE:12000", 28000, false));
    CHECK(clock.now(29000) == 12000);

    // Resume continues from the frozen show time, not wall time.
    CHECK(clock.apply("SHOW:RESUME:12000", 30000, false));
    CHECK(!clock.paused);
    CHECK(clock.now(30500) == 12500);  // 500 ms after resume, not 6500
    CHECK(clock.now(31000) == 13000);
    // A repeated RESUME is a harmless no-op.
    CHECK(clock.apply("SHOW:RESUME:13000", 31000, false));
    CHECK(clock.now(31500) == 13500);

    // Emergency lockout: pause/resume refused while emergency active.
    CHECK(!clock.apply("SHOW:PAUSE:14000", 32000, true));
    CHECK(!clock.paused);
    CHECK(!clock.apply("SHOW:CLOCK:15000", 32000, true));  // no sync under ESTOP
    CHECK(clock.now(32500) == 14500);  // clock kept advancing, not synced

    // ESTOP while paused latches: resume stays refused after clear.
    CHECK(clock.apply("SHOW:PAUSE:14500", 32500, false));
    CHECK(clock.paused);
    clock.onEmergency(33000);
    CHECK(clock.estopWhilePaused);
    CHECK(clock.now(40000) == 14500);  // still frozen under ESTOP
    clock.onEmergencyCleared();
    CHECK(!clock.apply("SHOW:RESUME:14500", 41000, false));  // must not resume
    CHECK(clock.paused);
    CHECK(clock.now(42000) == 14500);
    // Only a fresh show clears the latch.
    CHECK(clock.apply("SHOW:CLOCK:0", 43000, false));
    CHECK(!clock.paused && !clock.estopWhilePaused);
    CHECK(clock.now(43500) == 500);
    // A plain emergency (not while paused) does not latch the pause.
    clock.onEmergency(44000);
    clock.onEmergencyCleared();
    CHECK(clock.apply("SHOW:PAUSE:1000", 44500, false));
    CHECK(clock.apply("SHOW:RESUME:1000", 45000, false));
    CHECK(!clock.paused);
  }

  // ---- 4. MOSFET engine pause/resume shifts deadlines -----------------
  {
    // The pure engine gains pause/resume in protocol/showduino_mosfet_engine.h:
    // a fade in progress must continue from its frozen level, and a pulse
    // must not expire while paused.
    ShowduinoMosfetEngine eng;
    uint8_t levels[4] = {};
    // writeFn is null: engine still tracks levels internally.
    showduino_mosfet_engine_begin(&eng, nullptr);
    CHECK(showduino_mosfet_engine_fade(&eng, 1, 100, 1000, 1000) != 0);
    showduino_mosfet_engine_tick(&eng, 1500);  // halfway: level 50
    showduino_mosfet_engine_levels(&eng, levels);
    CHECK(levels[0] == 50);
    showduino_mosfet_engine_pause(&eng, 1500);
    showduino_mosfet_engine_tick(&eng, 9000);  // wall time runs on, frozen
    showduino_mosfet_engine_levels(&eng, levels);
    CHECK(levels[0] == 50);  // tick while paused changes nothing
    showduino_mosfet_engine_resume(&eng, 9000);  // 7500 ms paused
    showduino_mosfet_engine_tick(&eng, 9500);    // 500 ms after resume
    showduino_mosfet_engine_levels(&eng, levels);
    CHECK(levels[0] == 100);  // fade completed on show time, not wall time
    // Pulse: deadline shifts by the paused duration.
    CHECK(showduino_mosfet_engine_pulse(&eng, 2, 80, 1000, 10000) != 0);
    showduino_mosfet_engine_pause(&eng, 10500);
    showduino_mosfet_engine_tick(&eng, 20000);  // would have expired at 11000
    showduino_mosfet_engine_levels(&eng, levels);
    CHECK(levels[1] == 80);  // still on: pulse frozen
    showduino_mosfet_engine_resume(&eng, 20000);
    showduino_mosfet_engine_tick(&eng, 20499);  // 499 ms of show time left
    showduino_mosfet_engine_levels(&eng, levels);
    CHECK(levels[1] == 80);
    showduino_mosfet_engine_tick(&eng, 20500);
    showduino_mosfet_engine_levels(&eng, levels);
    CHECK(levels[1] == 0);  // expires on show time
  }

  printf("PASS: cue policy (%d checks): classes, retries, failure actions, "
         "dedup (duplicate / ACK-loss / retry-after-timeout / stale / wrap), "
         "show clock (freeze / resume / sync / ESTOP lockout), MOSFET pause\n",
         checks);
  return 0;
}
