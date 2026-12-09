#include "AudioCommand.h"
#include "../../../protocol/showduino_reconcile_frames.h"
#include "AudioPixelEngine.h"
#include "AudioCodec.h"
#include "AudioPlayback.h"
#include "AudioStorage.h"
#include "AudioNodeState.h"
#include "AudioProtocol.h"
#include "AudioWeb.h"
#include "EspNowNodeTransport.h"
#include "input/AudioInput.h"
#include "input/AudioInputConfig.h"
#include "input/SoundTriggerEngine.h"
#include "../BoardConfig.h"
#include "../../shared-node/NodeConfig.h"
#include "../../shared-node/NodeSoftAp.h"
#include "../../../protocol/showduino_audio_node.h"
#include "../../../protocol/showduino_cue_dedup.h"
#include "../../../protocol/showduino_show_clock.h"
#include "../../../protocol/showduino_protocol_version.h"
#include "../../../protocol/showduino_log.h"

static uint32_t sActiveSeq = 0;
// AUD-M08 (Round 3): last routed seq processed from the P4 (any show
// command, not just playback). Reported as LASTSEQ in the reconcile
// snapshot so the P4 can tell which of its cues the node actually saw
// before the outage.
static uint32_t sLastRoutedSeq = 0;
// Round-2 retry deduplication + show clock (pause/resume). The P4-side
// execution Session (.ino) already dedups wrapped theatrical commands
// (PLAY/LOOP/STOP with the X: token); this table covers the unwrapped
// show commands (VOLUME, PAUSE, RESUME, SHOW:*) that arrive without a
// token, so a lost-ACK retry of any of them executes exactly once.
static ShowduinoCueDedup::CueDedup sDedup;
static ShowduinoShowClock::ShowClock sShowClock;
// All command handlers run on the main loop; keep the 3 KB inventory off task stacks.
static char sInventoryNames[SHOWDUINO_AUDIO_INV_MAX][SHOWDUINO_AUDIO_REL_MAX + 1];
static char sActiveRel[SHOWDUINO_AUDIO_PATH_MAX + 1] = "";
static uint32_t sLastAnnounce = 0;
static uint32_t sApDueMs = 0;
static uint32_t sVolume = SHOWDUINO_AUDIO_DEFAULT_VOLUME;
static ShowduinoAudioPriority sPri = SHOWDUINO_AUDIO_PRI_AMBIENCE;
static bool sActiveFromShow = false;
static uint32_t sStartLatencyMs = 0;

static bool sFadeOn = false;
static uint8_t sFadeFrom = 0;
static uint8_t sFadeTo = 0;
static uint32_t sFadeStart = 0;
static uint32_t sFadeDur = 0;
static bool sFadeStop = false;

static bool sDuck = false;
static int16_t sLocalIndex = 0;

static bool isRoutineWireReport(const char *line) {
  if (!line) return true;
  if (!strncmp(line, "ANNOUNCE:", 9)) return true;
  if (!strncmp(line, "SOUND:STATUS", 12)) return true;
  if (!strncmp(line, "AUDIO:OWNED:", 12)) return true;
  if (!strncmp(line, "AUDIO:OWNER:", 12)) return true;
  if (!strncmp(line, "AUDIO:CAPS:", 11)) return true;
  if (!strncmp(line, "AUDIO:META:", 11)) return true;
  if (!strncmp(line, "AUDIO:INVENTORY:", 16)) return true;
  if (!strncmp(line, "STATUS:", 7)) return true;
  if (!strncmp(line, "AUDIO:ACCEPTED:", 15)) return true;
  if (!strncmp(line, "RECONCILE:SNAPSHOT:", 19)) return true;
  return false;
}

static void report(const char *line, uint32_t seq) {
  if (!line || !line[0]) return;
  if (isRoutineWireReport(line)) {
    SD_LOGT("AUDIO", "%s", line);
  } else if (!strncmp(line, "AUDIO:EMERGENCY:", 16)) {
    showduino_log_emergency(true);
  } else if (!strncmp(line, "AUDIO:FAILED:", 13)) {
    SD_LOGE("AUDIO", "%s", line);
  } else if (!strncmp(line, "AUDIO:VOLUME:", 13)) {
    SD_LOGI("AUDIO", "Volume -> %s", line + 13);
  } else if (!strncmp(line, "AUDIO:STARTED:", 14)) {
    const char *asset = strchr(line + 14, ':');
    SD_LOGI("AUDIO", "Playing: %s", asset ? asset + 1 : "-");
  } else if (!strncmp(line, "AUDIO:COMPLETED:", 16) ||
             !strncmp(line, "AUDIO:IDLE:", 11)) {
    SD_LOGI("AUDIO", "Stopped");
  } else if (!strncmp(line, "AUDIO:PAUSED:", 13)) {
    SD_LOGI("AUDIO", "Pause");
  } else {
    SD_LOGD("AUDIO", "%s", line);
  }
  audioEspNowSend(line, seq);
}

static void fadeCancel() {
  sFadeOn = false;
  sFadeStop = false;
}

static void fadeStart(uint8_t from, uint8_t to, uint32_t ms, bool stopWhenDone) {
  if (ms == 0) {
    audioCodecSetVolume(to);
    sFadeOn = false;
    sFadeStop = false;
    return;
  }
  sFadeFrom = from;
  sFadeTo = to;
  sFadeDur = ms;
  sFadeStart = millis();
  sFadeOn = true;
  sFadeStop = stopWhenDone;
}

static uint8_t audibleVolume() {
  return sDuck ? audioStorageConfig().duckVolume : (uint8_t)sVolume;
}

static void applyMaster(uint8_t v, bool persist) {
  sVolume = showduino_audio_clamp_volume(v);
  if (!sFadeOn && !sDuck) audioCodecSetVolume((uint8_t)sVolume);
  else if (!sFadeOn && sDuck) audioCodecSetVolume(audioStorageConfig().duckVolume);
  if (persist) audioStorageSetVolume((uint8_t)sVolume);
}

