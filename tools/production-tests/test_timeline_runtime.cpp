#include <cstdio>
#include <cstring>

#include "ShowRuntimeOwner.h"

uint32_t gShowduinoTestMillis = 0;
ShowduinoTestSerial Serial;

static int failures = 0;
static int dispatchCount = 0;
static char lastCommand[64] = {};

static void expect(bool condition, const char *name) {
  std::printf("%s  %s\n", condition ? "PASS" : "FAIL", name);
  if (!condition) ++failures;
}

static void dispatch(const char *command) {
  ++dispatchCount;
  std::strncpy(lastCommand, command, sizeof(lastCommand) - 1);
}

static void loadTwoCueTimeline(ShowRuntimeOwner &owner, ShowEngineState &legacy,
                               const char *name) {
  expect(owner.handleTlBegin(false), "begin staged timeline load");
  expect(owner.handleTlCue(0, "INTERNAL:TEST:first:start"), "stage first cue");
  expect(owner.handleTlCue(1000, "INTERNAL:TEST:second:end"), "stage second cue");
  expect(owner.handleTlEnd(gShowduinoTestMillis, &legacy, name, false),
         "commit staged timeline");
}


static bool audioReady = false;
static int resets = 0;
static char resetReason[40] = {};
static char lastReply[96] = {};
static bool cueReady(const char *cmd, char *reason, size_t cap) {
  if (std::strncmp(cmd, "AUDIO:NODE:", 11) == 0 && !audioReady) {
    std::snprintf(reason, cap, "NODE_NOT_READY:AUDIO");
    return false;
  }
  return true;
}
static void resetOutputs(const char *reason) {
  ++resets;
  std::snprintf(resetReason, sizeof(resetReason), "%s", reason);
}
static void reply(const char *line) {
  std::snprintf(lastReply, sizeof(lastReply), "%s", line);
}
static void testReadinessAndShutdown() {
  ShowRuntimeOwner owner;
  ShowEngineState legacy;
  owner.begin(reply);
  owner.setOutputHooks(cueReady, resetOutputs);
  owner.bootToIdle();
  loadTwoCueTimeline(owner, legacy, "Local only");
  expect(owner.handleRun(gShowduinoTestMillis, &legacy), "local timeline starts with optional audio offline");
  expect(!owner.handleRun(gShowduinoTestMillis, &legacy), "duplicate start cannot restart active clock");
  expect(!owner.handleTlBegin(false), "active show rejects replacement load");
  owner.handleStop(gShowduinoTestMillis, &legacy);
  expect(std::strcmp(resetReason, "SHOW_STOP") == 0, "normal stop invokes shutdown");
  expect(owner.handleTlBegin(false), "begin audio timeline");
  expect(owner.handleTlCue(0, "AUDIO:NODE:PLAY:test.wav"), "stage audio cue");
  expect(owner.handleTlCue(1000, "AUDIO:NODE:STOP"), "stage stop cue");
  expect(owner.handleTlEnd(gShowduinoTestMillis, &legacy, "Audio", false), "commit audio timeline");
  const int before = resets;
  expect(!owner.handleRun(gShowduinoTestMillis, &legacy), "required offline audio blocks start");
  expect(owner.rt.state == SHOW_STATE_SHOW_LOADED && owner.timeline.state() == TimelinePlayState::Stopped,
         "rejected start leaves timeline and state unchanged");
  expect(resets == before && std::strcmp(lastReply, "SHOW:START:REJECTED:NODE_NOT_READY:AUDIO") == 0,
         "preflight reports missing node without resetting outputs");
  audioReady = true;
  expect(owner.handleTlBegin(false), "begin unfinished replacement");
  expect(!owner.handleRun(gShowduinoTestMillis, &legacy), "open upload blocks start");
  owner.abortTimelineLoad();
  expect(owner.handleRun(gShowduinoTestMillis, &legacy), "ready audio allows start");
  expect(std::strcmp(resetReason, "SHOW_START") == 0, "fresh start resets outputs");
  owner.handlePause(gShowduinoTestMillis, &legacy);
  audioReady = false;
  expect(!owner.handleResume(gShowduinoTestMillis, &legacy), "offline audio blocks resume");
  audioReady = true;
  const int beforeResume = resets;
  expect(owner.handleResume(gShowduinoTestMillis, &legacy), "ready audio allows resume");
  expect(resets == beforeResume, "resume does not clear active outputs");
  gShowduinoTestMillis += 1000;
  owner.service(gShowduinoTestMillis, &legacy);
  expect(owner.rt.state == SHOW_STATE_FINISHED && std::strcmp(resetReason, "SHOW_FINISHED") == 0,
         "natural completion invokes shutdown");
  expect(owner.handleRun(gShowduinoTestMillis, &legacy), "repeat performance starts");
  expect(std::strcmp(resetReason, "SHOW_START") == 0, "repeat starts with clean outputs");
  owner.onEmergencyStop(gShowduinoTestMillis, &legacy);
  const int beforeEmergencyStop = resets;
  owner.handleStop(gShowduinoTestMillis, &legacy);
  expect(resets == beforeEmergencyStop, "stop during emergency preserves emergency output override");
  owner.onEmergencyCleared(gShowduinoTestMillis, &legacy);
  expect(owner.handleUnload(gShowduinoTestMillis, &legacy), "unload after clear");
  expect(std::strcmp(resetReason, "PRODUCTION_UNLOAD") == 0, "unload invokes shutdown");
}

