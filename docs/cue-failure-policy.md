# Cue failure policy

Status: implemented in firmware and Studio (round-2 cue-policy
workstream, branches `muse/round2-cue-policy-firmware` /
`muse/round2-cue-policy-website`). Code: firmware
`protocol/showduino_cue_policy.h` (the single source of truth),
mirrored in Studio `js/showduino-cue-policy.js`. **Not bench-tested:
no hardware was available. Every behaviour below still needs the §12
bench tests listed at the end.**

This settles the open HIGHs question "should a missing pixel receipt
abort the show like audio does?" — **no.** Pixel cues are decorative
by default: a missing pixel receipt is logged and the show continues.
Foreground audio is production-critical and aborts.

## 1. The three classes

| Class | What it covers | On failure (after retries) |
| --- | --- | --- |
| **decorative** | Pixel effects, ambience bed, `AUDIO:NODE:VOLUME`, log/test cues (`INTERNAL:*`). | Log it, **continue the show**. |
| **production-critical** | Foreground audio (`AUDIO:NODE:PLAY` / `LOOP` / `STOP`), lamp cues, pixel `BLACKOUT` / `OFF`, `AMBIENCE:STOP`. | **Controlled stop** — outputs to a safe state, operator-visible reason. |
| **safety-critical** | `ESTOP:` / `EMERGENCY:` / `MOSFET:` in any spelling; ESTOP-node pixels. | **Fail-safe immediately** — all-off / ESTOP latch as applicable. No retries at all: retrying a safety cue could re-energise an output the fail-safe just switched off. |

Unknown commands classify as **production-critical**: failing safe
(stop) rather than silently continuing is the right default for a cue
the runtime does not recognise.

### Default class by compiled command (`classifyCommand`)

| Command | Class |
| --- | --- |
| `ESTOP:*`, `EMERGENCY:*`, `MOSFET:*` | safety-critical |
| `AUDIO:NODE:PLAY` / `LOOP` / `STOP` | production-critical |
| `AUDIO:NODE:VOLUME:*` | decorative |
| `AUDIO:NODE:PIXEL:*` (audio-node pixel line) | decorative |
| `LAMP:*` | production-critical |
| `PIXEL:*` with `:BLACKOUT` / `:OFF` | production-critical |
| `PIXEL:*` (any other effect) | decorative |
| `AMBIENCE:STOP` | production-critical |
| `AMBIENCE:*` (any other) | decorative |
| `INTERNAL:*` | decorative |
| anything else | production-critical |

### Default class by authored clip type (`classifyClipType`)

| Clip type | Route | Class |
| --- | --- | --- |
| `mosfet` | any | safety-critical |
| `pixel` | `estop-node-pixels` | safety-critical |
| `pixel` | any other | decorative |
| `audio` | `p4-ambience` | decorative |
| `audio` | any other | production-critical |
| `lamp`, `lighting`, `fx` | any | production-critical |
| `test`, `log` | any | decorative |
| anything else | any | production-critical |

The runtime re-derives the class from the **command** at dispatch
time, so a hand-built timeline cannot smuggle a MOSFET cue in as
decorative. The clip-type default only guides authoring and the
`.shdo` declaration check (§5).

## 2. Retries

| Class | Max retries (after the first attempt) | Attempts total | Pacing |
| --- | --- | --- | --- |
| decorative | 2 | 3 | 500 ms |
| production-critical | 3 | 4 | 500 ms |
| safety-critical | 0 | 1 | — (fail-safe instead) |

Retry bounds are deliberately small: a retry is a second chance for a
lost packet, not a loop. Retries are deduplicated at every receiver
(§3), so a retried cue executes exactly once even if the original
acknowledgement was lost.

## 3. Retry deduplication

Every cue receiver keeps a 32-entry ring of `(sequence, FNV-1a
command fingerprint)` (`protocol/showduino_cue_dedup.h`, `CueDedup`):

- **Execute** — seq not seen before (and newer than the window).
- **Duplicate** — same seq, same command: re-send the ACK, **do not
  execute again**. This is the lost-ACK case: the sender retries, the
  receiver has already run the cue, so it just re-acknowledges.
- **Stale** — same seq with a different command, or older than the
  window: never execute; reply `...:FAILED:<seq>:STALE`.
- **Seq 0 means local/manual** — always executes, never deduped.
- Sequence wraparound uses a half-range "newer" comparison (same rule
  as `protocol/showduino_audio_execution.h`).
- **ESTOP / EMERGENCY commands are never deduplicated** — the P4
  resends them every reconciliation tick by design, and a safety
  command must never be swallowed by a dedup table.

Receivers covered:

| Receiver | Dedup point | Duplicate re-ACK |
| --- | --- | --- |
| P4 indexed timeline transfer (`ShowduinoStageEngineP4.ino`, `ShowduinoTimelineTransfer::Session`) | Same `(session, index)` frame | Re-sends the indexed ACK without re-staging the cue. |
| Director retry path (`ShowduinoDirector8048S050.ino`, `sendIndexedTimelineFrame`) | Retries the **identical** frame (same session + index), up to 3 attempts, 1 s ACK wait. Verified, no code change needed. | P4 session dedup covers it (above). |
| C3 Pixel Node | Show-origin theatrical cues with seq, after the ownership gate. | `PIXEL:ACCEPTED:<seq>` |
| Audio Node playback | Show-origin theatrical cues with seq, after the accept gate. | `AUDIO:ACCEPTED:<seq>` |
| Audio-node pixel line | Show-origin theatrical cues with seq. | `PIXEL:ACCEPTED:<seq>` |
| ESTOP pixel line | Theatrical cues with seq (after the emergency-active rejection). | `PIXEL:ACCEPTED:<seq>` |
| MOSFET node | `OUT_OFF` / `ON` / `LEVEL` / `PULSE` / `FADE` with seq. `ID` / `NAME` / `OUT_NAME` are not deduped. | `replyStatus(sequence)` |
| C3 / S3 Lamp nodes | Show-origin `IGNITE` / `FX` / `SOLID` / `OFF` / `STOP` / `EXTINGUISH` with seq. | `LAMP:ACCEPTED:<seq>` (or `LAMP:IDLE:<seq>` for off/extinguish duplicates on the S3 node) |

