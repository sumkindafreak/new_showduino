#ifndef SHOW_RUNTIME_OWNER_H
#define SHOW_RUNTIME_OWNER_H

/*
 * Showduino OS — Stage Runtime module (authoritative ShowRuntime).
 * Future OS modules: Timeline, Storage, Communications, Emergency, Logging, Nodes, UI.
 */

#include <Arduino.h>
#include "../../../protocol/showduino_show_runtime.h"
#include "../../../protocol/showduino_cue_policy.h"
#include "../../../protocol/showduino_os_modules.h"
#include "ShowEngineState.h"
#include "TimelineEngine.h"
#include "../../../protocol/showduino_scene_recovery.h"

typedef void (*ShowRuntimeSendFn)(const char *line);

struct ShowRuntimeOwner {
  ShowRuntime rt;
  TimelineEngine timeline;
  ShowRuntimeSendFn sendFn = nullptr;
  uint32_t lastBroadcastMs = 0;
  bool tlLoadOpen = false;
  // AUD-M09: a failed or aborted timeline load used to leave no trace —
  // the next START just ran the previous production (or nothing) with no
  // indication the upload had failed. tlLoadFailed + tlLoadFailReason
  // record the most recent failure; cleared on a new BEGIN, a successful
  // load, or unload. This is an indication only: it never blocks START
  // (after an abort the operator may still run the previously loaded
  // production — the host test pins that). The reason is also written to
  // rt.lastError (field only, no state change: setError() would move the
  // runtime to ERROR mid-load and break the abort-then-start path) and
  // to the serial log. The reason is not on the SHOW:RUNTIME wire line
  // (showduino_show_runtime.h keeps lastError off it) or in /api/system,
  // so surfacing it on the Director/S3 console is follow-up work.
  bool tlLoadFailed = false;
  char tlLoadFailReason[48] = {};
  // AUD-M09: set when a cue is rejected mid-load. A load that commits
  // after dropping a cue still reports the failure — the show would
  // otherwise run short one cue with no indication.
  bool tlLoadCueRejected = false;
  bool timelineLoadFailed() const { return tlLoadFailed; }
  const char *timelineLoadFailReason() const { return tlLoadFailReason; }

  void noteTimelineLoadFailed(const char *reason) {
    tlLoadFailed = true;
    snprintf(tlLoadFailReason, sizeof(tlLoadFailReason), "%s",
             reason ? reason : "timeline_load_failed");
    strncpy(rt.lastError, tlLoadFailReason, sizeof(rt.lastError) - 1);
    rt.lastError[sizeof(rt.lastError) - 1] = '\0';
    Serial.printf("[Runtime] timeline load failed: %s\n", tlLoadFailReason);
  }

  void clearTimelineLoadFailed() {
    tlLoadFailed = false;
    tlLoadFailReason[0] = '\0';
    tlLoadCueRejected = false;
  }
  uint16_t activeFirstCue = 0;
  uint32_t lastDependencyCheckMs = 0;
  // AUD-C01 (repeated-node-loss piece): consecutive mid-show aborts caused
  // by node loss. Reset when a show runs to completion; at
  // kNodeLossEstopAfterAborts the runtime escalates to ESTOP instead of
  // aborting again (hook wired in P4.ino). The threshold is a judgement
  // call for Toby: 3 keeps one transient dropout from latching the whole
  // rig, while a node that drops every show still latches ESTOP promptly.
  static constexpr uint8_t kNodeLossEstopAfterAborts = 3;
  uint8_t nodeLossAbortCount = 0;
  // Round-2 cue policy + pause/resume: set when ESTOP fires while the
  // show is paused. RESUME stays rejected until a fresh start or stop
  // clears it — an emergency clear must never resume the show.
  bool estopInterruptedPause = false;
  // Cue indices (first 64) whose decorative failure was already
  // reported, so the 250 ms dependency re-check does not spam the
  // Director with the same dead pixel cue. Cues past 64 report on
  // every scan (logged, not fatal) — the mask is a spam guard, not a
  // correctness mechanism.
  uint64_t decorativeReportedMask = 0;
  using NodeLossEstopFn = void (*)(uint32_t nowMs);
  NodeLossEstopFn nodeLossEstopFn = nullptr;
  void setNodeLossEstopHook(NodeLossEstopFn fn) { nodeLossEstopFn = fn; }
  uint8_t nodeLossAborts() const { return nodeLossAbortCount; }
  using CueReadyFn = bool (*)(const char *, char *, size_t);
  using ResetOutputsFn = void (*)(const char *);
  CueReadyFn cueReadyFn = nullptr;
  ResetOutputsFn resetOutputsFn = nullptr;

  void setOutputHooks(CueReadyFn ready, ResetOutputsFn reset) {
    cueReadyFn = ready;
    resetOutputsFn = reset;
  }