static ShowRuntimeOwner *faultOwner = nullptr;
static ShowEngineState *faultLegacy = nullptr;
static int faultDispatches = 0;
static void failDuringDispatch(const char *) {
  ++faultDispatches;
  faultOwner->failActiveShow("SIMULATED_CUE_FAILURE", gShowduinoTestMillis, faultLegacy);
}
static void testActiveFailure() {
  ShowRuntimeOwner owner;
  ShowEngineState legacy;
  owner.begin(reply);
  owner.setOutputHooks(cueReady, resetOutputs);
  owner.bootToIdle();
  audioReady = true;
  expect(owner.handleTlBegin(false), "begin dependency failure test");
  expect(owner.handleTlCue(0, "AUDIO:NODE:PLAY:test.wav"), "stage required audio");
  expect(owner.handleTlCue(1000, "AUDIO:NODE:STOP"), "stage audio stop");
  expect(owner.handleTlEnd(gShowduinoTestMillis, &legacy, "Fault", false), "load dependency test");
  expect(owner.handleRun(gShowduinoTestMillis, &legacy), "start dependency test");
  audioReady = false;
  gShowduinoTestMillis += 250;
  owner.service(gShowduinoTestMillis, &legacy);
  expect(owner.rt.state == SHOW_STATE_ERROR && owner.rt.aborted &&
         owner.timeline.state() == TimelinePlayState::Stopped, "active node loss aborts and stops timeline");
  expect(std::strcmp(resetReason, "CUE_DELIVERY_FAILED") == 0, "node loss resets normal outputs");
  expect(!owner.handleResume(gShowduinoTestMillis, &legacy), "fault cannot auto-resume");
  owner.handleStop(gShowduinoTestMillis, &legacy);
  audioReady = true;
  expect(owner.handleTlBegin(false), "begin simultaneous cue fault test");
  expect(owner.handleTlCue(0, "INTERNAL:TEST:first"), "first simultaneous cue");
  expect(owner.handleTlCue(0, "INTERNAL:TEST:second"), "second simultaneous cue");
  expect(owner.handleTlEnd(gShowduinoTestMillis, &legacy, "Same time", false), "load simultaneous cues");
  faultOwner = &owner; faultLegacy = &legacy; faultDispatches = 0;
  owner.setDispatch(failDuringDispatch);
  expect(owner.handleRun(gShowduinoTestMillis, &legacy), "start simultaneous cues");
  owner.service(gShowduinoTestMillis, &legacy);
  expect(faultDispatches == 1 && owner.rt.state == SHOW_STATE_ERROR,
         "abort inside dispatch prevents later due cues and FINISHED transition");
  owner.onEmergencyStop(gShowduinoTestMillis, &legacy);
  const int previousResets = resets;
  expect(!owner.failActiveShow("LATE_FAILURE", gShowduinoTestMillis, &legacy) &&
         resets == previousResets && owner.rt.state == SHOW_STATE_EMERGENCY_STOP,
         "late delivery failure cannot override emergency latch");
  faultOwner = nullptr; faultLegacy = nullptr;
}

