# Node reconciliation protocol (M08)

Status: implemented in firmware (Round 3 workstream WS3, branch
`muse/round3-m08-firmware`). Code: `protocol/showduino_node_reconcile.h`
(the shared, host-tested reconciler — the single source of truth),
P4 links `firmware/stage-engine-p4/ShowduinoStageEngineP4/src/nodes/`
(`AudioNodeLink`, `PixelNodeLink`, `LampNodeLink`, `MosfetNodeLink`),
node replies in the audio, C3 pixel, C3 lamp, S3 lamp and MOSFET node
protocol files. Host tests:
`tools/production-tests/test_node_reconcile.cpp` (167 checks).
**Not bench-tested: no hardware was available. Every behaviour below
still needs the §12 bench tests listed at the end, and the node-side
replies have not been compiled on Arduino yet — they need the CI
Arduino build.**

This completes audit finding M08: before this change, a node that
reconnected after a reboot, a comms interruption or a power cut got
only a Round-2 warning in the Director log. Nothing checked what the
node was actually doing, so a pixel effect or a lamp flame could keep
running from the old show, a MOSFET channel could stay energised, or a
node could sit silent while the P4 assumed its cues had landed. The
handshake below makes reconnection a real reconciliation: the node
reports its state, the P4 compares it with what the show wants, and
stale outputs are stopped, wanted continuing outputs are resumed, and
anything unsafe is left off with the operator told why.

The P4 Show Engine remains the authoritative show engine throughout.
The node never decides what the show should be doing; it only reports
what it is doing. The emergency node is deliberately **not**
reconciled: it has no show outputs to reconcile, and its outputs are
the emergency line itself — reconciliation for it is the P4 re-grant
plus a status read, never a restore.

## 1. Handshake sequence

A node (re)connects by announcing itself. ANNOUNCE is periodic on
every node, so the handshake runs only on the offline → online
transition (`!wasOnline` in the P4 link); a node that keeps announcing
while already online does not re-trigger it.

1. **Announce.** The node sends `ANNOUNCE:<mac>:<fw>:<state>`. The
   P4 marks the slot online, re-grants ownership (`OWN:GRANT`, or
   `EMERGENCY:STOP` while latched), turns a fresh per-node epoch (see
   §6), allocates a per-epoch resume-seq block, and sends the
   reconcile query:
   - Audio: `AUDIO:NODE:RECONCILE`
   - Pixel: `PIXEL:RECONCILE`
   - Lamp: `LAMP:RECONCILE`
   - MOSFET: `MOSFET:RECONCILE`
2. **Snapshot.** The node replies with one snapshot line (see §2).
   The query is read-only and is answered even while the emergency is
   latched — the P4 needs the snapshot most then — and before the
   ownership gate, so a node that just rebooted and has not seen a
   fresh grant yet still answers.
3. **Reconcile.** The P4 runs `reconcileNode()` against the expected
   state it built from the last cue it dispatched for that node, plus
   the current show phase (§3). Corrective commands go out as
   ordinary sequenced cues through the link's normal route path, so
   they get receipts and the existing dedup (§5).
4. **Report.** The outcome is published to the Director as
   `NODE:RECONCILE:<FAMILY>:<id>:<summary>` and to Studio as a
   `reconcile` object in the link's JSON (`summary`,
   `needsOperator`). See §8.

If the node never answers, the session times out after **2 s**
(`ReconcileSession::kTimeoutMs = 2000`). The P4 falls back to the
Round-2 behaviour — a STATUS poll, a loud warning, and an operator
flag — and the node is explicitly marked *not reconciled*. Old
firmware that does not know the query at all therefore degrades to
exactly what Round 2 did; it is never silently assumed reconciled.

A snapshot that cannot be parsed is refused whole, never half-parsed:
the P4 logs `SNAPSHOT_UNPARSEABLE`, resets the session and flags the
operator. A re-delivered identical snapshot within 5 s is skipped
(logged) — a node that repeats its snapshot does not re-run the
reconciliation.

