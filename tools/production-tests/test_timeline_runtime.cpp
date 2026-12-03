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

int main() {
  testReadinessAndShutdown();
  testActiveFailure();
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