static void testFailedLoadIndication() {
  // AUD-M09: a failed or aborted load leaves a visible indication
  // (flag + reason + rt.lastError + serial log) instead of silently
  // leaving the previous production loaded. The indication never blocks
  // START: after an abort the previously loaded production still runs.
  // NOTE (integration): WS1's version rejects an over-long cue here;
  // main has no M04 length validation (AddMemoryCue truncates), so the
  // rejected cue is an empty command, which main's staging buffer does
  // refuse. The M09 recording path under test is identical.
  ShowRuntimeOwner owner;
  ShowEngineState legacy;
  owner.begin(reply);
  owner.setOutputHooks(cueReady, resetOutputs);
  owner.bootToIdle();
  audioReady = true;
  expect(!owner.timelineLoadFailed(), "no load failure before any load");
  expect(owner.handleTlBegin(false), "begin load that drops a cue");
  expect(owner.handleTlCue(0, "INTERNAL:TEST:good"), "stage a good cue");
  expect(!owner.handleTlCue(100, ""), "empty cue is rejected mid-load");
  expect(owner.timelineLoadFailed(), "rejected cue sets the load-failed flag");
  expect(std::strcmp(owner.timelineLoadFailReason(), "timeline_cue_rejected") == 0,
         "rejected cue records its reason");
  expect(std::strcmp(owner.rt.lastError, "timeline_cue_rejected") == 0,
         "rejected cue is recorded in rt.lastError");
  expect(owner.handleTlEnd(gShowduinoTestMillis, &legacy, "Dropped cue", false),
         "load commits its good cues after a rejection");
  expect(owner.timeline.cueTotal() == 1, "only the good cue is loaded");
  expect(owner.timelineLoadFailed(), "a load that dropped a cue keeps the failure indication");
  expect(owner.handleTlBegin(false), "a new BEGIN clears the failure indication");
  expect(!owner.timelineLoadFailed(), "failure flag is clear on a new load");
  owner.abortTimelineLoad();
  expect(owner.timelineLoadFailed(), "aborted load sets the load-failed flag");
  expect(std::strcmp(owner.timelineLoadFailReason(), "timeline_load_aborted") == 0,
         "aborted load records its reason");
  expect(owner.handleRun(gShowduinoTestMillis, &legacy),
         "START still runs the previously loaded production after an abort");
  owner.handleStop(gShowduinoTestMillis, &legacy);
  expect(owner.handleTlBegin(false), "begin empty load");
  expect(!owner.handleTlEnd(gShowduinoTestMillis, &legacy, "Empty", false),
         "ending an empty load fails");
  expect(owner.timelineLoadFailed(), "failed END sets the load-failed flag");
  expect(std::strcmp(owner.timelineLoadFailReason(), "timeline_load_failed") == 0,
         "failed END records its reason");
  expect(std::strcmp(lastReply, "REJECTED:SHOW:TIMELINE_LOAD_FAILED") == 0,
         "failed END still sends its rejection");
  expect(owner.handleTlBegin(false), "begin clean load");
  expect(owner.handleTlCue(0, "INTERNAL:TEST:clean"), "stage clean cue");
  expect(owner.handleTlEnd(gShowduinoTestMillis, &legacy, "Clean", false), "clean load commits");
  expect(!owner.timelineLoadFailed(), "clean load clears the failure indication");
  expect(owner.handleUnload(gShowduinoTestMillis, &legacy), "unload after clean load");
  expect(!owner.timelineLoadFailed(), "unload leaves no failure indication");
}