  bool preflight(uint16_t firstCue = 0) {
    if (tlLoadOpen) {
      if (sendFn) sendFn("SHOW:START:REJECTED:LOAD_IN_PROGRESS");
      return false;
    }
    if (!cueReadyFn) return true;
    for (uint16_t i = firstCue; i < timeline.cueTotal(); ++i) {
      const TimelineCue *cue = timeline.cueAt(i);
      char reason[48] = "NODE_NOT_READY";
      if (cue && !cueReadyFn(cue->command, reason, sizeof(reason))) {
        // Round-2 cue policy: a decorative cue whose node is down does
        // not block the start — log it and keep going. Production and
        // safety cues still refuse the start, as before.
        if (ShowduinoCuePolicy::classifyCommand(cue->command) ==
            ShowduinoCuePolicy::CueClass::Decorative) {
          Serial.printf("[SHOW] Start proceeds without decorative cue %u (%s)\n",
                        (unsigned)i, reason);
          if (sendFn) {
            char line[96];
            snprintf(line, sizeof(line), "SHOW:CUE:FAILED:DECORATIVE:%s", reason);
            sendFn(line);
          }
          continue;
        }
        char reply[80];
        snprintf(reply, sizeof(reply), "SHOW:START:REJECTED:%s", reason);
        Serial.printf("[SHOW] %s (cue %u)\n", reply, (unsigned)i);
        if (sendFn) sendFn(reply);
        return false;
      }
    }
    return true;
  }

  void resetOutputs(const char *reason) {
    if (resetOutputsFn && !rt.emergency && rt.state != SHOW_STATE_EMERGENCY_STOP)
      resetOutputsFn(reason);
  }

  void begin(ShowRuntimeSendFn send) {
    sendFn = send;
    showRuntimeClear(&rt);
    rt.state = SHOW_STATE_BOOTING;
    rt.stateEnteredMs = millis();
    rt.revision = 1;
    showRuntimeSyncFlags(&rt);
    timeline.setDispatch(nullptr);
  }

  void bootToIdle() {
    transitionLogged(SHOW_STATE_IDLE, millis());
    syncLegacyShow(nullptr);
    broadcastAll();
  }

  void setDispatch(TimelineDispatchFn fn) { timeline.setDispatch(fn); }

  void syncFromTimeline() {
    rt.elapsedMs = timeline.CurrentTime();
    rt.remainingMs = timeline.remainingMs();
    rt.totalDurationMs = timeline.Duration();
    rt.currentCue = timeline.cuesFired();
    rt.totalCues = timeline.cueTotal();
    if (timeline.currentShowName()[0]) {
      strncpy(rt.showName, timeline.currentShowName(), sizeof(rt.showName) - 1);
      rt.showName[sizeof(rt.showName) - 1] = '\0';
    }
    showRuntimeSyncFlags(&rt);
  }

  bool transitionLogged(ShowState to, uint32_t nowMs) {
    ShowState from = rt.state;
    if (!showRuntimeCanTransition(from, to)) {
      Serial.printf("[Runtime] REJECT %s → %s\n", showStateName(from), showStateName(to));
      return false;
    }
    if (from != to) {
      Serial.printf("[Runtime] %s → %s\n", showStateName(from), showStateName(to));
    }
    return showRuntimeTransition(&rt, to, nowMs) != 0;
  }

  void setError(const char *err, uint32_t nowMs) {
    ShowState from = rt.state;
    showRuntimeSetError(&rt, err, nowMs);
    Serial.printf("[Runtime] %s → ERROR (%s)\n", showStateName(from), err ? err : "");
    broadcastAll();
  }

  void syncLegacyShow(ShowEngineState *legacy) {
    if (!legacy) return;
    switch (rt.state) {
      case SHOW_STATE_RUNNING:
      case SHOW_STATE_PAUSED:
        legacy->show = ShowRuntimeState::Playing;
        break;
      case SHOW_STATE_EMERGENCY_STOP:
        legacy->show = ShowRuntimeState::Emergency;
        break;
      default:
        legacy->show = ShowRuntimeState::Idle;
        break;
    }
  }

  void broadcastState() {
    if (!sendFn) return;
    char buf[48];
    if (showStateSerialize(rt.state, buf, sizeof(buf))) sendFn(buf);
  }

  void broadcastRuntime() {
    if (!sendFn) return;
    char buf[96];
    if (showRuntimeSerialize(&rt, buf, sizeof(buf))) sendFn(buf);
  }

  void broadcastAll() {
    broadcastState();
    broadcastRuntime();
    lastBroadcastMs = millis();
  }