void audioCommandBegin(uint8_t volume) {
  nodeConfigBegin("audio");
  nodeSoftApSetRadioHook(audioEspNowReassert);
  applyMaster((uint8_t)showduino_audio_clamp_volume(volume), false);
  audioCodecApplyOutput(audioStorageConfig().output);
}

static void stopPlaybackClear() {
  fadeCancel();
  sDuck = false;
  audioPlaybackStop();
  audioInputOnPlaybackStop();
  sActiveRel[0] = '\0';
  sActiveFromShow = false;
}

static void failSafeStopMute(const char *why) {
  SD_LOGI("AUDIO", "Fail-safe stop/mute: %s", why ? why : "");
  stopPlaybackClear();
  audioCodecMute(true);
  audioCodecMute(false);
  applyMaster((uint8_t)sVolume, false);
  if (audioNodeState() != SHOWDUINO_AUDIO_ST_FAULT &&
      audioNodeState() != SHOWDUINO_AUDIO_ST_EMERGENCY &&
      audioNodeState() != SHOWDUINO_AUDIO_ST_NO_STORAGE) {
    audioNodeStateSet(SHOWDUINO_AUDIO_ST_IDLE);
  }
}

static void requestSoftAp() {
  if (nodeSoftApStarted()) {
    audioWebEnsure();
    return;
  }
  if (!sApDueMs) sApDueMs = millis() + 400UL;
}

static void onOwnerEdges() {
  if (audioOwnerEnteredShow()) {
    SD_LOGI("AUDIO", "Control -> P4");
    failSafeStopMute("P4 GRANT — autonomous audio cleared");
    requestSoftAp();
  }
  if (audioOwnerLostAuthority()) {
    SD_LOGW("AUDIO", "P4 ownership lost");
    failSafeStopMute("P4 authority lost");
    requestSoftAp();
  } else if (audioOwnerEnteredStandalone()) {
    SD_LOGI("AUDIO", "Control -> STANDALONE");
    requestSoftAp();
  }
}

static bool startAsset(const char *rel, AudioPlayMode mode, uint32_t seq,
                       bool fromShow, int fadeMs, int priIn, uint32_t repeatGapMs = 0,
                       int volumeIn = -1) {
  char absPath[SHOWDUINO_AUDIO_PATH_MAX + 1];
  const ShowduinoAudioPathStatus ps =
      showduino_audio_resolve_asset_path(rel, absPath, sizeof(absPath));
  if (ps != SHOWDUINO_AUDIO_PATH_OK) {
    char line[96];
    audioProtocolFormatFailed(line, sizeof(line), seq, SHOWDUINO_AUDIO_FAIL_BAD_PATH);
    report(line, seq);
    return false;
  }
  if (!audioStorageReady() || !audioStorageExists(absPath)) {
    char line[96];
    audioProtocolFormatFailed(line, sizeof(line), seq,
                              audioStorageReady() ? SHOWDUINO_AUDIO_FAIL_FILE_NOT_FOUND
                                                  : SHOWDUINO_AUDIO_FAIL_NO_STORAGE);
    report(line, seq);
    return false;
  }
  if (!audioCodecReady()) {
    char line[96];
    audioProtocolFormatFailed(line, sizeof(line), seq, SHOWDUINO_AUDIO_FAIL_CODEC);
    report(line, seq);
    return false;
  }

  const ShowduinoAudioPriority incoming =
      (priIn >= 0) ? (ShowduinoAudioPriority)priIn : showduino_audio_priority_from_path(rel);
  if (audioPlaybackActive() || audioPlaybackPaused()) {
    // AUD-H19: a timeline cue pre-empts timeline playback. The P4 already
    // scheduled the takeover (and the compiler's emitEndStop suppression
    // assumes the later clip takes over), so the path-priority gate must
    // not reject show-vs-show overlaps. The gate still protects a
    // manual/local track: a lower-priority timeline cue cannot cut it, and
    // that rejection is reported loudly enough for the P4 to abort the show.
    if (fromShow && !sActiveFromShow && !showduino_audio_can_preempt(sPri, incoming)) {
      char line[96];
      audioProtocolFormatRejected(line, sizeof(line), seq, SHOWDUINO_AUDIO_FAIL_BAD_COMMAND);
      report(line, seq);
      return false;
    }
  }

  audioInputOnPlaybackStart();
  audioCodecMute(false);
  audioNodeStateSet(SHOWDUINO_AUDIO_ST_LOADING);
  char acc[48];
  audioProtocolFormatAccepted(acc, sizeof(acc), seq);
  report(acc, seq);

  const uint32_t t0 = millis();
  if (!audioPlaybackStart(absPath, mode, repeatGapMs)) {
    char line[96];
    const ShowduinoAudioFail f =
        (audioPlaybackLastError()[0] && strstr(audioPlaybackLastError(), "FILE"))
            ? SHOWDUINO_AUDIO_FAIL_FILE_NOT_FOUND
            : SHOWDUINO_AUDIO_FAIL_UNSUPPORTED;
    audioProtocolFormatFailed(line, sizeof(line), seq, f);
    report(line, seq);
    audioInputOnPlaybackStop();
    audioNodeStateSet(audioStorageReady() ? SHOWDUINO_AUDIO_ST_IDLE
                                          : SHOWDUINO_AUDIO_ST_NO_STORAGE);
    return false;
  }
  sStartLatencyMs = millis() - t0;

  strncpy(sActiveRel, rel, sizeof(sActiveRel) - 1);
  sActiveSeq = seq;
  sPri = incoming;
  sActiveFromShow = fromShow;
  // AUD-H19: atomic PLAY volume. A :VOL= suffix on PLAY/LOOP applies the
  // clip volume as part of the same command (same receipt, same queue
  // slot), so playback can never start at the previous clip's volume.
  // It has the same effect as a preceding VOLUME command, including
  // persistence, and is reported the same way so the P4 stays in sync.
  if (volumeIn >= 0) applyMaster((uint8_t)volumeIn, true);
  audioNodeStateSet(mode == AudioPlayMode::Loop ? SHOWDUINO_AUDIO_ST_LOOPING
                                                : SHOWDUINO_AUDIO_ST_PLAYING);
  if (fadeMs < 0) fadeMs = (int)audioStorageConfig().fadeDefaultMs;
  if (fadeMs > 0) {
    audioCodecSetVolume(0);
    fadeStart(0, audibleVolume(), (uint32_t)fadeMs, false);
  } else {
    audioCodecSetVolume(audibleVolume());
  }
  SD_LOGI("AUDIO", "Playback output=%s volume=%u", audioCodecOutputName(),
          (unsigned)audibleVolume());
  char st[96];
  audioProtocolFormatStarted(st, sizeof(st), seq, sActiveRel);
  report(st, seq);
  if (volumeIn >= 0) {
    char vl[32];
    snprintf(vl, sizeof(vl), "AUDIO:VOLUME:%d", volumeIn);
    report(vl, seq);
  }
  return true;
}