// AUD-C01: repeated mid-show node loss escalates to ESTOP.
static int nodeLossEstopCalls = 0;
static void countNodeLossEstop(uint32_t /* nowMs */) { ++nodeLossEstopCalls; }
static void loadAudioTimeline(ShowRuntimeOwner &owner, ShowEngineState &legacy) {
  expect(owner.handleTlBegin(false), "begin node-loss timeline");
  expect(owner.handleTlCue(0, "AUDIO:NODE:PLAY:test.wav"), "stage node-loss audio");
  expect(owner.handleTlCue(1000, "AUDIO:NODE:STOP"), "stage node-loss audio stop");
  expect(owner.handleTlEnd(gShowduinoTestMillis, &legacy, "Loss", false), "commit node-loss timeline");
}
static void testRepeatedNodeLossEstop() {
  ShowRuntimeOwner owner;
  ShowEngineState legacy;
  owner.begin(reply);
  owner.setOutputHooks(cueReady, resetOutputs);
  owner.setNodeLossEstopHook(countNodeLossEstop);
  owner.bootToIdle();
  nodeLossEstopCalls = 0;
  for (int attempt = 1; attempt <= 3; ++attempt) {
    audioReady = true;
    loadAudioTimeline(owner, legacy);
    expect(owner.handleRun(gShowduinoTestMillis, &legacy), "start node-loss show");
    audioReady = false;
    gShowduinoTestMillis += 250;
    owner.service(gShowduinoTestMillis, &legacy);
    expect(owner.rt.state == SHOW_STATE_ERROR && owner.rt.aborted,
           "node loss aborts the show");
    if (attempt < 3) {
      expect(nodeLossEstopCalls == 0 && owner.nodeLossAborts() == (uint8_t)attempt,
             "first aborts count without escalating");
    } else {
      expect(nodeLossEstopCalls == 1 && owner.nodeLossAborts() == 0,
             "third consecutive node-loss abort escalates to ESTOP and resets the count");
    }
    owner.handleStop(gShowduinoTestMillis, &legacy);
  }
  // A show that runs to completion resets the streak.
  audioReady = true;
  loadAudioTimeline(owner, legacy);
  expect(owner.handleRun(gShowduinoTestMillis, &legacy), "start show after losses");
  audioReady = false;
  gShowduinoTestMillis += 250;
  owner.service(gShowduinoTestMillis, &legacy);
  expect(owner.rt.state == SHOW_STATE_ERROR && owner.nodeLossAborts() == 1,
         "one abort after a clean streak counts from zero");
  owner.handleStop(gShowduinoTestMillis, &legacy);
  loadTwoCueTimeline(owner, legacy, "Clean again");
  expect(owner.handleRun(gShowduinoTestMillis, &legacy), "start completing show");
  gShowduinoTestMillis += 2000;
  owner.service(gShowduinoTestMillis, &legacy);
  expect(owner.rt.state == SHOW_STATE_FINISHED && owner.nodeLossAborts() == 0,
         "a completed show resets the node-loss streak");
  expect(nodeLossEstopCalls == 1, "no further ESTOP escalation from a clean run");
  audioReady = true;
}

static void testEmergencyInvalidation() {
  // Round 3: ESTOP interrupting a pause latches RESUME off, and ESTOP
  // interrupting a running show invalidates the performance — RESUME
  // stays refused after the clear in both cases. Clearing returns to
  // safe IDLE; only a deliberate fresh START runs the show again.
  // (Extracted from WS1's testCuePolicy pause block; cue-policy
  // readiness replaced with the plain cueReady hook.)
  ShowRuntimeOwner pauseOwner;
  ShowEngineState legacy;
  pauseOwner.begin(reply);
  pauseOwner.setOutputHooks(cueReady, resetOutputs);
  pauseOwner.bootToIdle();
  loadTwoCueTimeline(pauseOwner, legacy, "Pause");
  expect(pauseOwner.handleRun(gShowduinoTestMillis, &legacy), "start pause show");
  expect(pauseOwner.handlePause(gShowduinoTestMillis, &legacy), "pause the show");
  pauseOwner.onEmergencyStop(gShowduinoTestMillis, &legacy);
  expect(pauseOwner.rt.state == SHOW_STATE_EMERGENCY_STOP, "ESTOP owns state after pause");
  pauseOwner.onEmergencyCleared(gShowduinoTestMillis, &legacy);
  expect(pauseOwner.rt.state == SHOW_STATE_IDLE,
         "clear returns an ESTOP-interrupted pause to safe idle");
  expect(pauseOwner.timeline.state() == TimelinePlayState::Stopped,
         "clear stops the invalidated paused timeline");
  expect(!pauseOwner.handleResume(gShowduinoTestMillis, &legacy),
         "resume refused after ESTOP interrupted a pause");
  expect(std::strcmp(lastReply, "REJECTED:SHOW:ESTOP_INTERRUPTED_PAUSE") == 0,
         "resume refusal names the interrupted pause");
  expect(pauseOwner.handleStop(gShowduinoTestMillis, &legacy), "stop clears the latch");
  expect(pauseOwner.handleRun(gShowduinoTestMillis, &legacy),
         "fresh start works after an ESTOP-interrupted pause");
  pauseOwner.onEmergencyStop(gShowduinoTestMillis, &legacy);
  pauseOwner.onEmergencyCleared(gShowduinoTestMillis, &legacy);
  expect(pauseOwner.rt.state == SHOW_STATE_IDLE,
         "clear returns an ESTOP-interrupted running show to safe idle");
  expect(!pauseOwner.handleResume(gShowduinoTestMillis, &legacy),
         "ESTOP during a running show latches resume off too");
  expect(std::strcmp(lastReply, "REJECTED:SHOW:EMERGENCY_INVALIDATED") == 0,
         "resume refusal after a running show names the invalidated performance");
  expect(pauseOwner.handleRun(gShowduinoTestMillis, &legacy),
         "fresh start works after an ESTOP-interrupted running show");
  pauseOwner.handleStop(gShowduinoTestMillis, &legacy);
}