  // A delivery/readiness failure is a normal show fault, not an emergency
  // clear or resume. Stop the clock and reset outputs; require a fresh load/run.
  bool failActiveShow(const char *reason, uint32_t nowMs, ShowEngineState *legacy) {
    if (rt.emergency || rt.state == SHOW_STATE_EMERGENCY_STOP ||
        (legacy && legacy->emergency == EmergencyState::Active) ||
        (rt.state != SHOW_STATE_RUNNING && rt.state != SHOW_STATE_PAUSED)) return false;
    // AUD-C01: count node-delivery aborts. At the threshold the abort below
    // still happens first (existing behaviour, unchanged); the runtime then
    // escalates to ESTOP through the hook instead of aborting again.
    const bool nodeLoss = isNodeLossAbort(reason);
    if (nodeLoss) ++nodeLossAbortCount;
    timeline.Stop();
    syncFromTimeline();
    resetOutputs("CUE_DELIVERY_FAILED");
    rt.aborted = 1;
    setError(reason, nowMs);
    syncLegacyShow(legacy);
    if (sendFn) {
      char line[80];
      snprintf(line, sizeof(line), "SHOW:FAILED:%s", reason ? reason : "CUE_DELIVERY");
      sendFn(line);
    }
    if (nodeLoss && nodeLossAbortCount >= kNodeLossEstopAfterAborts && nodeLossEstopFn) {
      nodeLossAbortCount = 0;
      Serial.printf("[SHOW] Repeated node loss (%u aborts) — escalating to ESTOP\n",
                    (unsigned)kNodeLossEstopAfterAborts);
      nodeLossEstopFn(nowMs);
    }
    return true;
  }

  static bool isNodeLossAbort(const char *reason) {
    if (!reason) return false;
    if (strncmp(reason, "NODE_NOT_READY", 14) == 0) return true;
    return strcmp(reason, "AUDIO_CUE_REJECTED") == 0 ||
           strcmp(reason, "AUDIO_EXECUTION_UNVERIFIED") == 0;
  }

  // Round-2 cue failure policy: the class-aware form of failActiveShow.
  // Callers that know which cue failed pass its command; callers that
  // do not (receipt-timeout watcher) pass "" and get the previous
  // production-critical behaviour. Returns false when the show
  // continues (decorative failure, logged, not aborted).
  bool failActiveShowForCue(const char *reason, const char *command,
                            uint32_t nowMs, ShowEngineState *legacy) {
    using namespace ShowduinoCuePolicy;
    const CueClass cls = classifyCommand(command);
    const FailureAction action =
        decideFailure(cls, isNodeLossAbort(reason) ? FailureKind::NodeLoss
                                                   : FailureKind::ReceiptTimeout);
    if (action == FailureAction::Continue) {
      Serial.printf("[SHOW] Decorative cue failed, show continues: %s (%s)\n",
                    command ? command : "", reason ? reason : "");
      if (sendFn) {
        char line[96];
        snprintf(line, sizeof(line), "SHOW:CUE:FAILED:DECORATIVE:%s",
                 reason ? reason : "CUE_DELIVERY");
        sendFn(line);
      }
      return false;
    }
    const bool aborted = failActiveShow(reason, nowMs, legacy);
    // Safety-critical node loss escalates to ESTOP immediately instead
    // of counting toward the 3-abort streak: a MOSFET or ESTOP-pixel
    // node dropping out is a fail-safe event, not a transient.
    if (aborted && action == FailureAction::FailSafe && isNodeLossAbort(reason) &&
        nodeLossEstopFn && nodeLossAbortCount != 0) {
      nodeLossAbortCount = 0;
      Serial.println("[SHOW] Safety-critical node loss — escalating to ESTOP immediately");
      nodeLossEstopFn(nowMs);
    }
    return aborted;
  }

  void onFinished() {
    uint32_t now = millis();
    syncFromTimeline();
    // A show that ran to completion proves the nodes stayed up: the
    // repeated-node-loss streak resets (AUD-C01).
    nodeLossAbortCount = 0;
    resetOutputs("SHOW_FINISHED");
    if (transitionLogged(SHOW_STATE_FINISHED, now)) {
      Serial.println("[SHOW] COMPLETE");
      if (sendFn) sendFn(SHOW_FINISHED_WIRE);
      broadcastAll();
    }
  }