/*
 * Emergency audio reuses the exact same working pipeline as normal show
 * playback (path resolve -> storage/codec checks -> audioPlaybackStart on
 * the shared decoder/I2S/codec/amp engine). It is never a second audio
 * subsystem. The asset is relative to SHOWDUINO_AUDIO_ROOT
 * ("/showduino/audio"), NOT the Director show-library root
 * (SHOWDUINO_AUDIO_SHOW_ROOT), so it is passed to startAsset() without a
 * leading '/' to force the normal-root resolver.
 */
static const char kEmergencyAssetRel[] = "show_machine/emergency.wav";

static void startEmergencyAsset() {
  SD_LOGI("AUDIO", "Emergency requested");
  SD_LOGI("AUDIO", "Emergency asset: %s/%s", SHOWDUINO_AUDIO_ROOT, kEmergencyAssetRel);
  SD_LOGI("AUDIO", "Normal playback interrupted");

  if (!audioStorageReady()) {
    SD_LOGE("AUDIO", "Emergency failed: NO_STORAGE");
    audioCodecMute(true);
    return;
  }
  char absPath[SHOWDUINO_AUDIO_PATH_MAX + 1];
  const ShowduinoAudioPathStatus ps =
      showduino_audio_resolve_path(kEmergencyAssetRel, absPath, sizeof(absPath));
  if (ps != SHOWDUINO_AUDIO_PATH_OK || !audioStorageExists(absPath)) {
    SD_LOGE("AUDIO", "Emergency failed: FILE_NOT_FOUND %s/%s",
            SHOWDUINO_AUDIO_ROOT, kEmergencyAssetRel);
    audioCodecMute(true);
    return;
  }

  const bool started = startAsset(kEmergencyAssetRel, AudioPlayMode::Loop, 0, false, 0,
                                  (int)SHOWDUINO_AUDIO_PRI_SFX, 8000);
  if (started) {
    SD_LOGW("AUDIO", "Emergency playback START");
  } else if (audioPlaybackLastError()[0] &&
             strstr(audioPlaybackLastError(), "WAV")) {
    SD_LOGE("AUDIO", "Emergency failed: INVALID_WAV");
  }
  /* startAsset() moves node state through LOADING/PLAYING/LOOPING (or back
   * to IDLE/NO_STORAGE on failure) as a side effect of the shared pipeline.
   * Emergency must remain the authoritative state either way so normal
   * show commands stay rejected (showduino_audio_can_accept gates on
   * SHOWDUINO_AUDIO_ST_EMERGENCY) and the Director/P4 see EMERGENCY, not
   * PLAYING, for the duration of the incident. */
  audioNodeStateSet(SHOWDUINO_AUDIO_ST_EMERGENCY);
}

