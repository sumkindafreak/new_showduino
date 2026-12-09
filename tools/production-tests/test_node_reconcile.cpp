// Round-3 M08 host tests: node reconnection + state reconciliation.
// Pure protocol header only — no Arduino, no hardware. Run via
// tools/production-tests/run_tests.sh (node_reconcile_tests).
//
// Covers: snapshot parsing (all four kinds, malformed input), the
// handshake session timeout, the seq epoch (reconnect turns the epoch,
// pre-outage seqs are dead, nodeSaw), and reconcileNode() per show
// phase — RUNNING / PAUSED / STOPPED / EMERGENCY — for stale-output
// detection, expired-cue prevention, duplicate prevention (existing
// CueDedup, no second scheme), safety-output non-restore, emergency
// conflict rejection, identity mismatch, and clock resync.
#include <cassert>
#include <cstdio>
#include <cstring>
#include "showduino_node_reconcile.h"

using namespace ShowduinoNodeReconcile;
using namespace ShowduinoCuePolicy;

static int checks = 0;
#define CHECK(x) do { ++checks; assert(x); } while (0)

static bool hasAction(const ReconcileOutcome &o, ActionKind k, const char *cmdSub) {
  for (uint8_t i = 0; i < o.actionCount; ++i) {
    if (o.actions[i].kind != k) continue;
    if (!cmdSub) return true;
    if (strstr(o.actions[i].command, cmdSub)) return true;
  }
  return false;
}
static bool hasReason(const ReconcileOutcome &o, const char *sub) {
  for (uint8_t i = 0; i < o.actionCount; ++i) {
    if (strstr(o.actions[i].reason, sub)) return true;
  }
  return false;
}

static NodeSnapshot snapAudio(const char *line) {
  NodeSnapshot s;
  CHECK(parseSnapshot(line, s));
  return s;
}
static ExpectedState expAudio(const char *id) {
  ExpectedState e;
  e.kind = NodeKind::Audio;
  strncpy(e.nodeId, id, sizeof(e.nodeId) - 1);
  return e;
}