  void service(uint32_t nowMs, ShowEngineState *legacy) {
    if ((rt.state == SHOW_STATE_RUNNING || rt.state == SHOW_STATE_PAUSED) &&
        !rt.emergency && cueReadyFn && nowMs - lastDependencyCheckMs >= 250UL) {
      lastDependencyCheckMs = nowMs;
      for (uint16_t i = activeFirstCue; i < timeline.cueTotal(); ++i) {
        const TimelineCue *cue = timeline.cueAt(i);
        char reason[48] = "NODE_NOT_READY";
        if (cue && !cueReadyFn(cue->command, reason, sizeof(reason))) {
          // Round-2 cue policy: a decorative cue's node dropping out
          // mid-show is logged once and the show continues; it never
          // counts toward the node-loss ESTOP streak.
          if (ShowduinoCuePolicy::classifyCommand(cue->command) ==
              ShowduinoCuePolicy::CueClass::Decorative) {
            if (i < 64 && (decorativeReportedMask & (1ULL << i))) continue;
            if (i < 64) decorativeReportedMask |= (1ULL << i);
            failActiveShowForCue(reason, cue->command, nowMs, legacy);
            continue;
          }
          failActiveShowForCue(reason, cue->command, nowMs, legacy);
          return;
        }
      }
    }
    timeline.Update();
    syncFromTimeline();

    if (timeline.Finished() && rt.state == SHOW_STATE_RUNNING) {
      onFinished();
      syncLegacyShow(legacy);
      return;
    }

    if (rt.state == SHOW_STATE_RUNNING) {
      if ((nowMs - lastBroadcastMs) >= 1000UL) {
        rt.revision++;
        broadcastRuntime();
        lastBroadcastMs = nowMs;
      }
    }

    syncLegacyShow(legacy);
  }

  bool handleLoadName(const char *name, uint32_t nowMs, ShowEngineState *legacy) {
    if (legacy && legacy->emergency == EmergencyState::Active) {
      Serial.println("[SHOW] Load rejected: EMERGENCY ACTIVE");
      if (sendFn) sendFn("REJECTED:SHOW:EMERGENCY_ACTIVE");
      return false;
    }
    if (rt.state == SHOW_STATE_RUNNING || rt.state == SHOW_STATE_PAUSED ||
        rt.state == SHOW_STATE_EMERGENCY_STOP) {
      if (sendFn) sendFn("REJECTED:SHOW:BUSY");
      return false;
    }
    resetOutputs("SHOW_LOAD");
    timeline.ClearTimeline();
    timeline.setShowName(name);
    strncpy(rt.showName, name ? name : "", sizeof(rt.showName) - 1);
    rt.showName[sizeof(rt.showName) - 1] = '\0';
    rt.lastError[0] = '\0';
    rt.aborted = 0;
    tlLoadOpen = false;
    clearTimelineLoadFailed();
    if (rt.state == SHOW_STATE_FINISHED || rt.state == SHOW_STATE_ERROR ||
        rt.state == SHOW_STATE_SHOW_LOADED) {
      transitionLogged(SHOW_STATE_IDLE, nowMs);
    }
    syncLegacyShow(legacy);
    if (sendFn) sendFn("ACK:SHOW:LOAD");
    return true;
  }

  bool handleTlBegin(bool emitAck = true) {
    if (rt.state == SHOW_STATE_RUNNING || rt.state == SHOW_STATE_PAUSED ||
        rt.state == SHOW_STATE_EMERGENCY_STOP || rt.emergency) return false;
    if (!timeline.BeginMemoryLoad()) return false;
    tlLoadOpen = true;
    clearTimelineLoadFailed();
    rt.lastError[0] = '\0';
    if (emitAck && sendFn) sendFn("ACK:SHOW:TL:BEGIN");
    return true;
  }

  bool handleTlCue(uint32_t timeMs, const char *cmd) {
    if (!tlLoadOpen) return false;
    if (!timeline.AddMemoryCue(timeMs, cmd)) {
      // AUD-M09: a cue the staging buffer refuses (over-long, control
      // character, exact duplicate — AUD-M04) is a failed load, not a
      // silent skip. Record it; the load may still commit its good cues.
      tlLoadCueRejected = true;
      noteTimelineLoadFailed("timeline_cue_rejected");
      return false;
    }
    return true;
  }

  void abortTimelineLoad() {
    if (tlLoadOpen) noteTimelineLoadFailed("timeline_load_aborted");
    timeline.AbortMemoryLoad();
    tlLoadOpen = false;
  }