static bool handleSoundCommand(const char *command, uint32_t sequence,
                               ShowduinoCmdOrigin origin) {
  const char *cmd = command;
  if (!strncmp(cmd, "AUDIO:NODE:SOUND:", 17)) cmd += 17;
  else if (!strncmp(cmd, "AUDIO:SOUND:", 12)) cmd += 12;
  else if (!strncmp(cmd, "SOUND:", 6)) cmd += 6;
  else return false;

  const bool diagnostic = !strcmp(cmd, "STATUS") || !strcmp(cmd, "LEVEL") ||
                          !strcmp(cmd, "CONFIG");
  if (!diagnostic) {
    if (origin == SHOWDUINO_CMD_ORIGIN_SHOW) {
      if (audioOwnerMode() != SHOWDUINO_OWNER_SHOW_CONTROLLED) {
        audioEspNowSend("SOUND:REJECTED:NOT_OWNER", sequence);
        return true;
      }
    } else if (audioOwnerMode() == SHOWDUINO_OWNER_SHOW_CONTROLLED) {
      SD_LOGI("SOUND", "Rejected: SHOW_CONTROLLED");
      return true;
    }
  }

  const bool fromShow = origin == SHOWDUINO_CMD_ORIGIN_SHOW;
  if (fromShow && !strcmp(cmd, "LOCAL_TEST_TRIGGER")) {
    char line[64];
    snprintf(line, sizeof(line), "SOUND:REJECTED:SHOW_MODE");
    SD_LOGI("SOUND", "%s", line);
    audioEspNowSend(line, sequence);
    return true;
  }

  if (!strcmp(cmd, "STATUS") || !strcmp(cmd, "LEVEL") || !strcmp(cmd, "CONFIG")) {
    if (!strcmp(cmd, "CONFIG")) {
      char line[SHOWDUINO_NODE_COMMAND_MAX];
      snprintf(line, sizeof(line), "SOUND:CONFIG:%s,TH=%u,CD=%u,IN=%u",
               showduino_sound_mode_name(audioInputConfig().mode),
               (unsigned)audioInputConfig().threshold,
               (unsigned)audioInputConfig().cooldownMs,
               (unsigned)audioInputConfig().postPlaybackInhibitMs);
      Serial.print("[SOUND] ");
      Serial.println(line);
      audioEspNowSend(line, sequence);
    } else {
      audioInputPrintStatus();
      char line[SHOWDUINO_NODE_COMMAND_MAX];
      audioInputFormatStatus(line, sizeof(line));
      audioEspNowSend(line, sequence);
    }
    return true;
  }
  if (!strcmp(cmd, "ENABLE")) {
    audioInputEnable(true);
    char line[SHOWDUINO_NODE_COMMAND_MAX];
    audioInputFormatStatus(line, sizeof(line));
    audioEspNowSend(line, sequence);
    return true;
  }
  if (!strcmp(cmd, "DISABLE")) {
    audioInputEnable(false);
    char line[SHOWDUINO_NODE_COMMAND_MAX];
    audioInputFormatStatus(line, sizeof(line));
    audioEspNowSend(line, sequence);
    return true;
  }
  if (!strcmp(cmd, "CALIBRATE")) {
    audioInputCalibrate();
    return true;
  }
  if (!strcmp(cmd, "TRIGGER:TEST")) {
    audioInputTriggerTest();
    ShowduinoSoundEvent ev;
    if (soundTriggerTakeEvent(&ev)) {
      char line[SHOWDUINO_NODE_COMMAND_MAX];
      showduino_sound_format_trigger(line, sizeof(line), &ev);
      Serial.print("[SOUND] ");
      Serial.println(line);
      if (audioEspNowHaveComms() && audioNodeState() != SHOWDUINO_AUDIO_ST_EMERGENCY) {
        audioEspNowSend(line, sequence);
      }
    }
    return true;
  }
  if (!strcmp(cmd, "MONITOR")) {
    if (fromShow) return true;
    audioInputSetMonitor(true);
    Serial.println("[SOUND] MONITOR on");
    return true;
  }
  if (!strcmp(cmd, "MONITOR:STOP")) {
    audioInputSetMonitor(false);
    Serial.println("[SOUND] MONITOR off");
    return true;
  }
  if (!strcmp(cmd, "RECORD:TEST")) {
    audioInputStartRecordTest();
    return true;
  }
  if (!strcmp(cmd, "LOCAL_TEST_TRIGGER")) {
    audioInputSetLocalTest(true);
    return true;
  }
  if (!strncmp(cmd, "THRESHOLD:", 10)) {
    int v = atoi(cmd + 10);
    if (v < 0 || v > 100) {
      audioEspNowSend("SOUND:REJECTED:BAD_THRESHOLD", sequence);
      return true;
    }
    audioInputSetThreshold((uint8_t)v);
    char line[SHOWDUINO_NODE_COMMAND_MAX];
    audioInputFormatStatus(line, sizeof(line));
    audioEspNowSend(line, sequence);
    return true;
  }
  if (!strncmp(cmd, "COOLDOWN:", 9)) {
    int v = atoi(cmd + 9);
    if (v < 200 || v > 30000) {
      audioEspNowSend("SOUND:REJECTED:BAD_COOLDOWN", sequence);
      return true;
    }
    audioInputConfigSetCooldown((uint16_t)v, true);
    soundTriggerApplyConfig(&audioInputConfig());
    return true;
  }
  if (!strncmp(cmd, "INHIBIT:", 8)) {
    int v = atoi(cmd + 8);
    if (v < 0 || v > 10000) {
      audioEspNowSend("SOUND:REJECTED:BAD_INHIBIT", sequence);
      return true;
    }
    audioInputConfigSetInhibit((uint16_t)v, true);
    soundTriggerApplyConfig(&audioInputConfig());
    return true;
  }
  if (!strncmp(cmd, "MODE:", 5)) {
    uint8_t mode = 0;
    if (!showduino_sound_mode_from_name(cmd + 5, &mode)) {
      audioEspNowSend("SOUND:REJECTED:BAD_MODE", sequence);
      return true;
    }
    audioInputConfigSetMode(mode, true);
    soundTriggerApplyConfig(&audioInputConfig());
    return true;
  }
  return false;
}

void audioCommandApply(const char *command, uint32_t sequence, bool fromShow) {
  audioCommandApply(command, sequence,
                    fromShow ? SHOWDUINO_CMD_ORIGIN_SHOW : SHOWDUINO_CMD_ORIGIN_LOCAL);
}