int main() {
  // ---- 1. Snapshot parsing -------------------------------------------
  {
    NodeSnapshot s;
    CHECK(parseSnapshot(
        "RECONCILE:SNAPSHOT:AUDIO:ID=AUDIO-01:LASTSEQ=87:SHOWMS=45200:EM=0:CLOCK=1:"
        "STATE=LOOPING:ASSET=bed.wav:PIXSEG=2",
        s));
    CHECK(s.valid && s.kind == NodeKind::Audio);
    CHECK(!strcmp(s.nodeId, "AUDIO-01"));
    CHECK(s.haveLastSeq && s.lastSeq == 87);
    CHECK(s.haveShowMs && s.showMs == 45200);
    CHECK(!s.emergency && s.clockCapable);
    CHECK(s.audioActive && s.audioLooping);
    CHECK(!strcmp(s.audioAsset, "bed.wav"));
    CHECK(s.pixelActive && s.pixelActiveSegments == 2);
  }
  {
    NodeSnapshot s;
    CHECK(parseSnapshot(
        "RECONCILE:SNAPSHOT:PIXEL:ID=PIXEL-01:LASTSEQ=41:SHOWMS=45200:EM=0:CLOCK=1:"
        "SEGMENTS=3:BRIGHTNESS=200",
        s));
    CHECK(s.valid && s.kind == NodeKind::Pixel && s.pixelActiveSegments == 3);
    CHECK(s.pixelBrightness == 200 && !s.audioActive);
  }
  {
    NodeSnapshot s;
    CHECK(parseSnapshot(
        "RECONCILE:SNAPSHOT:LAMP:ID=LAMP-01:LASTSEQ=9:SHOWMS=1000:EM=0:CLOCK=1:"
        "FX=UNSTABLE_FLAME:ACTIVE=1",
        s));
    CHECK(s.valid && s.kind == NodeKind::Lamp && s.lampActive);
    CHECK(!strcmp(s.lampFx, "UNSTABLE_FLAME"));
  }
  {
    NodeSnapshot s;
    CHECK(parseSnapshot(
        "RECONCILE:SNAPSHOT:MOSFET:ID=MOSFET-01:LASTSEQ=15:SHOWMS=1000:EM=0:CLOCK=1:"
        "O=100,0,50,0",
        s));
    CHECK(s.valid && s.kind == NodeKind::Mosfet && s.mosfetAnyOn);
    CHECK(s.mosfetLevels[0] == 100 && s.mosfetLevels[1] == 0 && s.mosfetLevels[2] == 50);
  }
  {
    // Unknown keys are ignored (forward compat); '-' means "none".
    NodeSnapshot s;
    CHECK(parseSnapshot(
        "RECONCILE:SNAPSHOT:AUDIO:ID=AUDIO-01:LASTSEQ=0:EM=0:CLOCK=1:STATE=IDLE:ASSET=-:FUTURE=9",
        s));
    CHECK(s.valid && !s.haveLastSeq && s.lastSeq == 0 && !s.haveShowMs);
    CHECK(!s.audioActive && s.audioAsset[0] == '\0');
  }
  {
    // Malformed input is refused, never half-parsed.
    NodeSnapshot s;
    CHECK(!parseSnapshot("", s) && !s.valid);
    CHECK(!parseSnapshot("STATUS:IDLE:V80:-:NONE", s));
    CHECK(!parseSnapshot("RECONCILE:SNAPSHOT:WAT:ID=X:EM=0:CLOCK=1", s));
    CHECK(!parseSnapshot("RECONCILE:SNAPSHOT:AUDIO:EM=0:CLOCK=1:STATE=IDLE", s));  // no ID
    // A missing or invalid level vector is not evidence that outputs are off.
    NodeSnapshot m;
    CHECK(!parseSnapshot("RECONCILE:SNAPSHOT:MOSFET:ID=M1:EM=0:CLOCK=1:O=101,0,0,0", m));
    CHECK(!m.valid && !strcmp(m.parseError, "BAD_LEVELS"));
    CHECK(!parseSnapshot("RECONCILE:SNAPSHOT:MOSFET:ID=M1:EM=0:CLOCK=1", m));
    CHECK(!m.valid && !strcmp(m.parseError, "MISSING_LEVELS"));
    CHECK(!parseSnapshot("RECONCILE:SNAPSHOT:MOSFET:ID=M1:EM=0:CLOCK=1:O=0,0,0", m));
    CHECK(!parseSnapshot("RECONCILE:SNAPSHOT:MOSFET:ID=M1:EM=0:CLOCK=1:O=0,0,0,0,0", m));
    CHECK(!parseSnapshot("RECONCILE:SNAPSHOT:MOSFET:ID=M1:EM=0:CLOCK=1:O=0,x,0,0", m));
    CHECK(!parseSnapshot("RECONCILE:SNAPSHOT:MOSFET:ID=M1:EM=0:CLOCK=1:O=0,0,0,0:O=100,0,0,0", m));
    CHECK(!m.valid && !strcmp(m.parseError, "DUPLICATE_LEVELS"));
    CHECK(parseSnapshot("RECONCILE:SNAPSHOT:MOSFET:ID=M1:EM=0:CLOCK=1:O=0,0,0,0", m));
    CHECK(m.valid && !m.mosfetAnyOn);
  }

  {
    // Production Audio and C3 Lamp report colon-delimited MAC identities.
    NodeSnapshot s;
    CHECK(parseSnapshot("RECONCILE:SNAPSHOT:AUDIO:ID=AA:BB:CC:DD:EE:FF:LASTSEQ=87:SHOWMS=45200:EM=0:CLOCK=1:STATE=LOOPING:ASSET=bed.wav:PIXSEG=2", s));
    CHECK(!strcmp(s.nodeId, "AA:BB:CC:DD:EE:FF"));
    CHECK(s.lastSeq == 87 && s.audioLooping && !strcmp(s.audioAsset, "bed.wav"));
    CHECK(parseSnapshot("RECONCILE:SNAPSHOT:LAMP:ID=01:23:45:67:89:ab:LASTSEQ=9:SHOWMS=1000:EM=0:CLOCK=1:FX=UNSTABLE_FLAME:ACTIVE=1", s));
    CHECK(!strcmp(s.nodeId, "01:23:45:67:89:ab") && s.lampActive);
    CHECK(!parseSnapshot("RECONCILE:SNAPSHOT:AUDIO:ID=AA:BB:CC:DD:EE:FF:ID=AUDIO-99:STATE=IDLE", s));
    CHECK(!s.valid && !strcmp(s.parseError, "DUPLICATE_ID"));
  }

  // ---- 2. Phase mapping ------------------------------------------------
  CHECK(phaseForShowState(SHOW_STATE_RUNNING) == ShowPhase::Running);
  CHECK(phaseForShowState(SHOW_STATE_PAUSED) == ShowPhase::Paused);
  CHECK(phaseForShowState(SHOW_STATE_EMERGENCY_STOP) == ShowPhase::Emergency);
  CHECK(phaseForShowState(SHOW_STATE_IDLE) == ShowPhase::Stopped);
  CHECK(phaseForShowState(SHOW_STATE_SHOW_LOADED) == ShowPhase::Stopped);
  CHECK(phaseForShowState(SHOW_STATE_FINISHED) == ShowPhase::Stopped);
  CHECK(phaseForShowState(SHOW_STATE_ERROR) == ShowPhase::Stopped);
  CHECK(!strcmp(phaseName(ShowPhase::Running), "RUNNING"));
  CHECK(!strcmp(kindName(NodeKind::Mosfet), "MOSFET"));

  // ---- 3. Reconcile session: timeout -----------------------------------
  {
    ReconcileSession sess;
    sess.begin(1000);
    CHECK(sess.awaiting());
    CHECK(!sess.tick(2999));   // 1999 ms: still waiting
    CHECK(sess.tick(3000));    // 2000 ms: timed out
    CHECK(sess.state == ReconcileSession::TimedOut);
    CHECK(!sess.tick(9000));   // timeout fires exactly once
    ReconcileSession s2;
    s2.begin(0);
    CHECK(s2.onSnapshot(500));
    CHECK(s2.state == ReconcileSession::Complete);
    CHECK(!s2.tick(99999));    // complete sessions never time out
  }

  // ---- 4. Seq epoch: reconnect turns the epoch --------------------------
  {
    NodeSeqEpoch ep;
    CHECK(ep.epoch == 0);
    ep.noteReconnect();
    CHECK(ep.epoch == 1);
    // A resume issued this epoch executes once...
    CHECK(ep.shouldResume(1000, "AUDIO:NODE:LOOP:bed.wav") ==
          ShowduinoCueDedup::DedupResult::Execute);
    // ...a repeat of the same (seq, command) is a Duplicate...
    CHECK(ep.shouldResume(1000, "AUDIO:NODE:LOOP:bed.wav") ==
          ShowduinoCueDedup::DedupResult::Duplicate);
    // ...and the same seq for another command is Stale.
    CHECK(ep.shouldResume(1000, "AUDIO:NODE:PLAY:roar.wav") ==
          ShowduinoCueDedup::DedupResult::Stale);
    // A reconnect clears the table: the old seq is dead, a fresh seq
    // is needed, and nodeSaw forgets what the node had seen.
    ep.noteSnapshot(1000);
    CHECK(ep.nodeSaw(1000) && ep.nodeSaw(999) && !ep.nodeSaw(1001));
    ep.noteReconnect();
    CHECK(ep.epoch == 2);
    CHECK(!ep.haveNodeLastSeq && !ep.nodeSaw(1000));
    CHECK(ep.shouldResume(1000, "AUDIO:NODE:LOOP:bed.wav") ==
          ShowduinoCueDedup::DedupResult::Execute);  // fresh epoch, fresh table
    // Peek does not record: a resume that was only peeked (deferred,
    // never sent) is still re-issuable; once the link records it as
    // sent, the same (seq, command) peeks as a Duplicate.
    NodeSeqEpoch ep2;
    ep2.noteReconnect();
    CHECK(ep2.peekResume(2000, "AUDIO:NODE:LOOP:bed.wav") ==
          ShowduinoCueDedup::DedupResult::Execute);
    CHECK(ep2.peekResume(2000, "AUDIO:NODE:LOOP:bed.wav") ==
          ShowduinoCueDedup::DedupResult::Execute);  // peeked twice: still free
    ep2.noteResumeSent(2000, "AUDIO:NODE:LOOP:bed.wav");
    CHECK(ep2.peekResume(2000, "AUDIO:NODE:LOOP:bed.wav") ==
          ShowduinoCueDedup::DedupResult::Duplicate);
    CHECK(ep2.peekResume(2000, "AUDIO:NODE:PLAY:roar.wav") ==
          ShowduinoCueDedup::DedupResult::Stale);
    // Half-range wraparound: node saw seq near 2^32, a small seq is newer.
    ep.noteSnapshot(0xFFFFFFF0u);
    CHECK(ep.nodeSaw(0xFFFFFFF0u));
    CHECK(!ep.nodeSaw(5));  // 5 is newer than 0xFFFFFFF0, not seen
    CHECK(ep.nodeSaw(0xFFFFFFEFu));
  }

  // ---- 5. Audio RUNNING: stale loop stopped -----------------------------
  {
    NodeSeqEpoch ep;
    ep.noteReconnect();
    ExpectedState e = expAudio("AUDIO-01");  // nothing wanted
    NodeSnapshot s = snapAudio(
        "RECONCILE:SNAPSHOT:AUDIO:ID=AUDIO-01:LASTSEQ=87:SHOWMS=45200:EM=0:CLOCK=1:"
        "STATE=LOOPING:ASSET=bed.wav");
    ReconcileOutcome o = reconcileNode(s, e, ShowPhase::Running, 45200, &ep, 1000);
    CHECK(hasAction(o, ActionKind::StopOutput, "AUDIO:NODE:STOP"));
    CHECK(o.stopped == 1 && o.resumed == 0 && !o.needsOperator);
    CHECK(hasReason(o, "STALE_AUDIO"));
  }
  // ---- 6. Audio RUNNING: matching loop kept, clock in sync --------------
  {
    NodeSeqEpoch ep;
    ep.noteReconnect();
    ExpectedState e = expAudio("AUDIO-01");
    e.wanted.audioWanted = true;
    e.wanted.audioLoop = true;
    strncpy(e.wanted.audioAsset, "bed.wav", sizeof(e.wanted.audioAsset) - 1);
    strncpy(e.wanted.audioCommand, "AUDIO:NODE:LOOP:bed.wav",
            sizeof(e.wanted.audioCommand) - 1);
    NodeSnapshot s = snapAudio(
        "RECONCILE:SNAPSHOT:AUDIO:ID=AUDIO-01:LASTSEQ=87:SHOWMS=45200:EM=0:CLOCK=1:"
        "STATE=LOOPING:ASSET=bed.wav");
    ReconcileOutcome o = reconcileNode(s, e, ShowPhase::Running, 45200, &ep, 1000);
    CHECK(hasAction(o, ActionKind::Keep, nullptr));
    CHECK(o.kept == 1 && o.stopped == 0 && o.resumed == 0);
  }
  // ---- 7. Audio RUNNING: idle node, wanted loop resumed (fresh seq) -----
  {
    NodeSeqEpoch ep;
    ep.noteReconnect();
    ExpectedState e = expAudio("AUDIO-01");
    e.wanted.audioWanted = true;
    e.wanted.audioLoop = true;
    strncpy(e.wanted.audioAsset, "bed.wav", sizeof(e.wanted.audioAsset) - 1);
    strncpy(e.wanted.audioCommand, "AUDIO:NODE:LOOP:bed.wav",
            sizeof(e.wanted.audioCommand) - 1);
    NodeSnapshot s = snapAudio(
        "RECONCILE:SNAPSHOT:AUDIO:ID=AUDIO-01:LASTSEQ=87:SHOWMS=45200:EM=0:CLOCK=1:"
        "STATE=IDLE:ASSET=-");
    ReconcileOutcome o = reconcileNode(s, e, ShowPhase::Running, 45200, &ep, 1000);
    CHECK(hasAction(o, ActionKind::ResumeOutput, "AUDIO:NODE:LOOP:bed.wav"));
    CHECK(o.resumed == 1);
    // A repeated snapshot must not double-fire the resume: once the
    // link records the resume as sent (same per-epoch base seq), the
    // second run peeks it as a Duplicate and skips it.
    ep.noteResumeSent(1000, "AUDIO:NODE:LOOP:bed.wav");
    ReconcileOutcome o2 = reconcileNode(s, e, ShowPhase::Running, 45200, &ep, 1000);
    CHECK(!hasAction(o2, ActionKind::ResumeOutput, nullptr));
    CHECK(hasAction(o2, ActionKind::SkipDuplicate, nullptr));
    CHECK(o2.resumed == 0);
    // ...but a resume that was only ever peeked (deferred, never sent)
    // stays re-issuable on the next run with the same base.
    NodeSeqEpoch epFresh;
    epFresh.noteReconnect();
    ReconcileOutcome d1 = reconcileNode(s, e, ShowPhase::Running, 45200, &epFresh, 1000);
    CHECK(hasAction(d1, ActionKind::ResumeOutput, "AUDIO:NODE:LOOP:bed.wav"));
    ReconcileOutcome d2 = reconcileNode(s, e, ShowPhase::Running, 45200, &epFresh, 1000);
    CHECK(hasAction(d2, ActionKind::ResumeOutput, "AUDIO:NODE:LOOP:bed.wav"));
  }
  // ---- 8. Audio RUNNING: one-shot PLAY never replayed -------------------
  {
    NodeSeqEpoch ep;
    ep.noteReconnect();
    ExpectedState e = expAudio("AUDIO-01");
    e.wanted.audioWanted = true;
    e.wanted.audioLoop = false;  // one-shot PLAY
    strncpy(e.wanted.audioAsset, "roar.wav", sizeof(e.wanted.audioAsset) - 1);
    strncpy(e.wanted.audioCommand, "AUDIO:NODE:PLAY:roar.wav",
            sizeof(e.wanted.audioCommand) - 1);
    NodeSnapshot s = snapAudio(
        "RECONCILE:SNAPSHOT:AUDIO:ID=AUDIO-01:LASTSEQ=87:SHOWMS=45200:EM=0:CLOCK=1:"
        "STATE=IDLE:ASSET=-");
    ReconcileOutcome o = reconcileNode(s, e, ShowPhase::Running, 45200, &ep, 1000);
    CHECK(!hasAction(o, ActionKind::ResumeOutput, nullptr));
    CHECK(hasReason(o, "ONE_SHOT_GONE:roar.wav"));
    CHECK(o.resumed == 0);
  }
  // ---- 9. Audio RUNNING: wanted loop expired — no resume ----------------
  {
    NodeSeqEpoch ep;
    ep.noteReconnect();
    ExpectedState e = expAudio("AUDIO-01");
    e.wanted.audioWanted = true;
    e.wanted.audioLoop = true;
    e.wanted.untilMs = 40000;  // loop was wanted only until showMs 40000
    strncpy(e.wanted.audioAsset, "bed.wav", sizeof(e.wanted.audioAsset) - 1);
    strncpy(e.wanted.audioCommand, "AUDIO:NODE:LOOP:bed.wav",
            sizeof(e.wanted.audioCommand) - 1);
    NodeSnapshot s = snapAudio(
        "RECONCILE:SNAPSHOT:AUDIO:ID=AUDIO-01:LASTSEQ=87:SHOWMS=45200:EM=0:CLOCK=1:"
        "STATE=IDLE:ASSET=-");
    ReconcileOutcome o = reconcileNode(s, e, ShowPhase::Running, 45200, &ep, 1000);
    CHECK(!hasAction(o, ActionKind::ResumeOutput, nullptr));
    CHECK(hasAction(o, ActionKind::SkipExpired, nullptr));
    // ...and if the node is STILL looping past the expiry, stop it.
    NodeSnapshot s2 = snapAudio(
        "RECONCILE:SNAPSHOT:AUDIO:ID=AUDIO-01:LASTSEQ=87:SHOWMS=45200:EM=0:CLOCK=1:"
        "STATE=LOOPING:ASSET=bed.wav");
    ReconcileOutcome o2 = reconcileNode(s2, e, ShowPhase::Running, 45200, &ep, 1001);
    CHECK(hasAction(o2, ActionKind::StopOutput, "AUDIO:NODE:STOP"));
  }
  // ---- 10. Audio RUNNING: wrong asset stopped, wanted loop resumed ------
  {
    NodeSeqEpoch ep;
    ep.noteReconnect();
    ExpectedState e = expAudio("AUDIO-01");
    e.wanted.audioWanted = true;
    e.wanted.audioLoop = true;
    strncpy(e.wanted.audioAsset, "bed.wav", sizeof(e.wanted.audioAsset) - 1);
    strncpy(e.wanted.audioCommand, "AUDIO:NODE:LOOP:bed.wav",
            sizeof(e.wanted.audioCommand) - 1);
    NodeSnapshot s = snapAudio(
        "RECONCILE:SNAPSHOT:AUDIO:ID=AUDIO-01:LASTSEQ=87:SHOWMS=45200:EM=0:CLOCK=1:"
        "STATE=PLAYING:ASSET=roar.wav");
    ReconcileOutcome o = reconcileNode(s, e, ShowPhase::Running, 45200, &ep, 1000);
    CHECK(hasAction(o, ActionKind::StopOutput, "AUDIO:NODE:STOP"));
    CHECK(hasAction(o, ActionKind::ResumeOutput, "AUDIO:NODE:LOOP:bed.wav"));
    // Stop comes before resume in the action order.
    int stopIdx = -1, resumeIdx = -1;
    for (uint8_t i = 0; i < o.actionCount; ++i) {
      if (o.actions[i].kind == ActionKind::StopOutput) stopIdx = (int)i;
      if (o.actions[i].kind == ActionKind::ResumeOutput) resumeIdx = (int)i;
    }
    CHECK(stopIdx >= 0 && resumeIdx > stopIdx);
  }
  // ---- 11. Audio RUNNING: node paused while show runs -> clock resume ---
  {
    NodeSeqEpoch ep;
    ep.noteReconnect();
    ExpectedState e = expAudio("AUDIO-01");
    e.wanted.audioWanted = true;
    e.wanted.audioLoop = true;
    strncpy(e.wanted.audioAsset, "bed.wav", sizeof(e.wanted.audioAsset) - 1);
    strncpy(e.wanted.audioCommand, "AUDIO:NODE:LOOP:bed.wav",
            sizeof(e.wanted.audioCommand) - 1);
    NodeSnapshot s = snapAudio(
        "RECONCILE:SNAPSHOT:AUDIO:ID=AUDIO-01:LASTSEQ=87:SHOWMS=45000:EM=0:CLOCK=1:"
        "STATE=PAUSED:ASSET=bed.wav");
    ReconcileOutcome o = reconcileNode(s, e, ShowPhase::Running, 45200, &ep, 1000);
    CHECK(hasAction(o, ActionKind::ResyncClock, "AUDIO:NODE:SHOW:RESUME:45200"));
  }
  // ---- 12. Audio RUNNING: clock drift resync, in-sync stays quiet -------
  {
    NodeSeqEpoch ep;
    ep.noteReconnect();
    ExpectedState e = expAudio("AUDIO-01");
    NodeSnapshot drift = snapAudio(
        "RECONCILE:SNAPSHOT:AUDIO:ID=AUDIO-01:LASTSEQ=87:SHOWMS=40000:EM=0:CLOCK=1:"
        "STATE=IDLE:ASSET=-");
    ReconcileOutcome o = reconcileNode(drift, e, ShowPhase::Running, 45200, &ep, 1000);
    CHECK(hasAction(o, ActionKind::ResyncClock, "AUDIO:NODE:SHOW:CLOCK:45200"));
    NodeSnapshot inSync = snapAudio(
        "RECONCILE:SNAPSHOT:AUDIO:ID=AUDIO-01:LASTSEQ=87:SHOWMS=45100:EM=0:CLOCK=1:"
        "STATE=IDLE:ASSET=-");
    ReconcileOutcome o2 = reconcileNode(inSync, e, ShowPhase::Running, 45200, &ep, 1001);
    CHECK(!hasAction(o2, ActionKind::ResyncClock, nullptr));  // 100 ms drift: quiet
    // No clock capability at all: flagged, never silently assumed.
    NodeSnapshot noClock = snapAudio(
        "RECONCILE:SNAPSHOT:AUDIO:ID=AUDIO-01:LASTSEQ=87:SHOWMS=45200:EM=0:CLOCK=0:"
        "STATE=IDLE:ASSET=-");
    ReconcileOutcome o3 = reconcileNode(noClock, e, ShowPhase::Running, 45200, &ep, 1002);
    CHECK(hasReason(o3, "NO_CLOCK_CAP_OLD_FIRMWARE") && o3.needsOperator);
  }

  // ---- 13. PAUSED: stale stopped, resume deferred, clock frozen ---------
  {
    NodeSeqEpoch ep;
    ep.noteReconnect();
    ExpectedState e = expAudio("AUDIO-01");
    e.wanted.audioWanted = true;
    e.wanted.audioLoop = true;
    strncpy(e.wanted.audioAsset, "bed.wav", sizeof(e.wanted.audioAsset) - 1);
    strncpy(e.wanted.audioCommand, "AUDIO:NODE:LOOP:bed.wav",
            sizeof(e.wanted.audioCommand) - 1);
    // Idle node + wanted loop while paused: deferred, never resumed.
    NodeSnapshot idle = snapAudio(
        "RECONCILE:SNAPSHOT:AUDIO:ID=AUDIO-01:LASTSEQ=87:SHOWMS=45000:EM=0:CLOCK=1:"
        "STATE=IDLE:ASSET=-");
    ReconcileOutcome o = reconcileNode(idle, e, ShowPhase::Paused, 45000, &ep, 1000);
    CHECK(!hasAction(o, ActionKind::ResumeOutput, nullptr));
    CHECK(hasAction(o, ActionKind::DeferToResume, nullptr));
    CHECK(o.deferred == 1);
    // Stale audio while paused is still stopped.
    NodeSnapshot stale = snapAudio(
        "RECONCILE:SNAPSHOT:AUDIO:ID=AUDIO-01:LASTSEQ=87:SHOWMS=45000:EM=0:CLOCK=1:"
        "STATE=LOOPING:ASSET=roar.wav");
    ExpectedState none = expAudio("AUDIO-01");
    ReconcileOutcome o2 = reconcileNode(stale, none, ShowPhase::Paused, 45000, &ep, 1001);
    CHECK(hasAction(o2, ActionKind::StopOutput, "AUDIO:NODE:STOP"));
    // Clock resync while paused uses the frozen PAUSE line, not CLOCK.
    NodeSnapshot drift = snapAudio(
        "RECONCILE:SNAPSHOT:AUDIO:ID=AUDIO-01:LASTSEQ=87:SHOWMS=40000:EM=0:CLOCK=1:"
        "STATE=IDLE:ASSET=-");
    ReconcileOutcome o3 = reconcileNode(drift, none, ShowPhase::Paused, 45000, &ep, 1002);
    CHECK(hasAction(o3, ActionKind::ResyncClock, "AUDIO:NODE:SHOW:PAUSE:45000"));
  }

  // ---- 14. STOPPED: everything still running is stopped ------------------
  {
    NodeSeqEpoch ep;
    ep.noteReconnect();
    ExpectedState e = expAudio("AUDIO-01");
    e.wanted.audioWanted = true;  // even a wanted loop is stale now
    e.wanted.audioLoop = true;
    strncpy(e.wanted.audioAsset, "bed.wav", sizeof(e.wanted.audioAsset) - 1);
    strncpy(e.wanted.audioCommand, "AUDIO:NODE:LOOP:bed.wav",
            sizeof(e.wanted.audioCommand) - 1);
    NodeSnapshot s = snapAudio(
        "RECONCILE:SNAPSHOT:AUDIO:ID=AUDIO-01:LASTSEQ=87:SHOWMS=45200:EM=0:CLOCK=1:"
        "STATE=LOOPING:ASSET=bed.wav");
    ReconcileOutcome o = reconcileNode(s, e, ShowPhase::Stopped, 45200, &ep, 1000);
    CHECK(hasAction(o, ActionKind::StopOutput, "AUDIO:NODE:STOP"));
    CHECK(o.resumed == 0 && !hasAction(o, ActionKind::ResyncClock, nullptr));
  }
  // ---- 15. EMERGENCY: stop all, refuse every restore ---------------------
  {
    NodeSeqEpoch ep;
    ep.noteReconnect();
    ExpectedState e = expAudio("AUDIO-01");
    e.wanted.audioWanted = true;
    e.wanted.audioLoop = true;
    strncpy(e.wanted.audioAsset, "bed.wav", sizeof(e.wanted.audioAsset) - 1);
    strncpy(e.wanted.audioCommand, "AUDIO:NODE:LOOP:bed.wav",
            sizeof(e.wanted.audioCommand) - 1);
    // (a) node still looping during emergency: stopped, nothing resumed.
    NodeSnapshot s = snapAudio(
        "RECONCILE:SNAPSHOT:AUDIO:ID=AUDIO-01:LASTSEQ=87:SHOWMS=45200:EM=1:CLOCK=1:"
        "STATE=LOOPING:ASSET=bed.wav");
    ReconcileOutcome o = reconcileNode(s, e, ShowPhase::Emergency, 45200, &ep, 1000);
    CHECK(hasAction(o, ActionKind::StopOutput, "AUDIO:NODE:STOP"));
    CHECK(o.resumed == 0 && o.emergencyConflict && o.needsOperator);
    CHECK(!hasAction(o, ActionKind::ResyncClock, nullptr));
    // (b) node idle during emergency, loop wanted: rejected, never sent.
    NodeSnapshot idle = snapAudio(
        "RECONCILE:SNAPSHOT:AUDIO:ID=AUDIO-01:LASTSEQ=87:SHOWMS=45200:EM=0:CLOCK=1:"
        "STATE=IDLE:ASSET=-");
    ReconcileOutcome o2 = reconcileNode(idle, e, ShowPhase::Emergency, 45200, &ep, 1001);
    CHECK(!hasAction(o2, ActionKind::ResumeOutput, nullptr));
    CHECK(hasAction(o2, ActionKind::RejectEmergencyConflict, nullptr));
    CHECK(o2.rejected >= 1 && o2.needsOperator);
    // (c) node reports emergency while the P4 phase is RUNNING: same refusal.
    ReconcileOutcome o3 = reconcileNode(s, e, ShowPhase::Running, 45200, &ep, 1002);
    CHECK(o3.emergencyConflict && o3.resumed == 0);
    CHECK(hasAction(o3, ActionKind::StopOutput, "AUDIO:NODE:STOP"));
  }

  // ---- 16. Pixel ----------------------------------------------------------
  {
    NodeSeqEpoch ep;
    ep.noteReconnect();
    auto snapPixel = [](const char *line) {
      NodeSnapshot s;
      CHECK(parseSnapshot(line, s));
      return s;
    };
    ExpectedState e;
    e.kind = NodeKind::Pixel;
    strncpy(e.nodeId, "PIXEL-01", sizeof(e.nodeId) - 1);
    // Stale pixels stopped (decorative: never aborts the show).
    NodeSnapshot stale = snapPixel(
        "RECONCILE:SNAPSHOT:PIXEL:ID=PIXEL-01:LASTSEQ=41:SHOWMS=45200:EM=0:CLOCK=1:"
        "SEGMENTS=3:BRIGHTNESS=200");
    ReconcileOutcome o = reconcileNode(stale, e, ShowPhase::Running, 45200, &ep, 1000);
    CHECK(hasAction(o, ActionKind::StopOutput, "PIXEL:BLACKOUT"));
    CHECK(o.actions[0].cls == CueClass::Decorative);
    // Idle + wanted effect resumed.
    e.wanted.pixelWanted = true;
    strncpy(e.wanted.pixelCommand, "PIXEL:NODE:PIXEL-01:SEGMENT:0:RANGE:0:10",
            sizeof(e.wanted.pixelCommand) - 1);
    NodeSnapshot idle = snapPixel(
        "RECONCILE:SNAPSHOT:PIXEL:ID=PIXEL-01:LASTSEQ=41:SHOWMS=45200:EM=0:CLOCK=1:"
        "SEGMENTS=0:BRIGHTNESS=255");
    ReconcileOutcome o2 = reconcileNode(idle, e, ShowPhase::Running, 45200, &ep, 1001);
    CHECK(hasAction(o2, ActionKind::ResumeOutput, "PIXEL:NODE:PIXEL-01:SEGMENT:0"));
    // Active + wanted kept; emergency stops it.
    ReconcileOutcome o3 = reconcileNode(stale, e, ShowPhase::Running, 45200, &ep, 1002);
    CHECK(hasAction(o3, ActionKind::Keep, nullptr));
    ReconcileOutcome o4 = reconcileNode(stale, e, ShowPhase::Emergency, 45200, &ep, 1003);
    CHECK(hasAction(o4, ActionKind::StopOutput, "PIXEL:BLACKOUT"));
    CHECK(hasReason(o4, "EMERGENCY_BLACKOUT"));
    // Expired pixel effect: no resume.
    e.wanted.untilMs = 40000;
    ReconcileOutcome o5 = reconcileNode(idle, e, ShowPhase::Running, 45200, &ep, 1004);
    CHECK(!hasAction(o5, ActionKind::ResumeOutput, nullptr));
    CHECK(hasAction(o5, ActionKind::SkipExpired, nullptr));
  }

  // ---- 17. Lamp -----------------------------------------------------------
  {
    NodeSeqEpoch ep;
    ep.noteReconnect();
    auto snapLamp = [](const char *line) {
      NodeSnapshot s;
      CHECK(parseSnapshot(line, s));
      return s;
    };
    ExpectedState e;
    e.kind = NodeKind::Lamp;
    strncpy(e.nodeId, "LAMP-01", sizeof(e.nodeId) - 1);
    e.wanted.lampWanted = true;
    strncpy(e.wanted.lampFx, "UNSTABLE_FLAME", sizeof(e.wanted.lampFx) - 1);
    strncpy(e.wanted.lampCommand, "LAMP:NODE:LAMP-01:FX:UNSTABLE_FLAME",
            sizeof(e.wanted.lampCommand) - 1);
    // Wrong FX: stopped, wanted one resumed (stop before resume).
    NodeSnapshot wrong = snapLamp(
        "RECONCILE:SNAPSHOT:LAMP:ID=LAMP-01:LASTSEQ=9:SHOWMS=1000:EM=0:CLOCK=1:"
        "FX=FLARE:ACTIVE=1");
    ReconcileOutcome o = reconcileNode(wrong, e, ShowPhase::Running, 1000, &ep, 1000);
    CHECK(hasAction(o, ActionKind::StopOutput, "LAMP:NODE:EXTINGUISH"));
    CHECK(hasAction(o, ActionKind::ResumeOutput, "LAMP:NODE:LAMP-01:FX:UNSTABLE_FLAME"));
    // Matching FX kept.
    NodeSnapshot match = snapLamp(
        "RECONCILE:SNAPSHOT:LAMP:ID=LAMP-01:LASTSEQ=9:SHOWMS=1000:EM=0:CLOCK=1:"
        "FX=UNSTABLE_FLAME:ACTIVE=1");
    ReconcileOutcome o2 = reconcileNode(match, e, ShowPhase::Running, 1000, &ep, 1001);
    CHECK(hasAction(o2, ActionKind::Keep, nullptr));
    // Idle + wanted: resumed; stopped show: never resumed.
    NodeSnapshot idle = snapLamp(
        "RECONCILE:SNAPSHOT:LAMP:ID=LAMP-01:LASTSEQ=9:SHOWMS=1000:EM=0:CLOCK=1:"
        "FX=-:ACTIVE=0");
    ReconcileOutcome o3 = reconcileNode(idle, e, ShowPhase::Running, 1000, &ep, 1002);
    CHECK(hasAction(o3, ActionKind::ResumeOutput, nullptr));
    ReconcileOutcome o4 = reconcileNode(idle, e, ShowPhase::Stopped, 1000, &ep, 1003);
    CHECK(!hasAction(o4, ActionKind::ResumeOutput, nullptr));
  }

  // ---- 18. MOSFET: safety — stop stale, never restore --------------------
  {
    NodeSeqEpoch ep;
    ep.noteReconnect();
    auto snapMos = [](const char *line) {
      NodeSnapshot s;
      CHECK(parseSnapshot(line, s));
      return s;
    };
    ExpectedState e;
    e.kind = NodeKind::Mosfet;
    strncpy(e.nodeId, "MOSFET-01", sizeof(e.nodeId) - 1);
    e.wanted.mosfetWanted = true;
    e.wanted.mosfetLevels[0] = 100;
    e.wanted.mosfetLevels[1] = 0;
    e.wanted.mosfetLevels[2] = 0;
    e.wanted.mosfetLevels[3] = 0;
    // (a) wanted channel on at the wanted level: kept.
    NodeSnapshot ok = snapMos(
        "RECONCILE:SNAPSHOT:MOSFET:ID=MOSFET-01:LASTSEQ=15:SHOWMS=1000:EM=0:CLOCK=1:"
        "O=100,0,0,0");
    ReconcileOutcome o = reconcileNode(ok, e, ShowPhase::Running, 1000, &ep, 1000);
    CHECK(hasAction(o, ActionKind::Keep, nullptr));
    CHECK(o.resumed == 0);
    // (b) stale channel on (CH2 not wanted): stopped immediately.
    NodeSnapshot stale = snapMos(
        "RECONCILE:SNAPSHOT:MOSFET:ID=MOSFET-01:LASTSEQ=15:SHOWMS=1000:EM=0:CLOCK=1:"
        "O=100,80,0,0");
    ReconcileOutcome o2 = reconcileNode(stale, e, ShowPhase::Running, 1000, &ep, 1001);
    CHECK(hasAction(o2, ActionKind::StopOutput, "MOSFET:NODE:OUT:2:OFF"));
    CHECK(!hasAction(o2, ActionKind::StopOutput, "MOSFET:NODE:OUT:1:OFF"));
    // (c) wanted channel OFF after the reboot: NEVER re-energised.
    NodeSnapshot off = snapMos(
        "RECONCILE:SNAPSHOT:MOSFET:ID=MOSFET-01:LASTSEQ=15:SHOWMS=1000:EM=0:CLOCK=1:"
        "O=0,0,0,0");
    ReconcileOutcome o3 = reconcileNode(off, e, ShowPhase::Running, 1000, &ep, 1002);
    CHECK(!hasAction(o3, ActionKind::ResumeOutput, nullptr));
    CHECK(hasAction(o3, ActionKind::RefuseSafetyRestore, nullptr));
    CHECK(hasReason(o3, "SAFETY_NEVER_AUTO_RESTORE:MOSFET_OUT_1"));
    CHECK(o3.needsOperator && o3.refused == 1);
    // (d) wrong level on a wanted channel: stopped, not adjusted.
    NodeSnapshot wrong = snapMos(
        "RECONCILE:SNAPSHOT:MOSFET:ID=MOSFET-01:LASTSEQ=15:SHOWMS=1000:EM=0:CLOCK=1:"
        "O=50,0,0,0");
    ReconcileOutcome o4 = reconcileNode(wrong, e, ShowPhase::Running, 1000, &ep, 1003);
    CHECK(hasAction(o4, ActionKind::StopOutput, "MOSFET:NODE:OUT:1:OFF"));
    CHECK(!hasAction(o4, ActionKind::ResumeOutput, nullptr));
    // (e) emergency: every ON channel stopped, none restored.
    ReconcileOutcome o5 = reconcileNode(stale, e, ShowPhase::Emergency, 1000, &ep, 1004);
    CHECK(hasAction(o5, ActionKind::StopOutput, "MOSFET:NODE:OUT:1:OFF"));
    CHECK(hasAction(o5, ActionKind::StopOutput, "MOSFET:NODE:OUT:2:OFF"));
    CHECK(o5.emergencyConflict && o5.needsOperator);
  }

  // ---- 19. Identity mismatch: stop, never resume -------------------------
  {
    NodeSeqEpoch ep;
    ep.noteReconnect();
    ExpectedState e = expAudio("AUDIO-01");
    e.wanted.audioWanted = true;
    e.wanted.audioLoop = true;
    strncpy(e.wanted.audioAsset, "bed.wav", sizeof(e.wanted.audioAsset) - 1);
    strncpy(e.wanted.audioCommand, "AUDIO:NODE:LOOP:bed.wav",
            sizeof(e.wanted.audioCommand) - 1);
    NodeSnapshot s = snapAudio(
        "RECONCILE:SNAPSHOT:AUDIO:ID=AUDIO-99:LASTSEQ=87:SHOWMS=45200:EM=0:CLOCK=1:"
        "STATE=LOOPING:ASSET=bed.wav");
    ReconcileOutcome o = reconcileNode(s, e, ShowPhase::Running, 45200, &ep, 1000);
    CHECK(o.identityMismatch && o.needsOperator);
    CHECK(hasAction(o, ActionKind::StopOutput, "AUDIO:NODE:STOP"));
    CHECK(!hasAction(o, ActionKind::ResumeOutput, nullptr));
    CHECK(hasReason(o, "IDENTITY_MISMATCH"));
  }

  // ---- 20. Unparseable snapshot: no action on garbage ---------------------
  {
    NodeSeqEpoch ep;
    ep.noteReconnect();
    ExpectedState e = expAudio("AUDIO-01");
    NodeSnapshot s;
    CHECK(!parseSnapshot("GARBAGE", s));
    ReconcileOutcome o = reconcileNode(s, e, ShowPhase::Running, 45200, &ep, 1000);
    CHECK(o.actionCount == 1 && o.actions[0].kind == ActionKind::Note);
    CHECK(o.needsOperator && o.stopped == 0 && o.resumed == 0);
    CHECK(strstr(o.summary, "unparseable") != nullptr);
  }

  // ---- 21. Audio-node pixel line inside the audio snapshot ----------------
  {
    NodeSeqEpoch ep;
    ep.noteReconnect();
    ExpectedState e = expAudio("AUDIO-01");  // no pixels wanted
    NodeSnapshot s = snapAudio(
        "RECONCILE:SNAPSHOT:AUDIO:ID=AUDIO-01:LASTSEQ=87:SHOWMS=45200:EM=0:CLOCK=1:"
        "STATE=IDLE:ASSET=-:PIXSEG=2");
    ReconcileOutcome o = reconcileNode(s, e, ShowPhase::Running, 45200, &ep, 1000);
    CHECK(hasAction(o, ActionKind::StopOutput, "AUDIO:NODE:PIXEL:BLACKOUT"));
  }

  // ---- 22. Resume with no fresh seq: deferred, never sent -----------------
  {
    NodeSeqEpoch ep;
    ep.noteReconnect();
    ExpectedState e = expAudio("AUDIO-01");
    e.wanted.audioWanted = true;
    e.wanted.audioLoop = true;
    strncpy(e.wanted.audioAsset, "bed.wav", sizeof(e.wanted.audioAsset) - 1);
    strncpy(e.wanted.audioCommand, "AUDIO:NODE:LOOP:bed.wav",
            sizeof(e.wanted.audioCommand) - 1);
    NodeSnapshot s = snapAudio(
        "RECONCILE:SNAPSHOT:AUDIO:ID=AUDIO-01:LASTSEQ=87:SHOWMS=45200:EM=0:CLOCK=1:"
        "STATE=IDLE:ASSET=-");
    ReconcileOutcome o = reconcileNode(s, e, ShowPhase::Running, 45200, &ep, 0);
    CHECK(!hasAction(o, ActionKind::ResumeOutput, nullptr));
    CHECK(hasAction(o, ActionKind::DeferToResume, nullptr));
    CHECK(hasReason(o, "NO_FRESH_SEQ"));
  }

  printf("PASS: node reconcile (%d checks): snapshot parse, session timeout, "
         "seq epoch, audio/pixel/lamp/mosfet per-phase reconcile, expired / "
         "duplicate / safety / emergency rules\n",
         checks);
  return 0;
}