**Known limitation:** the Director's link-layer `sendCommand`
(non-indexed live commands) does **not** retry after an `ESP_OK`
callback failure, because a duplicate live cue has no dedup on the P4
(it discards desk-packet sequence). That is the pre-existing AUD-C01(a)
design, not changed here: the retry + dedup guarantee covers the
indexed timeline transfer and P4→node cue dispatch. Studio's
`SHOW:TL:*` envelope upload is likewise not retried — that legacy path
has no receiver-side dedup, so retrying a POST could stage a cue
twice. See `js/studio-deploy.js` (`retryPolicyForCommand`).

## 4. Node-loss ESTOP reconciliation (AUD-C01, 3-abort rule)

The existing "3 consecutive node-loss aborts → ESTOP" behaviour is
reconciled with the classes in `ShowRuntimeOwner::failActiveShowForCue`:

| Failed cue class | Node-loss behaviour |
| --- | --- |
| safety-critical | **Fail-safe immediately** — abort, then the ESTOP hook fires at once (no 3-count). |
| production-critical | Controlled stop; **counts toward** the existing 3-consecutive-abort ESTOP streak. |
| decorative | Log (`SHOW:CUE:FAILED:DECORATIVE:<reason>`) and **continue**; never counts toward the streak, never aborts. |

The same rule applies at `SHOW:START` preflight: a decorative cue
whose node is not ready is logged and the show still starts; a
production or safety cue that is not ready refuses the start.
Mid-show, a decorative failure is reported once per cue (a per-show
mask of the first 64 cue indices); the show keeps running.

## 5. Authoring: `.shdo` `cueClass` and the Studio field

An author may declare `cueClass` on a clip (`clip.cueClass` or
`action.cueClass` in the `.shdo` document, `cueClass` on a Studio
clip). Studio exports it on both the clip and its action, and the
firmware compiler (`protocol/showduino_shdo.h`, cue-class declaration
only) validates it:

- **Unknown name → refused** (`SHDO_UNSUPPORTED_ACTION` in firmware;
  "unknown cueClass" in Studio validation). Aliases accepted:
  `deco`, `production`, `critical`, `safety`.
- **Upgrades allowed** — decorative → production-critical, or
  anything → safety-critical.
- **A safety default may never be downgraded** → refused
  (`SHDO_SAFETY_WEAKENED` in firmware; "cueClass … downgrades a
  safety-critical cue" in Studio validation). An author must not be
  able to relabel a MOSFET or ESTOP-pixel cue as decorative and
  thereby dodge the fail-safe.
- **No declaration → the default applies.** Compiled cues carry no
  class field — the P4 re-derives the class from the command at
  dispatch (§1), so the declaration is an authoring aid and a
  compile-time check, not runtime trust.

Studio detail: `createClip` stamps the type default before any route
is known, so that stamp is **not** treated as an authored declaration
on export — `toShdo` keeps a declared class only when it differs from
the route-blind type default, and otherwise emits the route-aware
default. Without this, an ESTOP-node pixel clip would export
`decorative` (its creation-time default) and the firmware compiler
would refuse the whole production as `SAFETY_WEAKENED`.

## 6. Where the policy is applied

Every point a cue can fail now classifies the cue and acts per class:

- **P4 cue execution** (`timelineDispatchCommand`, `failActiveShowForCue`):
  node-not-ready and `AUDIO_CUE_REJECTED` failures go through the
  class decision; audio receipt watcher `AUDIO_EXECUTION_UNVERIFIED`
  does the same.
- **Pixel receipts** (`PIXEL:EXEC:UNVERIFIED`): pixel cues are
  decorative by default, so a missing receipt is logged and the show
  continues — this is the settled HIGHs open question.
- **Audio execution**: foreground audio failures are
  production-critical (controlled stop); volume is decorative.
- **Node-loss aborts**: §4.
- **Staged-cue dedup**: `TimelineEngine::AddMemoryCue` drops an
  identical `(timeMs, command)` staged cue instead of appending it
  twice (B-CUE-4).

## 7. Bench tests still required (§12)

- **B-CUE-1** — decorative cue fails after retries: show continues,
  failure logged, operator sees the reason.
- **B-CUE-2** — production cue fails after retries: controlled stop,
  outputs to a safe state, reason visible; node-loss counts toward
  the 3-abort ESTOP streak.
- **B-CUE-4** — identical staged cue is not appended twice; retried
  cue executes exactly once on every node (duplicate delivery,
  ACK-loss, and retry-after-timeout scenarios, per receiver in §3).
- **B-CUE-6 / B-CUE-7** — pause/resume protocol; see
  `docs/pause-resume-protocol.md`.
- **B-EMG-1 / B-EMG-2 / B-EMG-6** — safety cue failure invokes the
  fail-safe immediately with no retry; safety node loss escalates to
  ESTOP at once; ESTOP-pixel line never pauses.
- **B-LGT-1** — lamp freeze/resume and the flame phase-jump
  limitation; see `docs/pause-resume-protocol.md` §6.