static void testEmergencyWithNoPerformance() {
  // Round 3: an emergency asserted while nothing is playing invalidates
  // no performance. Clearing returns to SHOW_LOADED (production still
  // selected) or IDLE, and a later show starts and pauses/resumes
  // normally — the invalidation only ever covers an interrupted
  // performance.
  ShowRuntimeOwner owner;
  ShowEngineState legacy;
  owner.begin(reply);
  owner.setOutputHooks(cueReady, resetOutputs);
  owner.bootToIdle();
  loadTwoCueTimeline(owner, legacy, "Idle");
  expect(owner.rt.state == SHOW_STATE_SHOW_LOADED, "production loaded before idle emergency");
  owner.onEmergencyStop(gShowduinoTestMillis, &legacy);
  expect(owner.rt.state == SHOW_STATE_EMERGENCY_STOP, "emergency owns runtime state while idle");
  expect(!owner.performanceInvalidatedByEmergency(),
         "emergency with no active performance invalidates nothing");
  owner.onEmergencyCleared(gShowduinoTestMillis, &legacy);
  expect(owner.rt.state == SHOW_STATE_SHOW_LOADED,
         "clear with no interrupted performance returns to SHOW_LOADED");
  expect(owner.handleRun(gShowduinoTestMillis, &legacy), "show starts normally after an idle emergency");
  expect(owner.handlePause(gShowduinoTestMillis, &legacy), "pause works after an idle emergency");
  expect(owner.handleResume(gShowduinoTestMillis, &legacy),
         "resume works after an idle emergency (no invalidation)");
  owner.handleStop(gShowduinoTestMillis, &legacy);
  expect(owner.rt.state == SHOW_STATE_IDLE, "stop after idle-emergency show returns to IDLE");

  // Same, with no production loaded at all: clear returns to IDLE.
  ShowRuntimeOwner bare;
  bare.begin(reply);
  bare.setOutputHooks(cueReady, resetOutputs);
  bare.bootToIdle();
  bare.onEmergencyStop(gShowduinoTestMillis, &legacy);
  expect(bare.rt.state == SHOW_STATE_EMERGENCY_STOP, "emergency owns runtime state with no production");
  expect(!bare.performanceInvalidatedByEmergency(),
         "emergency with no production invalidates nothing");
  bare.onEmergencyCleared(gShowduinoTestMillis, &legacy);
  expect(bare.rt.state == SHOW_STATE_IDLE, "clear with no production returns to IDLE");
}