## 2. Snapshot wire format

One line, colon-separated `KEY=VALUE` fields after the kind:

```
RECONCILE:SNAPSHOT:<KIND>:ID=<id>:LASTSEQ=<n>:SHOWMS=<n>:EM=<0|1>:CLOCK=<0|1>:<kind fields>
```

| Field | Meaning |
| --- | --- |
| `KIND` | `AUDIO`, `PIXEL`, `LAMP` or `MOSFET`. |
| `ID` | Node identity. Audio: its MAC (the audio node has no logical id). Pixel: logical id. Lamp: logical id when known (S3 lamp), else MAC (C3 lamp). MOSFET: logical id. |
| `LASTSEQ` | Last routed seq the node processed from the P4 (any show command, not just playback). `0` means unknown, not a real seq. |
| `SHOWMS` | The node's view of show time, in ms, from its show clock. |
| `EM` | `1` if the node itself is in emergency, else `0`. |
| `CLOCK` | `1` if the node has a show clock, `0` for old firmware. |

Kind fields:

| Kind | Fields |
| --- | --- |
| AUDIO | `STATE=<IDLE\|PLAYING\|LOOPING\|PAUSED\|FAULT\|EMERGENCY>`, `ASSET=<file\|->`, `PIXSEG=<n>` (active segments on the audio node's GPIO22 pixel line). |
| PIXEL | `SEGMENTS=<n>`, `BRIGHTNESS=<n>`. |
| LAMP | `FX=<name\|->`, `ACTIVE=<0\|1>`. |
| MOSFET | `O=<a>,<b>,<c>,<d>` — each channel 0..100. The whole field is refused if any value is above 100. |

Unknown `KEY=VALUE` keys are ignored, so a newer node can add fields
without breaking an older P4. A snapshot with a missing required field,
a bad value, or an unknown kind is refused (see §1).

Node-side replies (all Arduino, uncompiled on host — see the status
note at the top):

| Node | File | Notes |
| --- | --- | --- |
| Audio | `firmware/audio-node-esp32-a1s/ShowduinoAudioNode/src/AudioCommand.cpp` | `sLastRoutedSeq` set on every show-origin command in `audioCommandApply`; snapshot uses `audioNodeStateName()`, `sActiveRel`, `audioPixelEngineActiveSegments()`. |
| C3 Pixel | `firmware/c3-pixel-node/ShowduinoC3PixelNode/src/PixelProtocol.cpp` | `sLastRoutedSeq` set in `pixelProtocolApply`; snapshot uses `pixelEngineActiveSegments()`, `pixelEngineGlobalBrightness()`. |
| C3 Lamp | `firmware/c3-lamp-node/ShowduinoC3LampNode/src/LampProtocol.cpp` | ID is the MAC (no logical id); snapshot uses `lampEngineFxToken()`, `lampEngineActive()`. |
| S3 Lamp | `firmware/s3-lamp-node/ShowduinoS3LampNode/src/LampProtocol.cpp` | ID is `lampConfigId()` — the same id it announces as `LAMP:ID:`. |
| MOSFET | `firmware/mosfet-node-esp32/ShowduinoMosfetNode/src/MosfetProtocol.cpp` | `sLastRoutedSeq` set in `mosfetProtocolApply`; levels from `mosfetOutputEngineLevels()`. |

## 3. Per-phase behaviour

The P4 link tracks the show phase from the show-clock broadcasts
routed through it (`CLOCK`/`RESUME` → Running, `PAUSE` → Paused),
recorded even when the node is offline — the phase is the show's
phase, and a node that reconnects later is reconciled against it.
`showResetOutputs()` in the `.ino` (SHOW:STOP, finish, controlled
stop, load/unload) calls the four `...OnShowStopped()` hooks, which
set the phase to Stopped, zero the show clock and clear the wanted
tracking. An emergency latch overrides the phase to Emergency at
reconcile time, whether the P4 or the node reports it. After
`EMERGENCY:CLEAR` the links track Paused — conservative: the show is
paused or idle, a Paused reconcile never resumes anything, and the
next START/RESUME broadcast moves the phase on. A stale-clock
backstop treats Running with no clock broadcast for over 10 s as
Stopped.

| Phase | What happens |
| --- | --- |
| **RUNNING** | Full reconcile: stale outputs stopped, wanted continuing outputs resumed, clock resynced if it drifted (§7). |
| **PAUSED** | Stale outputs stopped; clock resynced to the *frozen* show time (a `PAUSE` line, not a `CLOCK` line). Any resume is **deferred** until the operator resumes the show — the reconciler never resumes during a pause. |
| **STOPPED** | Everything still running is stopped. No clock resync (the next START sends `CLOCK:0`). Nothing is resumed. |
| **EMERGENCY** (P4 latched **or** node reports `EM=1`) | Everything is stopped, every restore is refused, no clock resync, `needsOperator=true`. A fresh START is required — the Round-2 latch rule. A missing output does **not** latch ESTOP (the outputs are already safe/off). |

## 4. Stale-output rules

"Stale" means the node is doing something the show no longer wants,
or doing the right thing wrongly. Each family:

- **Audio** — PLAYING/LOOPING the wrong asset, or any asset when
  nothing is wanted → `AUDIO:NODE:STOP`. Wrong asset: stop first,
  then resume the wanted output (action order is preserved).
- **Pixel** — segments active when none are wanted →
  `PIXEL:BLACKOUT`.
- **Lamp** — an FX active that is not wanted, or the wrong FX →
  `LAMP:NODE:EXTINGUISH`, then resume the wanted FX if any.
- **MOSFET** — a channel ON that is not wanted, past its pulse
  deadline, or at the wrong level → `MOSFET:NODE:OUT:<ch>:OFF`
  (translated to the local `MOSFET:OUT:<ch>:OFF` form on the route
  path). A wrong level is stopped, never adjusted to the wanted
  level.

Only continuing outputs still wanted at the current show time are
re-issued, and only when the snapshot proves the node is *not*
already doing them. A wanted output is expired when
`untilMs != 0 && showMsNow >= untilMs` — it is skipped, and a node
still doing it past expiry is stopped.

### The one-shot rule

A one-shot `PLAY` is **never** re-issued. The P4 cannot prove the
node did not already play it before the outage, and replaying it
risks a double-fire (a sound effect twice, a scare twice). A lost
one-shot is recorded as a `ONE_SHOT_GONE:<asset>` note and the show
continues. This is a deliberate trade-off — see the open decision in
§10.

The same-asset LOOP-versus-once case: if the node is playing the
wanted asset once but the show wants it looping, the loop **is**
re-issued (a restart glitch on the bed is judged worse than the bed
ending early). A node that is PAUSED while the show is RUNNING gets
an explicit `AUDIO:NODE:SHOW:RESUME:<showMs>` clock action.

### Audio deferred resume

A foreground LOOP/PLAY resume needs the P4 audio execution session
(`ShowduinoAudioExecution::wrap`). If the session is not ready, or
the wrap/track-receipt step fails, the resume is deferred
(`sResumeDeferred`) and re-run from the link's `loop()` once the
session is ready — only while the snapshot is fresh (< 10 s) and the
node still reports the same state and asset as the snapshot.

## 5. Duplicate prevention

No second dedup scheme was invented. Reconciliation reuses the
existing `protocol/showduino_cue_dedup.h` primitives
(`CueDedup`, a 32-entry ring of `(seq, FNV-1a fingerprint)`; seq 0 is
unsequenced and always executes; half-range wraparound):

- Resumes use **fresh seqs, never pre-outage seqs**. A per-epoch
  resume-seq block of 8 seqs is allocated once per epoch at ANNOUNCE
  (`sResumeSeqBase = sSeq; sSeq += 8`); the reconciler's j-th
  ResumeOutput action (in action order) is stamped `base + j`.
- `NodeSeqEpoch::noteReconnect()` bumps the epoch, clears the issued
  table and the recorded node last-seq. `nodeSaw(seq)` compares
  against the snapshot's LASTSEQ with the half-range rule, so a seq
  reset on the node (reboot → seqs restart from 1) is handled: the
  epoch bump is what distinguishes "same seq, new life" from "same
  seq, duplicate".
- The reconciler's dedup guard is **peek-only**
  (`CueDedup::peek`, added for this workstream): the reconciler
  peeks, the link records with `noteResumeSent(seq, cmd)` only once
  the resume is actually on the wire. A deferred resume therefore
  stays re-issuable, while an already-sent resume peeks as Duplicate
  on a second snapshot in the same epoch.

## 6. Safety rule

A safety-critical output is **never automatically restored**.
A MOSFET channel that is wanted but OFF is recorded as
`RefuseSafetyRestore` (`SAFETY_NEVER_AUTO_RESTORE:MOSFET_OUT_<n>`)
with `needsOperator=true`, and stays off until a fresh cue or a
fresh show authorises it. This is the cue-failure-policy rule applied
to reconciliation: MOSFET is safety-critical, retry bound 0, and a
reconnect is not fresh authorisation.

Corrective stop commands are the exception that proves the rule:
stopping an output is always safe, so stops are sent even during an
emergency. Restores and resumes are the things that are refused.

## 7. Clock resync

The node's show clock is resynced only when all of these hold:

- the node reports `CLOCK=1` (a `CLOCK=0` node gets a
  `NO_CLOCK_CAP_OLD_FIRMWARE` note and `needsOperator=true`);
- the phase is not STOPPED or EMERGENCY;
- the node's view differs from the P4's by more than **1000 ms**, or
  it has never synced.

The reconciler emits audio-spelled clock lines; each link translates
them for its family via the shared `translateClockLine()` in the
reconcile header (PIXEL: `PIXEL:SHOW:...`; LAMP:
`LAMP:NODE:<id>:SHOW:...` or bare `LAMP:SHOW:...`; MOSFET:
`MOSFET:SHOW:...`). During PAUSED the resync is a `PAUSE` line at the
frozen show time, not a `CLOCK` line, so the node stays frozen.

## 8. Identity mismatch

If the snapshot's id is present but different from the id the P4
expects for that slot — or the kind does not match — all wanted
flags are forced off, active outputs are stopped (the safe
direction), nothing is resumed, no clock resync is sent,
`identityMismatch=true` and `needsOperator=true`. A missing id on
either side is **not** a mismatch: a node that has never been
commissioned with an id cannot be accused of being the wrong node.

## 9. Diagnostics

- **Director** (one line per reconcile, per node):
  `NODE:RECONCILE:<FAMILY>:<id>:<summary>` — e.g.
  `NODE:RECONCILE:AUDIO:AA:BB:CC:DD:EE:FF:stopped=1 resumed=1`.
  Timeout: `NODE:RECONCILE:<FAMILY>:<id>:TIMEOUT:STATUS_ONLY`.
  Unparseable snapshot:
  `NODE:RECONCILE:<FAMILY>:SNAPSHOT_UNPARSEABLE`.
  The summary is the reconciler's `ReconcileOutcome.summary`
  (counts of stopped / kept / resumed / skipped / refused /
  rejected / deferred, plus the notable notes).
- **Studio** — each link's JSON gains a `reconcile` object:
  `{"summary": "<last outcome>", "needsOperator": true|false}`.
  It holds the *last* reconcile outcome for that node; a node that
  has never reconciled reports an empty summary.
- **P4 log** — `Reconnect reconciled <id>: <summary>` at INFO, and
  the timeout / unparseable warnings at WARN.

## 10. Known limitations and open decisions

Limitations (documented, not hidden):

- **Pixel effect identity is by segment count, not effect name.**
  The snapshot carries a count, not effect names, so a wrong effect
  with the same segment count is indistinguishable from the right
  one. Fixing it needs the effect name in the snapshot.
- **Pixel resume replays only the most recent theatrical command
  per node.** A multi-segment line resumes its last segment only.
- **MOSFET FADE commands are not tracked for wanted levels.** A
  reconnect mid-fade stops the channel (the safe direction) and
  flags the operator.
- **One-shot PLAY cues lost in an outage are gone by design**
  (§4). The P4 cannot prove they did not play.
- **Loop-restart glitch:** re-issuing a LOOP when the node plays the
  same asset once restarts the bed from the top.
- **Audio-node pixel freeze is H24's, not M08's.** The audio
  snapshot carries the pixel segment count (`PIXSEG`), but freezing
  and resuming the pixel line itself belongs to the pause/resume
  workstream.

Open decisions for Toby:

1. A lost production-critical one-shot PLAY is gone by design.
   Acceptable, or should it trigger a controlled stop on reconnect
   instead?
2. Re-issuing a LOOP over a same-asset once-play (restart glitch)
   vs leaving the once-play to end early — current choice is
   re-issue. Confirm.
3. A MOSFET channel wanted but OFF stays off until fresh
   authorisation. Confirm no auto-restore is wanted.
4. Pixel resume is last-command-only for multi-segment lines.
   Confirm acceptable, or defer multi-segment resume.
5. After `EMERGENCY:CLEAR` the links track Paused (conservative —
   a Paused reconcile never resumes). Confirm.

## 11. Bench tests needed

No hardware was available, so none of these has passed. They belong
on the §12 bench checklist:

1. Audio node reboot mid-LOOP bed (RUNNING): P4 re-grants, queries,
   node answers, bed resumes with a fresh seq, no duplicate playback.
2. Audio node reboot mid one-shot PLAY: one-shot is **not**
   replayed; `ONE_SHOT_GONE` appears in the Director log.
3. Pixel node reboot with a stale effect running (RUNNING):
   `PIXEL:BLACKOUT` is sent and the wanted effect resumes.
4. Lamp node reboot with the wrong FX burning (RUNNING):
   extinguish, then the wanted FX re-ignites.
5. MOSFET node reboot with a channel ON that is no longer wanted:
   channel goes OFF; a wanted-but-OFF channel stays OFF with an
   operator flag.
6. Reconnect during PAUSED: stale outputs stop, clock resyncs to the
   frozen time, nothing resumes until the operator resumes.
7. Reconnect during STOPPED: everything still running stops, no
   clock resync.
8. Reconnect during EMERGENCY (latched, and node-reported):
   everything stops, nothing restores, fresh START required.
9. Node with old firmware (no snapshot answer): 2 s timeout,
   STATUS-poll fallback, `TIMEOUT:STATUS_ONLY` in the Director log,
   operator flag set.
10. Seq reset: node reboots and its seqs restart from 1 — no
    corrective cue is wrongly rejected as a duplicate, and no cue
    executes twice.
11. Comms interruption (node drops out mid-show, no reboot):
    ANNOUNCE-driven handshake on return, identical-snapshot
    re-delivery skipped.
12. Identity mismatch: swap in a different node id on a slot —
    outputs stop, nothing resumes, operator flag set.
13. Clock drift: node clock > 1 s out — resync sent; in-sync node —
    no resync. `CLOCK=0` node flagged.
14. Director/Studio: `NODE:RECONCILE:*` lines appear for each
    reconnect, and the Studio `reconcile` object shows the last
    outcome with `needsOperator`.
15. Arduino CI build: all five node protocol files compile
    (audio, C3 pixel, C3 lamp, S3 lamp, MOSFET).