void audioCommandApply(const char *command, uint32_t sequence, ShowduinoCmdOrigin origin,
                       bool *assetStarted) {
  if (assetStarted) *assetStarted = false;
  if (!command || !command[0]) return;
  if (origin == SHOWDUINO_CMD_ORIGIN_SHOW) audioNodeStateNoteComms();
  // AUD-M08 (Round 3): remember the last routed seq from the P4 for
  // the reconcile snapshot (LASTSEQ).
  if (origin == SHOWDUINO_CMD_ORIGIN_SHOW && sequence && strcmp(command, "AUDIO:NODE:RECONCILE")) sLastRoutedSeq = sequence;
  if (handleSoundCommand(command, sequence, origin)) return;

  // Round-2 pause/resume: show-clock commands arrive unwrapped as
  // AUDIO:NODE:SHOW:CLOCK|PAUSE|RESUME:<showMs> (P4 broadcast). They
  // run before the ownership gate: a pause must freeze playback even
  // when the node has not seen a fresh grant. PAUSE freezes the codec
  // (audioPlaybackPause); RESUME continues from the frozen position.
  // Emergency refuses them, and a pause interrupted by ESTOP stays
  // refused after the clear until a fresh show (SHOW:CLOCK:0).
  if (!strncmp(command, "AUDIO:NODE:SHOW:", 17)) {
    const char *bare = command + 11;  // "SHOW:PAUSE:<showMs>"
    const bool emergency = (audioNodeState() == SHOWDUINO_AUDIO_ST_EMERGENCY);
    uint32_t showMs = 0;
    if (ShowduinoShowClock::ShowClock::parseShowTime(bare, "SHOW:PAUSE:", &showMs)) {
      char line[64];
      if (sShowClock.pause(showMs, millis(), emergency)) {
        if (audioPlaybackActive()) {
          audioPlaybackPause();
          audioNodeStateSet(SHOWDUINO_AUDIO_ST_PAUSED);
        }
        snprintf(line, sizeof(line), "AUDIO:SHOW:PAUSED:%lu", (unsigned long)showMs);
      } else {
        snprintf(line, sizeof(line), "AUDIO:SHOW:PAUSE:REJECTED:EMERGENCY");
      }
      report(line, sequence);
      return;
    }
    if (ShowduinoShowClock::ShowClock::parseShowTime(bare, "SHOW:RESUME:", &showMs)) {
      char line[64];
      if (sShowClock.estopWhilePaused) {
        snprintf(line, sizeof(line),
                 "AUDIO:SHOW:RESUME:REJECTED:ESTOP_INTERRUPTED_PAUSE");
      } else if (sShowClock.resume(showMs, millis(), emergency)) {
        if (audioPlaybackPaused()) {
          audioPlaybackResume();
          audioNodeStateSet(audioPlaybackLooping() ? SHOWDUINO_AUDIO_ST_LOOPING
                                                   : SHOWDUINO_AUDIO_ST_PLAYING);
        }
        snprintf(line, sizeof(line), "AUDIO:SHOW:RESUMED:%lu", (unsigned long)showMs);
      } else {
        snprintf(line, sizeof(line), "AUDIO:SHOW:RESUME:REJECTED:EMERGENCY");
      }
      report(line, sequence);
      return;
    }
    if (ShowduinoShowClock::ShowClock::parseShowTime(bare, "SHOW:CLOCK:", &showMs)) {
      if (!sShowClock.apply(bare, millis(), emergency)) {
        report("AUDIO:SHOW:CLOCK:REJECTED:EMERGENCY", sequence);
      }
      return;
    }
    report("AUDIO:FAILED:0:BAD_COMMAND", sequence);
    return;
  }

  // AUD-M08 (Round 3): reconcile snapshot query. Read-only: answered
  // even while the emergency is latched (the P4 needs the snapshot
  // most then) and before the ownership gate — a node that just
  // rebooted may not have its grant yet. The snapshot is the node's
  // identity (MAC), last processed routed seq, show-clock view,
  // emergency flag, playback state + asset, and its GPIO22 pixel
  // segment count.
  if (!strcmp(command, "AUDIO:NODE:RECONCILE")) {
    if (!(origin == SHOWDUINO_CMD_ORIGIN_SHOW) || !sequence) return;
    char mac[24];
    char line[ShowduinoReconcileFrames::kMaxSnapshot + 1];
    audioEspNowMacString(mac, sizeof(mac));
    const int formattedLength = snprintf(line, sizeof(line),
             "RECONCILE:SNAPSHOT:AUDIO:ID=%s:LASTSEQ=%lu:SHOWMS=%lu:EM=%u:CLOCK=1:"
             "STATE=%s:ASSET=%s:PIXSEG=%u",
             mac, (unsigned long)sLastRoutedSeq,
             (unsigned long)sShowClock.now(millis()),
             audioNodeState() == SHOWDUINO_AUDIO_ST_EMERGENCY ? 1u : 0u,
             audioNodeStateName(), sActiveRel[0] ? sActiveRel : "-",
             (unsigned)audioPixelEngineActiveSegments());
    const bool sent = ShowduinoReconcileFrames::sendSnapshot(
        line, formattedLength, sizeof(line), sequence, audioEspNowSend);
    if (!sent) Serial.println("[AUDIO] Reconcile snapshot refused or incomplete");
    return;
  }

  char arg[SHOWDUINO_AUDIO_PATH_MAX + 1];
  int volume = -1;
  int fadeMs = -1;
  int pri = -1;
  const ShowduinoAudioCmd cmd =
      showduino_audio_parse_command_ex(command, arg, sizeof(arg), &volume, &fadeMs, &pri);
  const ShowduinoAudioFail ownerGate =
      showduino_audio_owner_can_accept(audioOwnerMode(), cmd, origin);
  if (ownerGate != SHOWDUINO_AUDIO_FAIL_NONE) {
    char line[96];
    audioProtocolFormatRejected(line, sizeof(line), sequence, ownerGate);
    report(line, sequence);
    return;
  }
  if (cmd == SHOWDUINO_AUDIO_CMD_OWN_GRANT) {
    audioOwnerApplyEvent(SHOWDUINO_OWNER_EV_GRANT);
    onOwnerEdges();
    char line[48];
    snprintf(line, sizeof(line), "AUDIO:OWNED:%lu", (unsigned long)sequence);
    report(line, sequence);
    return;
  }
  if (origin == SHOWDUINO_CMD_ORIGIN_SHOW && audioOwnerGranted() &&
      (cmd == SHOWDUINO_AUDIO_CMD_STATUS || cmd == SHOWDUINO_AUDIO_CMD_INVENTORY ||
       showduino_audio_cmd_theatrical(cmd))) {
    audioOwnerApplyEvent(SHOWDUINO_OWNER_EV_KEEP);
  }

  const ShowduinoAudioFail gate = showduino_audio_can_accept(audioNodeState(), cmd);
  if (gate != SHOWDUINO_AUDIO_FAIL_NONE) {
    char line[96];
    audioProtocolFormatRejected(line, sizeof(line), sequence, gate);
    report(line, sequence);
    return;
  }

  // Round-2 retry deduplication for show-origin theatrical commands
  // (VOLUME / STOP / PAUSE / RESUME / FADE / DUCK — and PLAY/LOOP
  // that arrive unwrapped, e.g. from a manual path). Wrapped PLAYs
  // are already deduped by the execution Session in the .ino; this
  // table agrees with it. A duplicate re-sends AUDIO:ACCEPTED without
  // executing again — a retried PLAY must not restart the clip, and a
  // retried STOP must not cut a newer clip. Stale seqs never execute.
  if (origin == SHOWDUINO_CMD_ORIGIN_SHOW && sequence &&
      showduino_audio_cmd_theatrical(cmd)) {
    const ShowduinoCueDedup::DedupResult seen =
        sDedup.shouldExecute(sequence, command);
    if (seen == ShowduinoCueDedup::DedupResult::Duplicate) {
      char acc[48];
      audioProtocolFormatAccepted(acc, sizeof(acc), sequence);
      report(acc, sequence);
      return;
    }
    if (seen == ShowduinoCueDedup::DedupResult::Stale) {
      char line[64];
      snprintf(line, sizeof(line), "AUDIO:FAILED:%lu:STALE", (unsigned long)sequence);
      report(line, sequence);
      return;
    }
  }

  if (cmd == SHOWDUINO_AUDIO_CMD_EMERGENCY_STOP) {
    /* Retrigger protection: P4 keepalive resyncs resend EMERGENCY:STOP on
     * every reconciliation tick while the latch holds (and again on Audio
     * Node reconnect while the P4 remains latched). Only the NORMAL/other
     * -> EMERGENCY transition stops the current track and starts the
     * emergency asset; repeats while already EMERGENCY must not restart it. */
    const bool wasEmergency = (audioNodeState() == SHOWDUINO_AUDIO_ST_EMERGENCY);
    audioOwnerApplyEvent(SHOWDUINO_OWNER_EV_EMERGENCY_STOP);
    audioPixelEngineOnEmergency(true);
    sShowClock.onEmergency(millis());
    if (!wasEmergency) {
      SD_LOGW("EMERGENCY", "ACTIVE");
      stopPlaybackClear();
      audioInputSetEmergency(true);
      audioNodeStateSet(SHOWDUINO_AUDIO_ST_EMERGENCY);
      startEmergencyAsset();
    }
    char line[48];
    snprintf(line, sizeof(line), "AUDIO:EMERGENCY:%lu", (unsigned long)sequence);
    report(line, sequence);
    return;
  }
  if (cmd == SHOWDUINO_AUDIO_CMD_EMERGENCY_CLEAR) {
    const bool wasEmergency = (audioNodeState() == SHOWDUINO_AUDIO_ST_EMERGENCY);
    audioOwnerApplyEvent(SHOWDUINO_OWNER_EV_EMERGENCY_CLEAR);
    onOwnerEdges();
    // The clock latch is NOT cleared here on purpose: if ESTOP fired
    // while paused, RESUME stays refused until a fresh show.
    sShowClock.onEmergencyCleared();
    if (wasEmergency) {
      SD_LOGW("EMERGENCY", "CLEAR");
      stopPlaybackClear();
      SD_LOGI("AUDIO", "Emergency playback STOP");
    }
    audioCodecMute(false);
    audioInputSetEmergency(false);
    audioPixelEngineOnEmergency(false);
    audioPixelEngineBlackout();
    if (wasEmergency) SD_LOGI("PIXEL", "Emergency override released");
    applyMaster((uint8_t)sVolume, false);
    if (audioNodeState() != SHOWDUINO_AUDIO_ST_FAULT &&
        audioNodeState() != SHOWDUINO_AUDIO_ST_NO_STORAGE) {
      audioNodeStateSet(SHOWDUINO_AUDIO_ST_IDLE);
    }
    char line[48];
    snprintf(line, sizeof(line), "AUDIO:IDLE:%lu", (unsigned long)sequence);
    report(line, sequence);
    return;
  }
  if (cmd == SHOWDUINO_AUDIO_CMD_STOP) {
    // AUD-H06: per-clip STOP. A bare STOP stops whatever is playing (the
    // historical behaviour, kept for manual stops, show reset and the
    // emergency path). A tagged STOP ("AUDIO:NODE:STOP:<file>") stops only
    // the clip it names: if a different asset is playing, the tag is
    // ignored and the playing clip is left alone. The node still reports
    // AUDIO:IDLE so the P4 execution receipt completes.
    if (arg[0]) {
      const char *tag = arg[0] == '/' ? arg + 1 : arg;
      if ((audioPlaybackActive() || audioPlaybackPaused()) && sActiveRel[0] &&
          strcmp(sActiveRel, tag) != 0) {
        SD_LOGI("AUDIO", "Tagged STOP ignored: playing %s, tag %s", sActiveRel, tag);
        char line[48];
        snprintf(line, sizeof(line), "AUDIO:IDLE:%lu", (unsigned long)sequence);
        report(line, sequence);
        return;
      }
    }
    if (fadeMs > 0 && audioNodeState() != SHOWDUINO_AUDIO_ST_EMERGENCY &&
        (audioPlaybackActive() || audioPlaybackPaused())) {
      char acc[48];
      audioProtocolFormatAccepted(acc, sizeof(acc), sequence);
      report(acc, sequence);
      audioNodeStateSet(SHOWDUINO_AUDIO_ST_STOPPING);
      fadeStart(audibleVolume(), 0, (uint32_t)fadeMs, true);
      return;
    }
    stopPlaybackClear();
    audioCodecSetVolume((uint8_t)sVolume);
    if (audioNodeState() != SHOWDUINO_AUDIO_ST_FAULT &&
        audioNodeState() != SHOWDUINO_AUDIO_ST_EMERGENCY &&
        audioNodeState() != SHOWDUINO_AUDIO_ST_NO_STORAGE) {
      audioNodeStateSet(SHOWDUINO_AUDIO_ST_IDLE);
    }
    char line[48];
    snprintf(line, sizeof(line), "AUDIO:IDLE:%lu", (unsigned long)sequence);
    report(line, sequence);
    return;
  }
  if (cmd == SHOWDUINO_AUDIO_CMD_PAUSE) {
    if (audioPlaybackPause()) {
      audioNodeStateSet(SHOWDUINO_AUDIO_ST_PAUSED);
      char line[48];
      snprintf(line, sizeof(line), "AUDIO:PAUSED:%lu", (unsigned long)sequence);
      report(line, sequence);
    }
    return;
  }
  if (cmd == SHOWDUINO_AUDIO_CMD_RESUME) {
    if (audioPlaybackResume()) {
      audioNodeStateSet(audioPlaybackLooping() ? SHOWDUINO_AUDIO_ST_LOOPING
                                               : SHOWDUINO_AUDIO_ST_PLAYING);
      char st[96];
      audioProtocolFormatStarted(st, sizeof(st), sequence, sActiveRel);
      report(st, sequence);
    }
    return;
  }
  if (cmd == SHOWDUINO_AUDIO_CMD_VOLUME && showduino_audio_volume_ok(volume)) {
    fadeCancel();
    sDuck = false;
    audioCodecMute(false);
    applyMaster((uint8_t)volume, true);
    char line[32];
    snprintf(line, sizeof(line), "AUDIO:VOLUME:%d", volume);
    report(line, sequence);
    return;
  }
  if (cmd == SHOWDUINO_AUDIO_CMD_DUCK) {
    const uint8_t from = sDuck ? audioStorageConfig().duckVolume : (uint8_t)sVolume;
    sDuck = true;
    fadeStart(from, audioStorageConfig().duckVolume, 250, false);
    char line[32];
    snprintf(line, sizeof(line), "AUDIO:VOLUME:%u", (unsigned)audioStorageConfig().duckVolume);
    report(line, sequence);
    return;
  }
  if (cmd == SHOWDUINO_AUDIO_CMD_UNDUCK) {
    const uint8_t from = sDuck ? audioStorageConfig().duckVolume : (uint8_t)sVolume;
    sDuck = false;
    fadeStart(from, (uint8_t)sVolume, 250, false);
    char line[32];
    snprintf(line, sizeof(line), "AUDIO:VOLUME:%u", (unsigned)sVolume);
    report(line, sequence);
    return;
  }
  if (cmd == SHOWDUINO_AUDIO_CMD_LIBRARY) {
    uint16_t page = 0;
    if (!strcmp(arg, "RESCAN")) {
      audioStorageShowLibraryRescan();
    } else {
      page = (uint16_t)atoi(arg);
    }
    char path[SHOWDUINO_AUDIO_PATH_MAX + 1];
    const uint16_t total = audioStorageShowLibraryCount();
    char line[SHOWDUINO_NODE_COMMAND_MAX];
    const bool havePath = audioStorageShowLibraryPage(page, path, sizeof(path));
    const char *wirePath = havePath ? path + strlen(SHOWDUINO_AUDIO_SHOW_ROOT) + 1 : "";
    snprintf(line, sizeof(line), "AUDIO:LIBRARY:%u:%u:%s",
             (unsigned)page, (unsigned)total, wirePath);
    report(line, sequence);
    return;
  }
  if (cmd == SHOWDUINO_AUDIO_CMD_INVENTORY) {
    auto &names = sInventoryNames;
    const uint16_t total = audioStorageInventory(names, SHOWDUINO_AUDIO_INV_MAX);
    const uint16_t page = (uint16_t)atoi(arg);
    uint16_t start = 0, count = 0;
    showduino_audio_inventory_slice(total, page, &start, &count);
    char line[SHOWDUINO_NODE_COMMAND_MAX];
    size_t n = (size_t)snprintf(line, sizeof(line), "AUDIO:INVENTORY:%u:%u:",
                                (unsigned)page, (unsigned)total);
    for (uint16_t i = 0; i < count && n + 2 < sizeof(line); i++) {
      n += (size_t)snprintf(line + n, sizeof(line) - n, "%s%s",
                            i ? "," : "", names[start + i]);
    }
    report(line, sequence);
    return;
  }
  if (cmd == SHOWDUINO_AUDIO_CMD_STATUS) {
    char line[96];
    const char *fault = showduino_audio_fail_name(audioNodeStateFault());
    if (audioStorageConfigFault() && audioNodeStateFault() == SHOWDUINO_AUDIO_FAIL_NONE) {
      fault = "CONFIG_FAULT";
    }
    audioProtocolFormatStatus(line, sizeof(line), audioNodeStateName(),
                              (uint8_t)sVolume, sActiveRel, fault);
    report(line, sequence);
    char owner[48];
    snprintf(owner, sizeof(owner), "AUDIO:OWNER:%s", audioOwnerModeName());
    report(owner, sequence);
    char caps[SHOWDUINO_NODE_COMMAND_MAX];
    /* Wire-safe CAPS (NODE_COMMAND_MAX=96). Full vocabulary remains in protocol header. */
    snprintf(caps, sizeof(caps),
             "AUDIO:CAPS:WAV,MP3,PLAY,LOOP,STOP,VOL,PAUSE,RESUME,FADE,DUCK,MIC,OWN,PIXEL");
    report(caps, sequence);
    char meta[SHOWDUINO_NODE_COMMAND_MAX];
    snprintf(meta, sizeof(meta), "AUDIO:META:%s:%s:%s",
             SHOWDUINO_AUDIO_NODE_CODEC, audioStorageStateName(),
             audioCodecOutputName());
    report(meta, sequence);
    return;
  }
  if (showduino_audio_cmd_starts_asset(cmd)) {
    const char *rel = arg[0] ? arg : SHOWDUINO_AUDIO_TEST_FILE;
    const bool started = startAsset(rel,
        cmd == SHOWDUINO_AUDIO_CMD_LOOP ? AudioPlayMode::Loop : AudioPlayMode::Once,
        sequence, origin == SHOWDUINO_CMD_ORIGIN_SHOW, fadeMs, pri, 0, volume);
    if (assetStarted) *assetStarted = started;
  }
}