  bool handleTlEnd(uint32_t nowMs, ShowEngineState *legacy,
                   const char *loadedName = nullptr, bool emitAck = true) {
    if (!tlLoadOpen) {
      if (sendFn) sendFn("REJECTED:SHOW:TIMELINE_NOT_OPEN");
      return false;
    }
    tlLoadOpen = false;
    if (!timeline.EndMemoryLoad()) {
      timeline.AbortMemoryLoad();
      // AUD-M09: the load failed (empty staging buffer) — record it
      // instead of leaving the operator to discover it at START.
      noteTimelineLoadFailed("timeline_load_failed");
      if (sendFn) sendFn("REJECTED:SHOW:TIMELINE_LOAD_FAILED");
      return false;
    }
    // A load that committed after dropping a cue keeps the failure
    // indication (reason timeline_cue_rejected); a clean load clears it.
    if (!tlLoadCueRejected) clearTimelineLoadFailed();
    if (timeline.cueTotal() == 0) {
      setError("timeline_empty", nowMs);
      syncLegacyShow(legacy);
      return false;
    }
    resetOutputs("TIMELINE_LOAD");
    if (loadedName && loadedName[0]) {
      timeline.setShowName(loadedName);
      strncpy(rt.showName, loadedName, sizeof(rt.showName) - 1);
      rt.showName[sizeof(rt.showName) - 1] = '\0';
      rt.lastError[0] = '\0';
      rt.aborted = 0;
    }
    syncFromTimeline();
    if (!transitionLogged(SHOW_STATE_SHOW_LOADED, nowMs) &&
        rt.state != SHOW_STATE_SHOW_LOADED) {
      /* Allow re-load while already SHOW_LOADED via IDLE hop */
      if (transitionLogged(SHOW_STATE_IDLE, nowMs)) {
        transitionLogged(SHOW_STATE_SHOW_LOADED, nowMs);
      }
    }
    syncLegacyShow(legacy);
    if (emitAck && sendFn) {
      // AUD-L01: the reply certifies content, not just count. The
      // fingerprint is the FNV-1a hash over (timeMs, command) of every
      // staged cue in load order (sceneFingerprint, also used for scene
      // starts) — two timelines with the same count but different
      // commands now produce different replies, so a sender that knows
      // what it sent can tell a wrong load from a right one.
      char ack[48];
      snprintf(ack, sizeof(ack), "ACK:SHOW:TL:END:%u:%08x",
               (unsigned)timeline.cueTotal(), (unsigned)sceneFingerprint());
      sendFn(ack);
    }
    broadcastAll();
    return true;
  }

  bool handleUnload(uint32_t nowMs, ShowEngineState *legacy) {
    if (rt.state == SHOW_STATE_RUNNING || rt.state == SHOW_STATE_PAUSED ||
        rt.state == SHOW_STATE_EMERGENCY_STOP) {
      if (sendFn) sendFn("PRODUCTION:UNLOAD:ERROR:BUSY");
      return false;
    }
    resetOutputs("PRODUCTION_UNLOAD");
    timeline.ClearTimeline();
    timeline.setShowName("");
    rt.showName[0] = '\0';
    rt.elapsedMs = 0;
    rt.remainingMs = 0;
    rt.totalDurationMs = 0;
    rt.currentCue = 0;
    rt.totalCues = 0;
    rt.lastError[0] = '\0';
    rt.aborted = 0;
    clearTimelineLoadFailed();
    if (rt.state != SHOW_STATE_IDLE) {
      if (!transitionLogged(SHOW_STATE_IDLE, nowMs)) {
        rt.state = SHOW_STATE_IDLE;
        rt.stateEnteredMs = nowMs;
        rt.revision++;
      }
    }
    showRuntimeSyncFlags(&rt);
    syncLegacyShow(legacy);
    broadcastAll();
    return true;
  }

  bool handleRun(uint32_t nowMs, ShowEngineState *legacy) {
    if (rt.state == SHOW_STATE_EMERGENCY_STOP ||
        (legacy && legacy->emergency == EmergencyState::Active)) {
      Serial.println("[SHOW] Start rejected: EMERGENCY ACTIVE");
      if (sendFn) sendFn("REJECTED:SHOW:EMERGENCY_ACTIVE");
      return false;
    }
    if (timeline.cueTotal() == 0) {
      setError("timeline_empty", nowMs);
      syncLegacyShow(legacy);
      return false;
    }
    if (rt.state != SHOW_STATE_SHOW_LOADED && rt.state != SHOW_STATE_PAUSED &&
        rt.state != SHOW_STATE_FINISHED && rt.state != SHOW_STATE_IDLE) {
      if (sendFn) sendFn("REJECTED:SHOW:INVALID_TRANSITION");
      return false;
    }
    const bool resume = rt.state == SHOW_STATE_PAUSED;
    if (!preflight()) return false;
    if (rt.state == SHOW_STATE_FINISHED || rt.state == SHOW_STATE_IDLE) {
      if (!transitionLogged(SHOW_STATE_SHOW_LOADED, nowMs)) return false;
    }
    if (!transitionLogged(SHOW_STATE_RUNNING, nowMs)) return false;
    if (resume) {
      timeline.Resume();
    } else {
      // Fresh start: clears the ESTOP-interrupted-pause latch (the
      // operator deliberately restarted the show from the beginning).
      estopInterruptedPause = false;
      decorativeReportedMask = 0;
      activeFirstCue = 0;
      lastDependencyCheckMs = nowMs;
      resetOutputs("SHOW_START");
      timeline.Start();
    }
    syncFromTimeline();
    syncLegacyShow(legacy);
    if (sendFn) sendFn(SHOWDUINO_LEGACY_ACK_SHOW_START);
    broadcastAll();
    return true;
  }

