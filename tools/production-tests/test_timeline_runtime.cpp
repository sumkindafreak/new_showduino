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

// AUD-H24: scene start replays latched state, not foreground audio or pulses.
static char replayedCmds[16][64] = {};
static int replayedCount = 0;
static void recordDispatch(const char *command) {
  if (replayedCount < 16 && command) {
    std::strncpy(replayedCmds[replayedCount], command, sizeof(replayedCmds[0]) - 1);
    replayedCmds[replayedCount][sizeof(replayedCmds[0]) - 1] = '\0';
  }
  ++replayedCount;
}
static bool replayedHas(const char *command) {
  for (int i = 0; i < replayedCount && i < 16; ++i) {
    if (std::strcmp(replayedCmds[i], command) == 0) return true;
  }
  return false;
}
static void testSceneReconstruction() {
  ShowRuntimeOwner owner;
  ShowEngineState legacy;
  owner.begin(reply);
  owner.setOutputHooks(cueReady, resetOutputs);
  owner.setDispatch(recordDispatch);
  owner.bootToIdle();
  audioReady = true;
  replayedCount = 0;
  expect(owner.handleTlBegin(false), "begin scene reconstruction timeline");
  expect(owner.handleTlCue(0, "PIXEL:SEGMENT:0:RANGE:0:10"), "stage pixel segment");
  expect(owner.handleTlCue(0, "PIXEL:FX:CHASE"), "stage pixel effect");
  expect(owner.handleTlCue(0, "PIXEL:COLOR:255:0:0"), "stage pixel colour");
  expect(owner.handleTlCue(0, "PIXEL:START"), "stage pixel start");
  expect(owner.handleTlCue(500, "MOSFET:NODE:MOSFET-01:OUT:1:LEVEL:80"), "stage latched mosfet");
  expect(owner.handleTlCue(1000, "AUDIO:NODE:PLAY:test.wav"), "stage foreground audio");
  expect(owner.handleTlCue(1500, "AUDIO:NODE:VOLUME:60"), "stage audio volume");
  expect(owner.handleTlCue(2000, "MOSFET:NODE:MOSFET-01:OUT:2:FADE:90:1000"), "stage mosfet fade");
  expect(owner.handleTlCue(2500, "MOSFET:NODE:MOSFET-01:OUT:1:PULSE:100:500"), "stage mosfet pulse");
  expect(owner.handleTlCue(3000, "LAMP:NODE:IGNITE"), "stage lamp ignite");
  expect(owner.handleTlCue(3500, "INTERNAL:LOG:marker:SCENE Act Two"), "stage scene marker");
  expect(owner.handleTlCue(4000, "INTERNAL:TEST:end"), "stage tail cue");
  expect(owner.handleTlEnd(gShowduinoTestMillis, &legacy, "Scene", false), "commit scene timeline");
  expect(owner.handleStartScene(3500, gShowduinoTestMillis, &legacy,
                                owner.sceneFingerprint(), owner.rt.revision),
         "scene start at marker succeeds");
  expect(replayedCount == 8, "scene rebuild replays exactly the latched cues");
  expect(replayedHas("PIXEL:SEGMENT:0:RANGE:0:10") && replayedHas("PIXEL:FX:CHASE") &&
         replayedHas("PIXEL:COLOR:255:0:0") && replayedHas("PIXEL:START"),
         "scene rebuild replays pixel segment state");
  expect(replayedHas("MOSFET:NODE:MOSFET-01:OUT:1:LEVEL:80"),
         "scene rebuild replays latched mosfet level");
  expect(replayedHas("AUDIO:NODE:VOLUME:60"), "scene rebuild replays audio volume");
  expect(replayedHas("MOSFET:NODE:MOSFET-01:OUT:2:LEVEL:90"),
         "scene rebuild turns a fade into its target level");
  expect(replayedHas("LAMP:NODE:IGNITE"), "scene rebuild replays lamp ignite");
  expect(!replayedHas("AUDIO:NODE:PLAY:test.wav"),
         "scene rebuild does not restart foreground audio");
  expect(!replayedHas("MOSFET:NODE:MOSFET-01:OUT:1:PULSE:100:500"),
         "scene rebuild does not replay a transient pulse");
  expect(!replayedHas("INTERNAL:LOG:marker:SCENE Act Two"),
         "scene rebuild does not replay the marker itself");
  expect(owner.timeline.CurrentTime() == 3500, "scene start jumps the clock to the marker");
  expect(owner.rt.state == SHOW_STATE_RUNNING, "scene start runs the show");
  audioReady = true;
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

// Round-2 cue policy: decorative failures continue, production failures
// abort and count toward the node-loss ESTOP streak, safety failures
// escalate to ESTOP immediately, and an ESTOP that interrupts a pause
// latches RESUME off. Also: a replayed SHOW:TL:C line never appends
// a second cue (B-CUE-4).
static bool policyPixelReady = true;
static bool policyMosfetReady = true;
static bool policyAudioReady = true;
static bool policyCueReady(const char *cmd, char *reason, size_t cap) {
  if (std::strncmp(cmd, "PIXEL:", 6) == 0 && !policyPixelReady) {
    std::snprintf(reason, cap, "NODE_NOT_READY:PIXEL");
    return false;
  }
  if (std::strncmp(cmd, "MOSFET:", 7) == 0 && !policyMosfetReady) {
    std::snprintf(reason, cap, "NODE_NOT_READY:MOSFET");
    return false;
  }
  if (std::strncmp(cmd, "AUDIO:NODE:", 11) == 0 && !policyAudioReady) {
    std::snprintf(reason, cap, "NODE_NOT_READY:AUDIO");
    return false;
  }
  return true;
}
static void testCuePolicy() {
  gShowduinoTestMillis = 10000;
  policyPixelReady = false;
  policyMosfetReady = false;
  policyAudioReady = true;
  ShowRuntimeOwner owner;
  ShowEngineState legacy;
  owner.begin(reply);
  owner.setOutputHooks(policyCueReady, resetOutputs);
  owner.bootToIdle();
  expect(owner.handleTlBegin(false), "begin cue-policy timeline");
  expect(owner.handleTlCue(0, "PIXEL:START"), "stage pixel cue");
  expect(owner.handleTlCue(0, "PIXEL:START"), "replayed pixel cue accepted");
  expect(owner.handleTlCue(0, "PIXEL:FX:CHASE"), "same-time different pixel cue kept");
  expect(owner.handleTlCue(1000, "AUDIO:NODE:PLAY:test.wav"), "stage audio cue");
  expect(owner.handleTlCue(2000, "MOSFET:NODE:MOSFET-01:OUT:1:LEVEL:80"), "stage mosfet cue");
  expect(owner.handleTlCue(60000, "INTERNAL:TEST:tail"), "stage far-future tail cue");
  expect(owner.handleTlEnd(gShowduinoTestMillis, &legacy, "Policy", false),
         "commit cue-policy timeline");
  expect(owner.timeline.cueTotal() == 5,
         "duplicate staged cue is not appended (retry dedup at load)");
  // Preflight: the decorative pixel node being down does not block the
  // start, but the safety MOSFET node does.
  expect(!owner.handleRun(gShowduinoTestMillis, &legacy),
         "safety-critical node offline refuses the start");
  expect(std::strcmp(lastReply, "SHOW:START:REJECTED:NODE_NOT_READY:MOSFET") == 0,
         "start refusal names the safety node");
  policyMosfetReady = true;
  expect(owner.handleRun(gShowduinoTestMillis, &legacy),
         "start proceeds with only a decorative node offline");
  expect(owner.rt.state == SHOW_STATE_RUNNING, "policy show is running");
  // Mid-show decorative loss: logged once, show continues, no streak.
  gShowduinoTestMillis = 10250;
  owner.service(gShowduinoTestMillis, &legacy);
  expect(owner.rt.state == SHOW_STATE_RUNNING, "decorative node loss does not abort");
  expect(std::strcmp(lastReply, "SHOW:CUE:FAILED:DECORATIVE:NODE_NOT_READY:PIXEL") == 0,
         "decorative loss is reported to the operator");
  expect(owner.nodeLossAborts() == 0, "decorative loss never counts toward ESTOP");
  lastReply[0] = '\0';
  gShowduinoTestMillis = 10500;
  owner.service(gShowduinoTestMillis, &legacy);
  expect(owner.rt.state == SHOW_STATE_RUNNING && lastReply[0] == '\0',
         "decorative loss is reported once, not every check");
  // Mid-show production loss: controlled stop, counts toward the streak.
  policyAudioReady = false;
  gShowduinoTestMillis = 10750;
  owner.service(gShowduinoTestMillis, &legacy);
  expect(owner.rt.state == SHOW_STATE_ERROR && owner.rt.aborted,
         "production-critical node loss aborts the show");
  expect(owner.nodeLossAborts() == 1, "production loss counts toward the ESTOP streak");
  owner.handleStop(gShowduinoTestMillis, &legacy);

  // Safety loss escalates to ESTOP immediately — no 3-abort wait.
  nodeLossEstopCalls = 0;
  policyMosfetReady = true;
  policyAudioReady = true;
  ShowRuntimeOwner safeOwner;
  safeOwner.begin(reply);
  safeOwner.setOutputHooks(policyCueReady, resetOutputs);
  safeOwner.setNodeLossEstopHook(countNodeLossEstop);
  safeOwner.bootToIdle();
  expect(safeOwner.handleTlBegin(false), "begin safety-loss timeline");
  expect(safeOwner.handleTlCue(0, "MOSFET:NODE:MOSFET-01:OUT:1:LEVEL:80"), "stage safety cue");
  expect(safeOwner.handleTlCue(1000, "INTERNAL:TEST:tail"), "stage safety tail cue");
  expect(safeOwner.handleTlEnd(gShowduinoTestMillis, &legacy, "Safety", false),
         "commit safety-loss timeline");
  expect(safeOwner.handleRun(gShowduinoTestMillis, &legacy), "start safety show");
  policyMosfetReady = false;
  gShowduinoTestMillis += 250;
  safeOwner.service(gShowduinoTestMillis, &legacy);
  expect(safeOwner.rt.state == SHOW_STATE_ERROR,
         "safety-critical node loss aborts the show");
  expect(nodeLossEstopCalls == 1 && safeOwner.nodeLossAborts() == 0,
         "safety-critical node loss escalates to ESTOP immediately");
  safeOwner.handleStop(gShowduinoTestMillis, &legacy);
  policyMosfetReady = true;

  // ESTOP interrupting a pause latches RESUME off; ESTOP interrupting
  // a running show keeps the normal clear-then-resume recovery.
  ShowRuntimeOwner pauseOwner;
  pauseOwner.begin(reply);
  pauseOwner.setOutputHooks(policyCueReady, resetOutputs);
  pauseOwner.bootToIdle();
  loadTwoCueTimeline(pauseOwner, legacy, "Pause");
  expect(pauseOwner.handleRun(gShowduinoTestMillis, &legacy), "start pause show");
  expect(pauseOwner.handlePause(gShowduinoTestMillis, &legacy), "pause the show");
  pauseOwner.onEmergencyStop(gShowduinoTestMillis, &legacy);
  expect(pauseOwner.rt.state == SHOW_STATE_EMERGENCY_STOP, "ESTOP owns state after pause");
  pauseOwner.onEmergencyCleared(gShowduinoTestMillis, &legacy);
  expect(pauseOwner.rt.state == SHOW_STATE_PAUSED, "clear leaves the paused show paused");
  expect(!pauseOwner.handleResume(gShowduinoTestMillis, &legacy),
         "resume refused after ESTOP interrupted a pause");
  expect(std::strcmp(lastReply, "REJECTED:SHOW:ESTOP_INTERRUPTED_PAUSE") == 0,
         "resume refusal names the interrupted pause");
  expect(pauseOwner.handleStop(gShowduinoTestMillis, &legacy), "stop clears the latch");
  expect(pauseOwner.handleRun(gShowduinoTestMillis, &legacy),
         "fresh start works after an ESTOP-interrupted pause");
  pauseOwner.onEmergencyStop(gShowduinoTestMillis, &legacy);
  pauseOwner.onEmergencyCleared(gShowduinoTestMillis, &legacy);
  expect(pauseOwner.handleResume(gShowduinoTestMillis, &legacy),
         "ESTOP during a running show does not latch resume off");
  pauseOwner.handleStop(gShowduinoTestMillis, &legacy);
  policyPixelReady = true;
}
static void testMemoryCueValidation() {
  // AUD-M04: RAM staging rejects what the SD parser rejects — over-long
  // commands and control characters — instead of silently truncating
  // them. An exact duplicate (same time + same command) is NOT rejected:
  // on the RAM path a re-sent cue is the Director's retry after a lost
  // ACK, so it is accepted without appending a second copy (Round-2
  // retry dedup, AUD-C01 / B-CUE-4). The SD parser still rejects
  // duplicates in files; the RAM path must not fail a good upload
  // because its acknowledgement was lost.
  ShowRuntimeOwner owner;
  ShowEngineState legacy;
  owner.begin(reply);
  owner.setOutputHooks(cueReady, resetOutputs);
  owner.bootToIdle();
  audioReady = true;
  expect(owner.handleTlBegin(false), "begin cue-validation load");
  char cmd63[64];
  std::memset(cmd63, 'X', 63);
  cmd63[63] = '\0';
  expect(owner.handleTlCue(0, cmd63), "63-char command stages (fits the 64-byte slot)");
  char cmd64[65];
  std::memset(cmd64, 'X', 64);
  cmd64[64] = '\0';
  expect(!owner.handleTlCue(100, cmd64), "64-char command is rejected, not truncated");
  expect(!owner.handleTlCue(100, "AUDIO:NODE:PLAY:bad\tname.wav"), "tab in a command is rejected");
  expect(!owner.handleTlCue(100, "AUDIO:NODE:PLAY:bad\x01name.wav"), "control character in a command is rejected");
  expect(owner.handleTlCue(1000, "INTERNAL:TEST:once"), "first copy of a cue stages");
  expect(owner.handleTlCue(1000, "INTERNAL:TEST:once"), "exact duplicate is accepted but not appended (retry dedup)");
  expect(owner.handleTlCue(2000, "INTERNAL:TEST:once"), "same command at a different time stages");
  expect(owner.handleTlCue(1000, "INTERNAL:TEST:other"), "different command at the same time stages");
  expect(owner.handleTlEnd(gShowduinoTestMillis, &legacy, "Cue validation", false),
         "load commits after rejections");
  expect(owner.timeline.cueTotal() == 4, "only the four accepted cues are loaded");
}

static void testFailedLoadIndication() {
  // AUD-M09: a failed or aborted load leaves a visible indication
  // (flag + reason + rt.lastError + serial log) instead of silently
  // leaving the previous production loaded. The indication never blocks
  // START: after an abort the previously loaded production still runs.
  ShowRuntimeOwner owner;
  ShowEngineState legacy;
  owner.begin(reply);
  owner.setOutputHooks(cueReady, resetOutputs);
  owner.bootToIdle();
  audioReady = true;
  expect(!owner.timelineLoadFailed(), "no load failure before any load");
  expect(owner.handleTlBegin(false), "begin load that drops a cue");
  expect(owner.handleTlCue(0, "INTERNAL:TEST:good"), "stage a good cue");
  char cmd64[65];
  std::memset(cmd64, 'X', 64);
  cmd64[64] = '\0';
  expect(!owner.handleTlCue(100, cmd64), "over-long cue is rejected mid-load");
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

// AUD-L01: the legacy TL:END acknowledgement certifies content, not just
// count — two timelines with the same cue count but different commands
// must produce different replies.
static char lastTlEndAck[96] = {};
static void replyCaptureAck(const char *line) {
  std::snprintf(lastReply, sizeof(lastReply), "%s", line);
  // handleTlEnd sends the ACK and then broadcasts state, so the ACK must
  // be captured as it passes — lastReply ends up holding the broadcast.
  if (std::strncmp(line, "ACK:SHOW:TL:END:", 16) == 0) {
    std::snprintf(lastTlEndAck, sizeof(lastTlEndAck), "%s", line);
  }
}
static void testLegacyEndAckFingerprints() {
  ShowRuntimeOwner owner;
  ShowEngineState legacy;
  owner.begin(replyCaptureAck);
  owner.setOutputHooks(cueReady, resetOutputs);
  owner.bootToIdle();
  expect(owner.handleTlBegin(false), "begin first fingerprint timeline");
  expect(owner.handleTlCue(0, "INTERNAL:TEST:first:start"), "stage first cue");
  expect(owner.handleTlCue(1000, "INTERNAL:TEST:second:end"), "stage second cue");
  expect(owner.handleTlEnd(gShowduinoTestMillis, &legacy, "First", true),
         "commit first timeline with ack");
  char firstReply[96] = {};
  std::snprintf(firstReply, sizeof(firstReply), "%s", lastTlEndAck);
  char expected[96] = {};
  std::snprintf(expected, sizeof(expected), "ACK:SHOW:TL:END:2:%08x",
                (unsigned)owner.sceneFingerprint());
  expect(std::strcmp(firstReply, expected) == 0,
         "TL:END ack carries the content fingerprint");
  // Same count, different content: the fingerprint must differ.
  expect(owner.handleTlBegin(false), "begin second fingerprint timeline");
  expect(owner.handleTlCue(0, "INTERNAL:TEST:first:start"), "stage same first cue");
  expect(owner.handleTlCue(1000, "INTERNAL:TEST:second:CHANGED"), "stage changed second cue");
  expect(owner.handleTlEnd(gShowduinoTestMillis, &legacy, "Second", true),
         "commit second timeline with ack");
  expect(std::strncmp(lastTlEndAck, "ACK:SHOW:TL:END:2:", 18) == 0 &&
             std::strcmp(lastTlEndAck, firstReply) != 0,
         "same cue count, different content gives a different TL:END ack");
}

int main() {
  testReadinessAndShutdown();
  testActiveFailure();
  testMemoryCueValidation();
  testFailedLoadIndication();
  testSceneReconstruction();
  testRepeatedNodeLossEstop();
  testCuePolicy();
  testLegacyEndAckFingerprints();
  gShowduinoTestMillis = 0;
  ShowRuntimeOwner owner;
  ShowEngineState legacy;
  owner.begin(nullptr);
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
  expect(owner.rt.state == SHOW_STATE_PAUSED,
         "emergency clear does not automatically resume");

  expect(owner.handleResume(gShowduinoTestMillis, &legacy), "operator resumes after clear");
  gShowduinoTestMillis = 2600;
  owner.service(gShowduinoTestMillis, &legacy);
  expect(dispatchCount == 2, "remaining cue fires after explicit resume");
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
  expect(owner.rt.state == SHOW_STATE_SHOW_LOADED,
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