void audioCommandLocalTestToggle() {
  if (audioNodeStateShowControlled() ||
      audioOwnerMode() == SHOWDUINO_OWNER_EMERGENCY) {
    Serial.println("[AUDIO] Local test blocked — P4 owns this node");
    return;
  }
  if (audioPlaybackActive() || audioPlaybackPaused()) {
    Serial.println("[AUDIO] Local test: stop");
    audioCommandApply("AUDIO:NODE:STOP", 0, false);
    return;
  }
  auto &names = sInventoryNames;
  const uint16_t n = audioStorageInventory(names, SHOWDUINO_AUDIO_INV_MAX);
  const char *rel = SHOWDUINO_AUDIO_TEST_FILE;
  if (n > 0) {
    if (sLocalIndex < 0 || sLocalIndex >= n) sLocalIndex = 0;
    rel = names[sLocalIndex];
  }
  Serial.printf("[AUDIO] Local test: %s\n", rel);
  char cmd[96];
  snprintf(cmd, sizeof(cmd), "AUDIO:NODE:PLAY:%s", rel);
  audioCommandApply(cmd, 0, false);
}

void audioCommandLocalStop() {
  audioCommandApply("AUDIO:NODE:STOP", 0, false);
}

static void stepLocal(int dir) {
  auto &names = sInventoryNames;
  const uint16_t n = audioStorageInventory(names, SHOWDUINO_AUDIO_INV_MAX);
  if (n == 0) {
    Serial.println("[AUDIO] No local assets");
    return;
  }
  sLocalIndex = (int16_t)((sLocalIndex + dir + (int)n) % (int)n);
  Serial.printf("[AUDIO] Select %s\n", names[sLocalIndex]);
}