  uint32_t sceneFingerprint() const {
    uint32_t hash=2166136261u;
    for(uint16_t i=0;i<timeline.cueTotal();++i){const TimelineCue *cue=timeline.cueAt(i);
      hash=showduinoSceneFingerprint(hash,cue->timeMs,cue->command);}
    return hash;
  }
  bool canStartScene(uint32_t timeMs, const ShowEngineState *legacy, uint32_t fingerprint, uint32_t revision) const {
    if (revision != rt.revision || fingerprint != sceneFingerprint() || rt.emergency || rt.state == SHOW_STATE_EMERGENCY_STOP ||
        (legacy && legacy->emergency == EmergencyState::Active) || tlLoadOpen ||
        timeline.state() == TimelinePlayState::Running ||
        (rt.state != SHOW_STATE_PAUSED && rt.state != SHOW_STATE_SHOW_LOADED &&
         rt.state != SHOW_STATE_FINISHED && rt.state != SHOW_STATE_IDLE) ||
        timeMs >= timeline.Duration()) return false;
    for (uint16_t i = 0; i < timeline.cueTotal(); ++i) {
      const TimelineCue *cue = timeline.cueAt(i);
      if (cue && cue->timeMs == timeMs && showduinoSceneLabel(cue->command)) return true;
    }
    return false;
  }
  // AUD-H24 — latched-state reconstruction for SHOW:STARTAT / scene start.
  //
  // Replayed, in timeline order, after the SCENE_RESTART output reset and
  // before the clock jumps to the start point:
  //   PIXEL:* / ESTOP:NODE:*:PIXEL:* — segment config + START/STOP verbatim.
  //   MOSFET:NODE:*:OUT:*:LEVEL:* / :OFF — latched level verbatim.
  //   MOSFET:NODE:*:OUT:*:FADE:<duty>:<ms> — replayed as LEVEL:<duty> (the
  //     fade's target; a fade still in progress at the start point is
  //     approximated by its end level, not its mid-fade level).
  //   LAMP:NODE:* — IGNITE / EXTINGUISH / FX verbatim (all latched).
  //   AMBIENCE:* — PLAY / LOOP / VOLUME / STOP verbatim (loop bed restarts).
  //   AUDIO:NODE:VOLUME:* — verbatim (level only).
  // NOT restored, honestly:
  //   AUDIO:NODE:PLAY/LOOP/STOP — foreground audio cannot be seeked, so a
  //     clip that started before the start point stays silent.
  //   MOSFET:NODE:*:PULSE:* — transient by definition; a pulse still active
  //     at the start point is lost.
  //   INTERNAL:* — log/test cues only; scene markers are not replayed.
  //   Any cue whose node is not ready right now is skipped (logged), not
  //     fatal: scene start must not fail because an earlier cue's node is
  //     briefly unreachable.
  // Approximation to know about: a replayed pixel segment's DURATION counts
  //   from the scene start, not from its original cue time, so a segment
  //   whose duration had already expired before the start point runs a full
  //   fresh duration instead of staying off. Remote node effects (C3 pixel,
  //   MOSFET, lamp nodes) run on their own wall clocks and cannot be frozen
  //   or seeked from the P4 — only their latched state is rebuilt here.
  static bool latchedReplayCommand(const char *cmd, char *replay, size_t replayLen) {
    if (!cmd || !replay || replayLen == 0) return false;
    replay[0] = '\0';
    if (strncmp(cmd, "PIXEL:", 6) == 0 || strncmp(cmd, "LAMP:NODE:", 10) == 0 ||
        strncmp(cmd, "AMBIENCE:", 9) == 0) {
      strncpy(replay, cmd, replayLen - 1);
      replay[replayLen - 1] = '\0';
      return true;
    }
    if (strncmp(cmd, "ESTOP:NODE:", 11) == 0 && strstr(cmd, ":PIXEL:") != nullptr) {
      strncpy(replay, cmd, replayLen - 1);
      replay[replayLen - 1] = '\0';
      return true;
    }
    if (strncmp(cmd, "AUDIO:NODE:VOLUME:", 18) == 0) {
      strncpy(replay, cmd, replayLen - 1);
      replay[replayLen - 1] = '\0';
      return true;
    }
    if (strncmp(cmd, "MOSFET:NODE:", 12) == 0) {
      const char *out = strstr(cmd, ":OUT:");
      if (!out) return false;
      const char *action = out + 5;  // "OUT:<n>:..."
      const char *colon = strchr(action, ':');
      if (!colon) return false;
      const char *verb = colon + 1;
      if (strncmp(verb, "LEVEL:", 6) == 0 ||
          (strncmp(verb, "OFF", 3) == 0 && (verb[3] == '\0'))) {
        strncpy(replay, cmd, replayLen - 1);
        replay[replayLen - 1] = '\0';
        return true;
      }
      if (strncmp(verb, "FADE:", 5) == 0) {
        // MOSFET:NODE:<id>:OUT:<n>:FADE:<duty>:<ms> -> ...:LEVEL:<duty>
        // (prefix already ends with ':', so append "LEVEL:" not ":LEVEL:").
        const char *duty = verb + 5;
        const char *end = strchr(duty, ':');
        size_t dutyLen = end ? (size_t)(end - duty) : strlen(duty);
        size_t prefixLen = (size_t)(verb - cmd);
        if (prefixLen + 6 + dutyLen >= replayLen) return false;
        memcpy(replay, cmd, prefixLen);
        memcpy(replay + prefixLen, "LEVEL:", 6);
        memcpy(replay + prefixLen + 6, duty, dutyLen);
        replay[prefixLen + 6 + dutyLen] = '\0';
        return true;
      }
      return false;  // PULSE and anything else: transient, not latched.
    }
    return false;
  }