int main() {
  testReadinessAndShutdown();
  testActiveFailure();
  testFailedLoadIndication();
  testRepeatedNodeLossEstop();
  testEmergencyInvalidation();
  testEmergencyWithNoPerformance();
  gShowduinoTestMillis = 0;
  ShowRuntimeOwner owner;
  ShowEngineState legacy;
  owner.begin(reply);
  owner.setDispatch(dispatch);
  owner.bootToIdle();
  loadTwoCueTimeline(owner, legacy, "System Test");

  expect(owner.rt.state == SHOW_STATE_SHOW_LOADED, "runtime becomes SHOW_LOADED");
  expect(owner.timeline.cueTotal() == 2, "committed timeline has two cues");
  expect(owner.handleRun(gShowduinoTestMillis, &legacy), "start loaded timeline");
  owner.service(gShowduinoTestMillis, &legacy);
  expect(dispatchCount == 1 && std::strcmp(lastCommand, "INTERNAL:TEST:first:start") == 0,
         "zero-time cue fires on first service");

  gShowduinoTestMillis = 400;
  owner.service(gShowduinoTestMillis, &legacy);
  owner.onEmergencyStop(gShowduinoTestMillis, &legacy);
  expect(owner.rt.state == SHOW_STATE_EMERGENCY_STOP, "emergency owns runtime state");
  expect(owner.timeline.state() == TimelinePlayState::Paused,
         "emergency pauses timeline");
  expect(!owner.handleRun(gShowduinoTestMillis, &legacy),
         "show start is rejected while emergency is active");

  gShowduinoTestMillis = 2000;
  owner.service(gShowduinoTestMillis, &legacy);
  expect(dispatchCount == 1, "paused emergency timeline does not dispatch");
  owner.onEmergencyCleared(gShowduinoTestMillis, &legacy);
  // Round 3: any emergency interruption invalidates the performance.
  // Clearing returns to safe IDLE with the timeline stopped — never to
  // a resumable PAUSED state — and RESUME stays refused.
  expect(owner.rt.state == SHOW_STATE_IDLE,
         "emergency clear returns an interrupted performance to safe idle");
  expect(owner.timeline.state() == TimelinePlayState::Stopped,
         "emergency clear stops the invalidated timeline");
  expect(owner.performanceInvalidatedByEmergency(),
         "emergency during a running show invalidates the performance");
  expect(owner.rt.aborted == 1, "invalidated performance is marked aborted");
  expect(!owner.handleResume(gShowduinoTestMillis, &legacy),
         "resume refused after any emergency interruption");
  expect(std::strcmp(lastReply, "REJECTED:SHOW:EMERGENCY_INVALIDATED") == 0,
         "resume refusal names the invalidated performance");
  expect(dispatchCount == 1, "refused resume dispatches nothing");

  // Only a deliberate new START runs the production again, from the
  // beginning; the aborted flag clears with the new performance.
  expect(owner.handleRun(gShowduinoTestMillis, &legacy),
         "deliberate new start runs an invalidated production from the beginning");
  expect(!owner.performanceInvalidatedByEmergency(),
         "fresh start clears the invalidation");
  expect(owner.rt.aborted == 0, "fresh start clears the aborted flag");
  gShowduinoTestMillis = 2600;
  owner.service(gShowduinoTestMillis, &legacy);
  expect(dispatchCount == 2, "fresh start re-fires the first cue");
  expect(owner.rt.state == SHOW_STATE_RUNNING, "fresh start is running, not finished");
  gShowduinoTestMillis = 3600;
  owner.service(gShowduinoTestMillis, &legacy);
  expect(dispatchCount == 3, "remaining cue fires on the fresh run");
  expect(owner.rt.state == SHOW_STATE_FINISHED, "runtime reaches FINISHED");

  owner.handleStop(gShowduinoTestMillis, &legacy);
  expect(owner.rt.state == SHOW_STATE_IDLE, "stop returns runtime to IDLE");

  loadTwoCueTimeline(owner, legacy, "Original");
  expect(owner.handleTlBegin(false), "begin replacement transaction");
  expect(owner.handleTlCue(0, "INTERNAL:TEST:new:new"), "stage replacement cue");
  owner.abortTimelineLoad();
  expect(owner.timeline.cueTotal() == 2, "aborted replacement preserves active timeline");
  expect(std::strcmp(owner.timeline.currentShowName(), "Original") == 0,
         "aborted replacement preserves production name");

  expect(owner.handleRun(gShowduinoTestMillis, &legacy),
         "start original timeline for emergency-stop test");
  owner.onEmergencyStop(gShowduinoTestMillis, &legacy);
  expect(!owner.handleUnload(gShowduinoTestMillis, &legacy),
         "unload is rejected while emergency owns runtime");
  expect(owner.handleStop(gShowduinoTestMillis, &legacy),
         "safe stop remains available during emergency");
  expect(owner.timeline.state() == TimelinePlayState::Stopped &&
             owner.rt.state == SHOW_STATE_EMERGENCY_STOP,
         "safe stop halts playback without clearing emergency latch");
  owner.onEmergencyCleared(gShowduinoTestMillis, &legacy);
  // Round 3: clear after a safe stop still returns to safe IDLE (the
  // performance was invalidated), but the production stays loaded so a
  // deliberate new START can run it from the beginning.
  expect(owner.rt.state == SHOW_STATE_IDLE,
         "emergency clear after safe stop returns to safe idle");
  expect(owner.timeline.cueTotal() == 2 &&
             std::strcmp(owner.timeline.currentShowName(), "Original") == 0,
         "emergency clear after safe stop leaves production loaded");

  expect(owner.handleUnload(gShowduinoTestMillis, &legacy), "unload idle production");
  expect(owner.timeline.cueTotal() == 0 && owner.rt.showName[0] == '\0',
         "unload clears timeline and production identity");
  owner.service(gShowduinoTestMillis, &legacy);
  expect(owner.rt.showName[0] == '\0',
         "runtime service does not restore an unloaded production name");
  expect(!owner.handleRun(gShowduinoTestMillis, &legacy),
         "show start is rejected when no timeline is loaded");

  if (failures == 0) {
    std::printf("All timeline/runtime tests passed.\n");
    return 0;
  }
  std::printf("%d timeline/runtime test(s) failed.\n", failures);
  return 1;
}