void audioCommandLocalPrev() { stepLocal(-1); }
void audioCommandLocalNext() { stepLocal(1); }

void audioCommandNudgeVolume(int delta) {
  fadeCancel();
  sDuck = false;
  applyMaster((uint8_t)showduino_audio_clamp_volume((int)sVolume + delta), true);
  Serial.printf("[AUDIO] Volume %u\n", (unsigned)sVolume);
}

void audioCommandAnnounce() {
  char mac[24];
  char line[96];
  audioEspNowMacString(mac, sizeof(mac));
  audioProtocolFormatAnnounce(line, sizeof(line), mac, SHOWDUINO_AUDIO_NODE_FW,
                              audioNodeStateName());
  audioEspNowSend(line, 0);
  snprintf(line, sizeof(line),
           "AUDIO:CAPS:WAV,MP3,PLAY,LOOP,STOP,VOL,PAUSE,RESUME,FADE,DUCK,MIC,OWN,PIXEL");
  audioEspNowSend(line, 0);
}

void audioCommandService() {
  if (sFadeOn) {
    const uint32_t elapsed = millis() - sFadeStart;
    const uint8_t lvl = showduino_audio_fade_level(sFadeFrom, sFadeTo, elapsed, sFadeDur);
    audioCodecSetVolume(lvl);
    if (elapsed >= sFadeDur) {
      const bool stop = sFadeStop;
      fadeCancel();
      if (stop) {
        stopPlaybackClear();
        audioCodecSetVolume((uint8_t)sVolume);
        if (audioNodeState() != SHOWDUINO_AUDIO_ST_FAULT &&
            audioNodeState() != SHOWDUINO_AUDIO_ST_EMERGENCY &&
            audioNodeState() != SHOWDUINO_AUDIO_ST_NO_STORAGE) {
          audioNodeStateSet(SHOWDUINO_AUDIO_ST_IDLE);
        }
        char line[48];
        snprintf(line, sizeof(line), "AUDIO:IDLE:%lu", (unsigned long)sActiveSeq);
        report(line, sActiveSeq);
      }
    }
  }

  if (audioPlaybackJustCompleted()) {
    fadeCancel();
    audioInputOnPlaybackStop();
    char line[96];
    audioProtocolFormatCompleted(line, sizeof(line), sActiveSeq, sActiveRel);
    report(line, sActiveSeq);
    /* A completed/looped-out emergency asset must not drop the node out of
     * EMERGENCY — only an explicit EMERGENCY:CLEAR may do that. */
    if (audioNodeState() != SHOWDUINO_AUDIO_ST_EMERGENCY) {
      audioNodeStateSet(SHOWDUINO_AUDIO_ST_IDLE);
    }
    sActiveRel[0] = '\0';
  }
  if (audioPlaybackJustFailed()) {
    fadeCancel();
    audioInputOnPlaybackStop();
    char line[96];
    audioProtocolFormatFailed(line, sizeof(line), sActiveSeq, SHOWDUINO_AUDIO_FAIL_UNSUPPORTED);
    report(line, sActiveSeq);
    if (audioNodeState() != SHOWDUINO_AUDIO_ST_EMERGENCY) {
      audioNodeStateSet(SHOWDUINO_AUDIO_ST_IDLE);
    }
  }

  if (audioStorageJustRemoved()) {
    stopPlaybackClear();
    audioNodeStateSetFault(SHOWDUINO_AUDIO_FAIL_NO_STORAGE);
    audioNodeStateSet(SHOWDUINO_AUDIO_ST_NO_STORAGE);
    report("AUDIO:FAILED:0:NO_STORAGE", 0);
  }
  if (audioStorageJustInserted()) {
    if (audioNodeState() == SHOWDUINO_AUDIO_ST_NO_STORAGE ||
        audioNodeState() == SHOWDUINO_AUDIO_ST_FAULT) {
      audioNodeStateClearFault();
      audioNodeStateSet(SHOWDUINO_AUDIO_ST_IDLE);
    }
  }

  audioOwnerTick();
  onOwnerEdges();
  audioEspNowService();
  if (sApDueMs && (int32_t)(millis() - sApDueMs) >= 0) {
    sApDueMs = 0;
    audioWebEnsure();
  }
  audioWebService();

  const uint32_t announceMs =
      (audioOwnerMode() == SHOWDUINO_OWNER_SHOW_CONTROLLED)
          ? SHOWDUINO_AUDIO_ANNOUNCE_MS
          : SHOWDUINO_AUDIO_ANNOUNCE_SEARCH_MS;
  if ((millis() - sLastAnnounce) >= announceMs) {
    sLastAnnounce = millis();
    audioCommandAnnounce();
  }
}

uint8_t audioCommandVolume() { return (uint8_t)sVolume; }
bool audioCommandDucking() { return sDuck; }
uint32_t audioCommandLastStartLatencyMs() { return sStartLatencyMs; }