  void reconstructLatchedState(uint16_t firstCue) {
    char replay[64];
    uint16_t replayed = 0, skipped = 0;
    for (uint16_t i = 0; i < firstCue; ++i) {
      const TimelineCue *cue = timeline.cueAt(i);
      if (!cue || !latchedReplayCommand(cue->command, replay, sizeof(replay))) continue;
      if (cueReadyFn) {
        char reason[48] = "NODE_NOT_READY";
        if (!cueReadyFn(replay, reason, sizeof(reason))) {
          ++skipped;
          Serial.printf("[SHOW] Scene rebuild skips cue %u (%s)\n", (unsigned)i, reason);
          continue;
        }
      }
      timeline.dispatchNow(replay);
      ++replayed;
    }
    Serial.printf("[SHOW] Scene rebuild replayed %u latched cues, skipped %u\n",
                  (unsigned)replayed, (unsigned)skipped);
  }

  bool handleStartScene(uint32_t timeMs, uint32_t nowMs, ShowEngineState *legacy, uint32_t fingerprint, uint32_t revision) {
    if (!canStartScene(timeMs, legacy, fingerprint, revision)) {
      if(sendFn)sendFn("REJECTED:SHOW:SCENE_NOT_READY");return false;
    }
    uint16_t first = 0;
    while (first < timeline.cueTotal() && timeline.cueAt(first)->timeMs < timeMs) ++first;
    if (!preflight(first)) return false;
    if (rt.state == SHOW_STATE_IDLE || rt.state == SHOW_STATE_FINISHED) {
      if (!transitionLogged(SHOW_STATE_SHOW_LOADED, nowMs)) return false;
    }
    activeFirstCue = first;
    lastDependencyCheckMs = nowMs;
    resetOutputs("SCENE_RESTART");
    reconstructLatchedState(first);
    if (!timeline.StartAt(timeMs)) return false;
    rt.aborted = 0;
    if (!transitionLogged(SHOW_STATE_RUNNING, nowMs)) {timeline.Pause();return false;}
    syncFromTimeline();syncLegacyShow(legacy);
    if(sendFn)sendFn("ACK:SHOW:SCENE_START");broadcastAll();return true;
  }

  bool handlePause(uint32_t nowMs, ShowEngineState *legacy) {
    if (rt.state != SHOW_STATE_RUNNING) {
      if (sendFn) sendFn("REJECTED:SHOW:INVALID_TRANSITION");
      return false;
    }
    timeline.Pause();
    syncFromTimeline();
    if (!transitionLogged(SHOW_STATE_PAUSED, nowMs)) return false;
    syncLegacyShow(legacy);
    if (sendFn) sendFn("ACK:SHOW:PAUSE");
    broadcastAll();
    return true;
  }

  bool handleResume(uint32_t nowMs, ShowEngineState *legacy) {
    if (legacy && legacy->emergency == EmergencyState::Active) {
      Serial.println("[SHOW] Resume rejected: EMERGENCY ACTIVE");
      if (sendFn) sendFn("REJECTED:SHOW:EMERGENCY_ACTIVE");
      return false;
    }
    // Round-2 pause/resume: a pause that was active when ESTOP fired
    // must not resume the show, even after the emergency is cleared.
    // Only a fresh start (handleRun) or a stop clears the latch.
    if (estopInterruptedPause) {
      Serial.println("[SHOW] Resume rejected: pause was interrupted by ESTOP");
      if (sendFn) sendFn("REJECTED:SHOW:ESTOP_INTERRUPTED_PAUSE");
      return false;
    }
    if (rt.state == SHOW_STATE_EMERGENCY_STOP) {
      /* Operator resume after E-stop clear path uses SHOW:RESUME once emergency flag clear */
    }
    if (rt.state != SHOW_STATE_PAUSED && rt.state != SHOW_STATE_EMERGENCY_STOP) {
      if (sendFn) sendFn("REJECTED:SHOW:INVALID_TRANSITION");
      return false;
    }
    if (!preflight()) return false;
    if (timeline.state() == TimelinePlayState::Paused) {
      timeline.Resume();
    } else if (rt.state == SHOW_STATE_EMERGENCY_STOP) {
      /* Was paused by E-stop — Resume clock */
      timeline.Resume();
    }
    if (!transitionLogged(SHOW_STATE_RUNNING, nowMs)) return false;
    syncFromTimeline();
    syncLegacyShow(legacy);
    if (sendFn) sendFn("ACK:SHOW:RESUME");
    broadcastAll();
    return true;
  }

