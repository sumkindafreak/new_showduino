#ifndef SHOW_RUNTIME_OWNER_H
#define SHOW_RUNTIME_OWNER_H

/*
 * Showduino OS — Stage Runtime module (authoritative ShowRuntime).
 * Future OS modules: Timeline, Storage, Communications, Emergency, Logging, Nodes, UI.
 */

#include <Arduino.h>
#include "../../../protocol/showduino_show_runtime.h"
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
  uint16_t activeFirstCue = 0;
  uint32_t lastDependencyCheckMs = 0;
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
    return true;
  }

  void onFinished() {
    uint32_t now = millis();
    syncFromTimeline();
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
          failActiveShow(reason, nowMs, legacy);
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
    if (emitAck && sendFn) sendFn("ACK:SHOW:TL:BEGIN");
    return true;
  }

  bool handleTlCue(uint32_t timeMs, const char *cmd) {
    if (!tlLoadOpen) return false;
    return timeline.AddMemoryCue(timeMs, cmd);
  }

  void abortTimelineLoad() {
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
      if (sendFn) sendFn("REJECTED:SHOW:TIMELINE_LOAD_FAILED");
      return false;
    }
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
      char ack[32];
      snprintf(ack, sizeof(ack), "ACK:SHOW:TL:END:%u", (unsigned)timeline.cueTotal());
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
    if (timeline.state() == TimelinePlayState::Running) {
      timeline.Pause();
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