  bool handleStop(uint32_t nowMs, ShowEngineState *legacy) {
    /* Abort Show must work during emergency — STOP is always a safe request.
       (RESUME remains blocked while emergency is active.) */
    const bool abortFromEstop =
        (rt.state == SHOW_STATE_EMERGENCY_STOP) ||
        (legacy && legacy->emergency == EmergencyState::Active);

    timeline.Stop();
    // A stop is a deliberate end: it clears the ESTOP-interrupted-pause
    // latch (the next show starts fresh from handleRun).
    estopInterruptedPause = false;
    decorativeReportedMask = 0;
    syncFromTimeline();
    rt.aborted = (rt.state == SHOW_STATE_RUNNING || rt.state == SHOW_STATE_PAUSED ||
                  rt.state == SHOW_STATE_EMERGENCY_STOP) ? 1 : 0;

    if (abortFromEstop) {
      /* Timeline is dead; the safety latch stays until EMERGENCY:CLEAR. */
      if (rt.state != SHOW_STATE_EMERGENCY_STOP) {
        transitionLogged(SHOW_STATE_EMERGENCY_STOP, nowMs);
      }
      showRuntimeSyncFlags(&rt);
      syncLegacyShow(legacy);
      if (sendFn) sendFn(SHOWDUINO_LEGACY_ACK_SHOW_STOP);
      broadcastAll();
      return true;
    }

    resetOutputs("SHOW_STOP");
    if (rt.state == SHOW_STATE_FINISHED) {
      transitionLogged(SHOW_STATE_IDLE, nowMs);
    } else if (rt.state != SHOW_STATE_IDLE) {
      if (!transitionLogged(SHOW_STATE_IDLE, nowMs)) {
        rt.state = SHOW_STATE_IDLE;
        rt.stateEnteredMs = nowMs;
        rt.revision++;
        showRuntimeSyncFlags(&rt);
        Serial.println("[Runtime] forced -> IDLE");
      }
    }

    syncLegacyShow(legacy);
    if (sendFn) sendFn(SHOWDUINO_LEGACY_ACK_SHOW_STOP);
    broadcastAll();
    return true;
  }

  void onEmergencyStop(uint32_t nowMs, ShowEngineState *legacy) {
    /* Preserve cue + elapsed — pause only. Safety routing stays in .ino. */
    // Round-2 pause/resume: only a pause that was ALREADY active when
    // ESTOP fired latches RESUME off. A running show paused by the
    // ESTOP itself keeps the existing recovery path (clear, then the
    // operator resumes deliberately). onEmergencyCleared deliberately
    // does NOT clear the latch.
    const bool wasPaused = timeline.state() == TimelinePlayState::Paused;
    if (timeline.state() == TimelinePlayState::Running) {
      timeline.Pause();
    }
    if (wasPaused) {
      estopInterruptedPause = true;
    }
    if (legacy) legacy->emergency = EmergencyState::Active;
    syncFromTimeline();
    transitionLogged(SHOW_STATE_EMERGENCY_STOP, nowMs);
    syncLegacyShow(legacy);
    broadcastAll();
  }

  void onEmergencyCleared(uint32_t nowMs, ShowEngineState *legacy) {
    /* Mid-show E-stop left the timeline Paused → stay PAUSED (operator RESUME).
       E-stop with no active playback → IDLE / SHOW_LOADED so Director can leave safe mode.
       Must actually leave EMERGENCY_STOP or Director re-locks from the runtime mirror. */
    if (rt.state == SHOW_STATE_EMERGENCY_STOP) {
      ShowState target = SHOW_STATE_IDLE;
      if (timeline.state() == TimelinePlayState::Paused) {
        target = SHOW_STATE_PAUSED;
      } else if (rt.showName[0] && (rt.totalCues > 0 || rt.loaded)) {
        target = SHOW_STATE_SHOW_LOADED;
      }
      if (!transitionLogged(target, nowMs) && target != SHOW_STATE_IDLE) {
        transitionLogged(SHOW_STATE_IDLE, nowMs);
      }
    }
    if (legacy) {
      legacy->emergency = EmergencyState::Clear;
    }
    syncFromTimeline();
    syncLegacyShow(legacy);
    broadcastAll();
  }

  void handleStateQuery() { broadcastAll(); }
};

#endif /* SHOW_RUNTIME_OWNER_H */
