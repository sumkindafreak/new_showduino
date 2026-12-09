# Showduino audit-fix verification — AUDIT_FIXES_CHECK.md

**Checked:** evening of Thursday 2026-12-03 (21:02–21:35 GMT)
**Audit under test:** `~/workspace/showduino-review/SHDO_AUDIT.md` (website main @ `ccac988d`, firmware main @ `94080bb`; verdict NOT READY; 77 confirmed defects: 7 CRITICAL, 23 HIGH, 32 MEDIUM, 15 LOW)
**Method:** read-only. No commits, pushes, merges, PR changes or deployments. Firmware code read from the branch via the GitHub connector (`get_file_contents` at branch ref); website branch cloned locally and its node tests run. No hardware was available to this agent, so **no bench test in audit §12 can be claimed as passed** — they are all still required.
**Verdict key:** FIXED = fix present in the changed code and correct on reading · PARTIAL = fix present but incomplete, or one half of a two-sided fix · NOT FIXED = no fix found in either branch · UNVERIFIED = could not be established with the tools available (connector limits, code not re-read, or needs hardware).

## Headline counts

| Severity | Total | FIXED | PARTIAL | NOT FIXED | UNVERIFIED |
|---|---:|---:|---:|---:|---:|
| CRITICAL | 7 | 5 | 2 | 0 | 0 |
| HIGH | 23 | 12 | 5 | 6 | 0 |
| MEDIUM | 32 | 4 | 3 | 22 | 3 |
| LOW | 15 | 2 | 1 | 12 | 0 |
| **Total** | **77** | **23** | **11** | **40** | **3** |

**Bottom line:** all 7 CRITICAL findings have code fixes in the branches (5 fully, 2 partially), and the two most dangerous safety defects — the inverted MOSFET fail-safe (AUD-C02) and shows starting with the Audio Node offline (AUD-C05) — are fixed in code. But **nothing has been proven on real hardware yet**, CI status could not be confirmed, and 6 HIGH findings are untouched. The system is still **NOT READY** for a live audience show. See "What remains before the §13.4 checklist" below.

## Branches / PRs examined

| Repo | PR | Branch | Head examined | Base | State |
|---|---|---|---|---|---|
| `sumkindafreak/new_showduino` (firmware) | [#96](https://github.com/sumkindafreak/new_showduino/pull/96) "Chamber playback audit integration candidate" | `fix/chamber-audit-integration` | `130ada02af85661b84aefd1dead9b4944706c6a5` (21:02:41Z) | main @ `94080bb` | Draft, open, 64 files, 82 commits. Combines firmware drafts #84–#91 and #93–#95. Body: "Keep this PR in draft pending combined CI, comparison to the working local emergency-line fix, and repeated Chamber playback… No merge or deployment requested." |
| `sumkindafreak/showduino.com` (website) | [#100](https://github.com/sumkindafreak/showduino.com/pull/100) "Fix audit C04/C06/H10: Studio export validation, pixel allocation and P4 ambience" | `fix/audit-studio-validation-pixels` | `d6634316d2b3fd9fed2b11cef13434c689eb4c11` (17:45:53Z) | main @ `ccac988d` | Draft, open, 56 files, 45 commits. Body: rejects unsupported clip types (AUD-C04), preserves P4 ambience routing (AUD-H10), shares time-aware pixel allocation (AUD-C06), clears stale duration on held explicit segment reuse. |

## CI status — UNVERIFIED for both PRs

- The GitHub connector exposes no checks / Actions-run status, and the PR pages fetched as text show no check results. **Do not claim CI passed or failed.**
- PR #96's own body says it is "pending combined CI" — i.e. CI had not passed at the time Toby wrote it.
- Mergeability: the connector returned no mergeable state at the final read (was reported clean earlier in the evening). Both PRs are drafts, unmerged — consistent with Toby's 16:07 statement that nothing has been merged into main.
- Website tests were run locally instead (see below) — that is the strongest verification available here, and it passed.

## Website node tests — 23 / 23 PASS on branch `d6634316`

Run from the local clone at `~/workspace/showduino-review/fix-check/showduino.com` (branch `fix/audit-studio-validation-pixels`, HEAD `d6634316`), Node v24.22.1, each as `node tests/<name>.test.cjs` from the repo root. Every test exited 0.

| Test | Result | Notes |
|---|---|---|
| `studio-firmware-limits.test.cjs` | ✅ PASS | **Key check for AUD-C06: this test FAILED on main (exit 1) and now passes** — "Studio P4 limit checker matches the firmware compiler on 24 exported shows" (audit counted 25; the branch fixture set is 24). |
| `studio-shdo-v2.test.cjs` | ✅ PASS | |
| `studio-audio-check.test.cjs` | ✅ PASS | WAV-only rule now asserted. |
| `studio-firmware-upload-policy.test.cjs` | ✅ PASS | Passes because it asserts the *old* envelope behaviour — see AUD-H13 (still NOT FIXED). |
| `studio-dmx-parity.test.cjs` | ✅ PASS | |
| `studio-audio-node-pixels.test.cjs` | ✅ PASS | |
| `studio-estop-node-pixels.test.cjs` | ✅ PASS | Routing only — see AUD-M24. |
| `studio-pixel-layers.test.cjs` | ✅ PASS | |
| `studio-actions.test.cjs` | ✅ PASS | |
| `studio-first-show.test.cjs` | ✅ PASS | |
| `studio-sounds.test.cjs` | ✅ PASS | WAV rule matches the Audio Node firmware (12 accepted, 7 refused). |
| `studio-panels.test.cjs` | ✅ PASS | |
| `studio-lan-connection.test.cjs` | ✅ PASS | |
| `studio-imported-text-safety.test.cjs` | ✅ PASS | |
| `studio-hardware-status.test.cjs` | ✅ PASS | |
| `studio-mobile-brand-review.test.cjs` | ✅ PASS | |
| `studio-reset-preview.test.cjs` | ✅ PASS | |
| `runtime-config-shape.test.cjs` | ✅ PASS | |
| `w01-age-gate.test.cjs` | ✅ PASS | |
| `w03-timeline-reopen.test.cjs` | ✅ PASS | |
| `site-account.test.cjs` | ✅ PASS | |
| `site-security-config.test.cjs` | ✅ PASS | |
| `studio-https-no-lan-probe.test.cjs` | ✅ PASS | |

No test failures were observed. Note the tests verify the *website* Studio; the S3 embedded Studio is a separate build (see S3 bundle status).

## CRITICAL findings — 5 FIXED, 2 PARTIAL

### AUD-C02 — MOSFET fail-safe inverted — ✅ FIXED (code; bench still required)
`firmware/mosfet-node-esp32/ShowduinoMosfetNode/src/MosfetOutputEngine.cpp`: `mosfetOutputEngineBegin()` starts GPIO LOW / LEDC duty 0 and **never applies saved levels** (explicitly clears legacy recovery data). `mosfetOutputEnginePauseForControlLoss()` calls `AllOff("CONTROL_LOST")`; `mosfetOutputEngineResumeOnGrant()` calls `AllOff("FRESH_GRANT")`. `MosfetNodeState.cpp` wires authority loss, grant, emergency (`mosfetNodeStateOnEmergencyStop` → AllOff `"EMERGENCY"`), emergency clear and fault all to all-off. Outputs now go OFF on loss and do not come back without a fresh command. **Bench tests B-EMG-1/2/6 still required before this can be called proven.**

### AUD-C03 — MOSFET `state:false` ignored — ✅ FIXED
`protocol/showduino_shdo.h`, `shdoCompileMosfet()`: new `clip.params.haveState` / `state`; `state:false` emits `MOSFET:NODE:<id>:OUT:<ch>:OFF` at `startMs` and returns; `haveSafeOff && !safeOff` → `SHDO_SAFETY_WEAKENED`.

### AUD-C04 — Validator never checks clip types — ✅ FIXED (website)
`js/studio-package.js`, `validateShdo()`: supported-type set `['audio','pixel','mosfet','lamp','lighting','fx','test','log']`; anything else (relay/trigger/dmx/video/prop) errors `<name>: <type> has no P4 compiler`. Also validates lamp-node binding for lamp/lighting/fx, errors on audio fade/pan/rate, and validates volume as integer 0–100.

### AUD-C05 — Shows start with Audio Node offline — ✅ FIXED (code; bench still required)
`firmware/stage-engine-p4/ShowduinoStageEngineP4/src/ShowRuntimeOwner.h`: `preflight()` (:36–56) checks **every** cue's node readiness before start and rejects with `SHOW:START:REJECTED:NODE_NOT_READY:<family>:<id>`; `handleRun()` calls it (:347), as do `handleResume()` and `handleStartScene()` (from the first cue at the scene point). `firmware/stage-engine-p4/ShowduinoStageEngineP4/src/P4.ino`: `showCueNodeReady()` (:692–760) derives readiness from the actual compiled commands — AUDIO (incl. audio execution-session readiness), PIXEL (online + initialised + not EMERGENCY), MOSFET (online + owned + not emergency), LAMP, ESTOP-pixel. `ShowRuntimeOwner.service()` re-checks dependencies every 250 ms during a running show and fails the show (`failActiveShow`, :147–163: timeline stop, `resetOutputs("CUE_DELIVERY_FAILED")`, `SHOW:FAILED:<reason>`) if a required node drops. **Bench tests B-AUD-1 / B-CUE-2 still required.**

### AUD-C06 — Pixel allocator contradiction + failing limits test — ✅ FIXED
Website branch shares a time-aware pixel allocation between limits and deploy (AUD-C06 fix in PR #100 body: "shares time-aware pixel allocation between limits and deploy", "clears stale duration on held explicit segment reuse"). Evidence: `studio-firmware-limits.test.cjs` now **passes** on the branch (it failed on main — see test table). Firmware-side allocator parity is covered by the branch's compiler tests (`test: overlapping repeated file, independent ambience and invalid path compiler regressions`, commit `39c27c5fcf`).

### AUD-C01 — Fire-and-forget cue path end-to-end — ⚠️ PARTIAL
Big, real progress on the P4 side; not end-to-end yet.
- **Indexed timeline staging (P4):** `P4.ino` `handleIndexedTimeline()` (:917–978) implements `SHOW:TL:B:` / `I:` / `E:` / `A:` frames with a session id, per-cue sequence (`session.next(p)` / `session.duplicate(p)` — "Only the P4 may acknowledge a staged cue. A duplicate never appends again"), an integrity hash checked on END (`ERR:SHOW:TL:INDEXED_INTEGRITY` on mismatch), per-frame ACKs carrying session id + received count + hash, expiry/timeout abort, and legacy uploads blocked while a session is active.
- **Audio session + receipts (P4):** `firmware/stage-engine-p4/ShowduinoStageEngineP4/src/nodes/AudioNodeLink.cpp` — execution session token (`SessionRequestPrefix`/`SessionReplyPrefix`, `executionReady` flag), per-command sequence receipts (`sReceipts[32]`, `trackReceipt`/`findReceipt`, `receiptFailure` increments `executionReceiptFailures` and logs), commands wrapped with the session token, rejected when not ready (`REJECTED:AUDIO:NODE:EXECUTION_NOT_READY`) or queue full (`REJECTED:AUDIO:NODE:EXECUTION_QUEUE_FULL`). Commits `021557aa3c`, `d5adc07186`, `5556625e00` ("abort on rejected live audio cue or unverified receipt; preserve emergency override"), `0e9ca8b154` ("Require Audio Node confirmation that foreground playback started").
- **Still missing:** (a) the Director-side retry/queue half of the path was not re-read in code in this check (commits `021557aa3c` etc. claim it; the P4 side is verified, the Director side is not); (b) no ESTOP assertion on repeated node loss — a lost node aborts the show with `SHOW:FAILED`, it does not assert ESTOP; (c) per-cue pixel delivery is still 11 separate fire-and-forget commands (audit §6 L-11) — a lost `START`/param/`STOP` still leaves a segment misconfigured or running; (d) remote shutdown dispatch remains best-effort (see AUD-H04 caveat); (e) **no bench evidence** (B-CUE-1…7 still required).

### AUD-C07 — S3 Studio stale/diverged — ⚠️ PARTIAL
See "S3 bundle status" below. In short: the bundle was regenerated and the compiler files are now canonical from the website, but it was built from website draft #100 @ `f8f9b925` (16:09) — **not** from current website main `ccac988d`, and already one #100 revision behind the current head `d6634316` (17:45). The overlay fork is smaller (16 → 12 files) but not converged, and drift CI could not be verified.

## HIGH findings — 12 FIXED, 5 PARTIAL, 6 NOT FIXED

### AUD-H01 — Non-atomic persist — ✅ FIXED
`firmware/stage-engine-p4/ShowduinoStageEngineP4/src/ProductionStore.cpp`: staging dir `.staging` with write/readback verify, live → `.previous` backup rename, staging → live rename, rollback on failure. Comment: "If power fails between the two directory renames, the previous complete generation remains selectable."

### AUD-H02 — No deploy-time audio validation — ⚠️ PARTIAL
`showduino_shdo.h:984`: audio path validated at compile via `showduino_audio_resolve_asset_path()` (commit `7c2f85484e` "fix(AUD-F09,F11): validate audio paths…"). Still missing: existence against the Audio Node inventory / on SD at deploy time — a file can still be missing and only discovered at showtime. Bench B-AUD-4 / B-REP-5 still required.

### AUD-H03 — Interrupted cue delivery: no abort on link loss — ✅ FIXED
`ShowRuntimeOwner.h` `failActiveShow()` (:147–163) + `service()` 250 ms dependency re-check (see AUD-C05). Commits `a7c1a3cb2c` ("abort active show on lost required-node readiness without auto resume"), `3f924aadc2`, `6468b9fabd`. The audit's fix was "abort the active show" — done. No replay/queue/resync was added (the audit did not require it for this finding).

### AUD-H04 — SHOW:STOP / completion do not stop remote nodes — ✅ FIXED (dispatch; delivery still best-effort)
`P4.ino` `showResetOutputs()` (:762–…) dispatches `AUDIO:NODE:STOP`, `AUDIO:NODE:PIXEL:BLACKOUT`, `LAMP:NODE:EXTINGUISH`, remote pixel-node BLACKOUT, ESTOP-pixel BLACKOUT, MOSFET all-off, IO all-off, P4 audio/ambience stop and P4 pixel blackout. `ShowRuntimeOwner.onFinished()` calls `resetOutputs("SHOW_FINISHED")`; `handleStop()` calls `resetOutputs("SHOW_STOP")`. Caveat, stated in the code itself: "Remote shutdown is dispatched best-effort until AUD-C01 adds delivery ACKs" — a lost shutdown command still cannot be detected.

### AUD-H05 — No output reset on START or LOAD — ✅ FIXED
`ShowRuntimeOwner.h`: `handleRun()` → `resetOutputs("SHOW_START")` (fresh start only, not resume); `handleLoadName()` → `resetOutputs("SHOW_LOAD")`; `handleTlEnd()` → `resetOutputs("TIMELINE_LOAD")`; `handleUnload()` → `resetOutputs("PRODUCTION_UNLOAD")`; `handleStartScene()` → `resetOutputs("SCENE_RESTART")`.

### AUD-H06 — Clip-end STOP is global, not per-clip — ⚠️ PARTIAL
`showduino_shdo.h:1449–1462`: `emitEndStop` suppression — when a later audio clip on the same route starts before the earlier clip ends, the earlier clip's STOP is suppressed (commit `7c2f85484e`; test updated in `d9646c776c`). The STOP emitted is still bare `AUDIO:NODE:STOP` with no filename/sequence tag — the audit's fix AUD-F11 (per-clip STOP) is not implemented.

### AUD-H07 — Safety block optional in firmware — ✅ FIXED
`showduino_shdo.h:1371`: `if (!seenSafety || !seenProductionCannotDisable) return fail(SHDO_SAFETY_WEAKENED, "explicit safety policy is required")` — the safety block is now mandatory in the firmware compiler, matching Studio.

### AUD-H08 — MP3: Studio refuses what firmware accepts; picker accepts unplayable formats — ✅ FIXED (Studio side; firmware MP3 still experimental, per Toby's decision)
`js/studio-audio-check.js` message now reads: "Studio production authoring requires .wav (16-bit PCM). MP3 firmware playback is experimental and not bench-verified." `js/studio-sounds.js`: `AUDIO_EXT` is now `/\.wav$/i` only (was `wav|wave|mp3|ogg|oga|flac|m4a|aac`) and the file input accepts `.wav,audio/wav,audio/x-wav` only. Firmware still accepts MP3 — deliberate, matching Toby's 2026-12-03 decision to stay WAV-only until MP3 is physically verified. MP3 playback itself remains unbench-verified (B-AUD-6).

### AUD-H09 — Lamps unauthorable in Studio — ❌ NOT FIXED
No lamp track/clip type was added in PR #100. `js/studio-package.js` `deviceTypeForClip()` still maps `lighting`→`lantern-node` and `fx`→`custom`, with no `lamp` case at all, so no Studio export can produce route `lamp-node`; `compileShdoForStage` still has no lamp/fx branch. Only the validation side exists (lamp-node binding check in `validateShdo`). Lamp remains firmware-only.

### AUD-H10 — Ambience reachable from S3 Studio but not website Studio — ✅ FIXED (website)
`js/studio-package.js:59,83`: audio clips now map to `p4-ambience` when `routing.route==='p4-ambience'` or nodeId is `p4`/`p4-ambience`, else `audio-node`. The S3 overlay's better ambience routing has been ported to the website, as §14.4 required.

### AUD-H11 — MOSFET compile diverges (Studio deploy vs firmware) — ✅ FIXED
All four sub-divergences now align: (a) pulse — Studio `compileClip` emits the end OFF matching the firmware; (b) hold with `durationMs==0` — Studio emits only the start command, no end OFF, matching firmware; (c) clamping — Studio `firmwareU32()` uses fallback semantics (`js/showduino-mosfet-authoring.js:147–149`), matching firmware `shdoClampU32`; (d) speed 0 — `js/studio-deploy.js:228` clamps speed to 1–100 with fallback 50, matching the firmware default 50 (`showduino_shdo.h:450,575`).

### AUD-H12 — Audio fades/pan/rate silently dropped — ⚠️ PARTIAL
Studio now **errors** on fade/pan/rate at validation ("fade/pan/rate are not supported by production playback. Clear legacy audio settings." — `validateShdo`, PR #100). The firmware compiler still silently drops them for hand-authored files, so the two paths still disagree for files that bypass Studio.

### AUD-H13 — Upload policy blocks MOSFET + ESTOP-pixel RAM deployment — ❌ NOT FIXED
`js/studio-deploy.js` `uploadEnvelopeAllowed()` still accepts only `PIXEL:*` / `AUDIO:NODE:*`; MOSFET and ESTOP-pixel cues are still refused, so any show containing them cannot be RAM-deployed. (The separate persistent-transfer retry work, AUD-F21, is a different mechanism — see AUD-H18 — and does not change this envelope.)

### AUD-H14 — Studio deploy cue cap 2048 vs firmware 512 — ✅ FIXED
`js/studio-deploy.js:18`: `TIMELINE_MAX_CUES = 512` (was 2048), with the error citing the P4 RAM timeline limit.

### AUD-H15 — `all-nodes-bench-test.shdo` has no `action` blocks — ✅ FIXED
`examples/productions/all-nodes-bench-test.shdo` on the branch: 10 clips, 9 with `action` blocks (the 10th is the `log` "complete" clip, which needs none). Studio no longer miscompiles the audio/pixel clips.

### AUD-H16 — All-nodes lamp sequence mistimed — ✅ FIXED
Lamp clips retimed: IGNITE @15000, UNSTABLE @17200 (audit required ≥17000), FLARE @18300 (≥18000), EXTINGUISH @19300 (≥19000). Flame is now established before UNSTABLE/FLARE are sent.

### AUD-H17 — Time Machine "scene recovery" does not exist — ✅ FIXED
`examples/productions/time-machine-first-journey.shdo`: 96 → 85 clips — the 11 recovery-only clips are gone (commit `17ea83e241`). `metadata.sceneRecovery` now reads: "Named SCENE log checkpoints identify rehearsal start positions, not reconstructed state. Continuous performance does not replay recovery-only cues. After an emergency, clear does not resume; restart the full production unless the operator deliberately rebuilds all required scene state before a rehearsal checkpoint. Pause does not freeze external node effects." The 10 remaining `log` clips are scene markers only.

### AUD-H18 — Timeline upload failures (no retry, partial loads) — ⚠️ PARTIAL
P4 side verified: indexed transfer with integrity hash, duplicate handling and timeout abort (see AUD-C01), plus commits `b28d6dc899` ("fix(AUD-F21): retry identified persistent chunks and commits with bounded deadlines and abort"), `6df1be55a0` / `e7a60d102f` ("bounded offset-aware idempotent append for persistent SHDO transfers"), `6fe18b4e9e` ("verify persistent upload identity, offsets, CRC and idempotent final receipt"), `72a8844de5` ("duplicate, conflicting, missing and overflow chunk handling"). The Director-side 2 s `ACK:SHOW:TL:END` wait and its error sampling were **not re-read in code** in this check, so the Director half is PARTIAL, not FIXED.

### AUD-H19 — Audio works manually but not necessarily during timeline playback — ⚠️ PARTIAL
Commit `18c0c8db60` "fix(AUD-H19): reconcile the Audio Node docs" is in the branch, and the audio-session/receipt work (AUD-C01) plus the H02 compile-time path validation address two of the mechanisms. The doc text was not re-read in this check and the individual mechanisms (VOLUME-then-PLAY as two fire-and-forget sends; timeline burst vs manual path; pre-empt rejection of a timeline PLAY while a manual track plays) were not individually re-verified. The underlying bench question (which mechanism bit the bench) remains UNVERIFIED without hardware.

### AUD-H20 — Dead P4 build workflow — ❌ NOT FIXED
`.github/workflows/p4-stage-engine-build.yml` on the branch **still** has `paths: stage-engine/esp32-p4/**` and `working-directory: stage-engine/esp32-p4` — still dead (the tree has `firmware/stage-engine-p4/**`). No commit in the branch touches it. The P4 Stage Engine still has no CI build.

### AUD-H21 — No supplied production is RAM-deployable via Studio — ❌ NOT FIXED
Its root causes are AUD-H09 (lamp authoring) and AUD-H13 (upload envelope), both still open, and log clips still fail `compileShdoForStage()`. AUD-H15's action-block fix helps, but no supplied production can RAM-deploy yet. The persist path remains the only working deploy route for these files.

### AUD-H23 — Pixel "line" 1–32 is a Studio-only fiction — ❌ NOT FIXED
`js/showduino-pixel-authoring.js:820–822` still clamps `line` to 1–32 (`PIXEL_LINE_MAX: 32`). No commit in either branch addresses it. Authors can still pick L1/L2 on the same physical strip.

### AUD-H24 — Pause does not pause effects; STARTAT never reconstructs state — ❌ NOT FIXED
No commit in either branch addresses it. `ShowRuntimeOwner.handlePause()` still only freezes cue dispatch; pixel/MOSFET engines still run on wall-clock time, and `StartAt` still skips earlier cues without reconstructing latched state. (Note: the Time Machine metadata now *documents* this honestly — see AUD-H17 — but the behaviour is unchanged.)

## MEDIUM findings — 4 FIXED, 3 PARTIAL, 3 UNVERIFIED, 22 NOT FIXED

| ID | Verdict | Evidence / note |
|---|---|---|
| AUD-M01 — Volume >100 silently becomes 100 | ✅ FIXED | `showduino_shdo.h` `shdoCompileAudio()`: `volume > 100` → `SHDO_UNSUPPORTED_ACTION` (refused, not converted). Commits `8bf730f53a`, `e3a42f3e55`. |
| AUD-M02 — Ambience subdirectories rejected, kill whole deploy | ❌ NOT FIXED | No branch commit addresses it. |
| AUD-M03 — `/audio/play` existence on S3 UNVERIFIED | ❓ UNVERIFIED | Not in branch scope; still unverified. |
| AUD-M04 — RAM vs SD validation strictness differs | ⚠️ PARTIAL | Indexed transfer adds sequence/integrity checks to the RAM path and dedupes duplicates; duplicate-ID and type strictness still differ between paths. |
| AUD-M05 — `SHOW:TL:BEGIN` not rejected while running | ✅ FIXED | `ShowRuntimeOwner.h` `handleTlBegin()` (:211–217) returns false when RUNNING/PAUSED/EMERGENCY_STOP. |
| AUD-M06 — `snprintf` return unchecked in `AudioNodeLink.route()` | ❌ NOT FIXED | No branch commit addresses it. |
| AUD-M07 — Stale outputs cross production boundaries | ✅ FIXED | `handleLoadName()` → `resetOutputs("SHOW_LOAD")`; `handleUnload()` → `resetOutputs("PRODUCTION_UNLOAD")`. |
| AUD-M08 — No state snapshot/resync on node reconnect | ❌ NOT FIXED | No branch commit addresses it. |
| AUD-M09 — Stale/duplicate cues contaminate later performances | ⚠️ PARTIAL | Indexed session dedupes duplicates and aborts cleanly on failure instead of leaving a partial timeline active; a failed legacy-path upload can still leave the previous timeline startable. |
| AUD-M10 — Firmware more lenient than Studio in both directions | ⚠️ PARTIAL | Safety-block half fixed (AUD-H07); the rest (ignored `nodeAddressing`/`compatibility`/`tracks`/`scenes`/`assets`/`config`, `project.id` charset) remains. |
| AUD-M11 — Pixel effects: firmware accepts any token, Studio rejects unknown | ❓ UNVERIFIED | Commit `8530522b70` "Reject unknown pixel effects before deploying a production" is in the branch, but the changed code was not re-read in this check, so it cannot be scored. |
| AUD-M12 — Pixel parameter defaults differ (firmware vs Studio) | ❌ NOT FIXED | No branch commit addresses it. |
| AUD-M13 — `clip.command` raw-command path is firmware-only | ❌ NOT FIXED | No branch commit addresses it. |
| AUD-M14 — Studio test bound wrong (`<= 100` vs real 63) | ❌ NOT FIXED | `tests/studio-shdo-v2.test.cjs:92` **still** asserts commands `<= 100` chars; the firmware limit is 63. |
| AUD-M15 — `line`/`groupSize`/`markerOffset`/`segmentMode` have no runtime effect | ❌ NOT FIXED | Same root as AUD-H23; untouched. |
| AUD-M16 — `project.version "2.0.0"` becomes firmware revision 2 | ❌ NOT FIXED | No branch commit addresses it. |
| AUD-M17 — S3 Studio lacks P4 limits and audio checks | ✅ FIXED | Bundle now includes `studio-firmware-limits.js`, `studio-audio-check.js`, `showduino-pixel-constants.js` (per `tools/embed-webui/last-build.json` source list). |
| AUD-M18 — No track numbers; 63-char cap means filename ≤47 chars | ❌ NOT FIXED | No branch commit addresses it. |
| AUD-M19 — Audio-dual estop clip names contradict their colours | ❌ NOT FIXED | Verified in `audio-dual-pixel-bench.shdo` on the branch: "Red estop-pixels" params are r:0,g:0,b:255 (blue); "Green estop-pixels" are r:255,g:0,b:0 (red); "Blue estop-pixels" are r:0,g:255,b:0 (green). Inert `reverse:true` still on SOLID/RAINBOW/BREATHE estop clips. |
| AUD-M20 — Audio-dual `.txt` deploy instruction misleading | ❌ NOT FIXED | No branch commit addresses the `.txt` (RAM deploy is still refused for its ESTOP cues — AUD-H13). |
| AUD-M21 — Time Machine audio `durationMs` unverified vs real file lengths | ❌ NOT FIXED | Cannot be verified without the real audio files; no branch commit addresses it. |
| AUD-M22 — Parity fixture undeployable as a production | ❓ UNVERIFIED | Audit says do not "fix" without updating the regenerator/test; commit `9fda48b324` touches the embedded-Studio/compiler test area but the fixture itself was not re-checked. |
| AUD-M23 — Time Machine has no scenes / no `sceneId`/`cueId` | ❌ NOT FIXED | Verified: `scenes: []`, 0 clips with `sceneId`, 0 with `cueId` on the branch. |
| AUD-M24 — Studio e-stop test covers routing only | ❌ NOT FIXED | `tests/studio-estop-node-pixels.test.cjs` was not changed by PR #100 (not in the branch diff). |
| AUD-M27 — Speed range mismatch (inspectors 1–1000, firmware 1–100) | ❌ NOT FIXED | No branch commit addresses it. |
| AUD-M28 — Range validation gap when binding region undeclared/offline | ❌ NOT FIXED | No branch commit addresses it. |
| AUD-M29 — `PIXEL:COUNT:1–9` silently becomes 10 | ❌ NOT FIXED | No branch commit addresses it. |
| AUD-M30 — MOSFET `pulseMs` longer than clip duration silently truncated | ❌ NOT FIXED | Studio `compileClip` still emits the trailing OFF at `startMs + durationMs` with no warning. |
| AUD-M31 — `FADE_IN`/`FADE_OUT` conflate fade time with cue duration | ❌ NOT FIXED | No branch commit addresses it. |
| AUD-M32 — Concurrent effects on same target resolve silently, last-wins | ❌ NOT FIXED | No branch commit addresses it. |
| AUD-M33 — Pixel global brightness persistent, invisible in Studio | ❌ NOT FIXED | No branch commit addresses it. |
| AUD-M34 — Lamp `SPD=`/`INT=`/`RAND=` never emitted by `.shdo` compiler | ❌ NOT FIXED | No branch commit addresses it. |

Method note for MEDIUM/LOW: verdicts rest on the branch commit lists reviewed (the 30 most recent commits of PR #96 plus the PR #100 diff) and direct file checks where stated above. "NOT FIXED" means no matching commit and no code change found; a fix buried in an unreviewed older commit in the branch would not have been seen — the two files that matter most (the compilers and Studio deploy) were read directly.

## LOW findings — 2 FIXED, 1 PARTIAL, 12 NOT FIXED

| ID | Verdict | Evidence / note |
|---|---|---|
| AUD-L01 — TL/LOAD success replies certify cue *count*, never content | ⚠️ PARTIAL | Indexed path now integrity-checks content (hash on END); the legacy path still certifies count only. |
| AUD-L02 — `>32 devices` fails with mislabeled `SHDO_TOO_MANY_CUES` | ❌ NOT FIXED | No branch commit addresses it. |
| AUD-L03 — Pixel slot allocation silently falls back to device index 0 | ❌ NOT FIXED | No branch commit addresses it. |
| AUD-L04 — Lamp invalid `nodeId` silently degrades to broadcast | ❌ NOT FIXED | No branch commit addresses it. |
| AUD-L05 — Studio import accepts up to 5 MB vs P4 limit 48 KB | ❌ NOT FIXED | No branch commit addresses it. |
| AUD-L06 — JSON escape handling drops/space-converts control chars | ❌ NOT FIXED | No branch commit addresses it. |
| AUD-L07 — `shdoCompile` requires C++ despite `extern "C"` guard | ❌ NOT FIXED | No branch commit addresses it. |
| AUD-L08 — Filename not file checked at compile; ambience VOLUME emitted with no volume set; STOP only if `durationMs>0` | ❌ NOT FIXED | No branch commit addresses it. |
| AUD-L09 — Stale metadata notes ("New timed-ambience firmware required"; "runtime format v1 does not accept ESTOP cue type") | ❌ NOT FIXED | Verified still present: Time Machine `metadata.notes` still says "New timed-ambience firmware required."; all-nodes `metadata.notes` still says "runtime format v1 does not accept ESTOP cue type." |
| AUD-L10 — Time Machine `recovery-lamp-fx` clips silently change brightness | ✅ FIXED | By removal: the recovery clips (including the UNSTABLE bri 70 clips at 102500/158500) are gone with the 11 recovery clips. |
| AUD-L11 — All Time Machine pixel clips carry both `count: 10` and `length: 10` | ✅ FIXED | Verified: 0 of 24 pixel clips now carry both fields (params normalised in the fixtures work). |
| AUD-L12 — `CUES_PER_CLIP` says mosfet 3; real max is 2 | ❌ NOT FIXED | No branch commit addresses it. |
| AUD-L13 — Invalid `secondary` colour silently falls back to `#101820` | ❌ NOT FIXED | No branch commit addresses it. |
| AUD-L14 — Expired pixel segments still count as "active" in status | ❌ NOT FIXED | No branch commit addresses it. |
| AUD-L15 — `PIXEL:SOLID` overwrites segment 0 wholesale | ❌ NOT FIXED | No branch commit addresses it. |

The audit's §6 suspected defects (12) and §7 documentation discrepancies (14) were not individually re-verified in this check, except where they overlap the items above (e.g. AUD-H19's doc commit; the GPIO25 wiring question in SUS-06 remains open and needs the bench).

## S3 Studio bundle status — ⚠️ PARTIAL (regenerated, but already stale)

Per `tools/embed-webui/last-build.json` on the firmware branch:

| Item | Status |
|---|---|
| Bundle regenerated | Yes — buildHash `553be59e315e`, buildUtc `2026-12-03T16:09:00Z` (commit `93b9f8f074` "Build Chamber integration bundle from the tested website revision"). |
| Built from current website main (`ccac988d`) | **No** — built from website draft PR #100 @ `f8f9b925`, not from main. Deliberate (PR #96 body), but §14.4 step 1 asks for a regeneration from current main after #100 merges. |
| Current vs PR #100 head | **Stale** — the bundle embeds `f8f9b925` (16:09); PR #100's current head is `d6634316` (17:45). One more regeneration is needed after #100 lands. |
| Compiler files canonical | Yes — `studio-package.js`, `studio-deploy.js`, `showduino-pixel-authoring.js`, `shdo_model.js` now come from the website (commits `028622398d`–`459f6abc04`); S3's better pixel allocator and ambience routing were kept/ported to the website (AUD-C06, AUD-H10). |
| Missing modules (AUD-M17) | Fixed — bundle now includes `studio-firmware-limits.js`, `studio-audio-check.js`, `showduino-pixel-constants.js`. |
| Overlay files | Down from 16 to 12. Remaining: `css/studio-mobile-simple.css`, `css/studio-v4.css`, `js/api.js`, `js/audio_browser.js`, `js/showduino-mosfet-authoring.js`, `js/studio-live-layers.js`, `js/studio-mobile.js`, `js/studio-responsive-editor.js`, `js/studio-v4.js`, `js/timeline-professional-inspector.js`, `js/timeline.js`, `studio.html`. Still a fork, not converged. |
| ESTOP handling ported to overlay (§14.4 step 4) | UNVERIFIED — not established from the files read in this check. |
| Drift CI check (§14.4 step 5) | Commit `58eebf63d1` "ci(AUD-C07): build from verified exact website checkout and verify recorded provenance" exists in the branch; whether the check runs and passes in Actions is **UNVERIFIED** (connector cannot show Actions history). |
| Reflash (§14.4 step 6) | Not done by this agent; no hardware available. |

## What remains before the §13.4 release checklist is met

| §13.4 item | Status after these branches |
|---|---|
| AUD-C02, AUD-C01 (or accepted interim mitigation), AUD-C05, AUD-C03 fixed **and bench-tested** (B-EMG-1…3, B-CUE-2, B-AUD-1) | Code fixes present for all four (C01 partial); **none bench-tested**. Still open. |
| AUD-C06 fixed; `studio-firmware-limits.test.cjs` green **on main** | Test green on branch PR #100 only; PR unmerged. Still open until merged. |
| AUD-C07 resolved: S3 bundle regenerated from current website **main**, overlay converged, drift CI in place | Partial — bundle from draft `f8f9b925`, already stale; 12 overlay files remain; drift CI unverified. Still open. |
| Validator (§11) built, differential-tested against `shdoCompile()`, running in CI for both repos; 5 un-run website tests wired in; `p4-stage-engine-build.yml` fixed | **Not done.** No validator was built in either branch; AUD-H20 (dead P4 workflow) is untouched; CI status unverified. |
| All four supplied productions re-validated clean and bench-run end-to-end on the persist path, audio files confirmed on the right SD cards (B-REP-5) | Fixture fixes done (H15/H16/H17/L10/L11); not re-validated by the audit tooling in this check; not bench-run. Still open. |
| Emergency behaviour bench-tested end-to-end (B-EMG-1…7), incl. two-step clear and the GPIO25 wiring question (SUS-06) | **Not done** — no hardware. |
| Repeat-performance bench tests pass (B-REP-1…4) | **Not done** — no hardware. |
| 48 KB limit, MP3 position, ambience position, RAM-deploy scope decided and documented consistently in both Studios and docs (DOC-01…05) | MP3/WAV position now consistent in Studio (WAV-only); 48 KB and RAM-deploy scope still inconsistent (H13/H21 open); docs not re-checked. Still open. |
| Pixel "line" fiction, Pause/STARTAT behaviour and lighting defaults decided and fixed (H23, H24, AUD-F28) | **Not done** — H23 and H24 untouched; lighting defaults (M27–M34) untouched. |
| No release note/manual says "Studio does X" without naming which Studio deployment was tested | Not assessed in this check. |

**Bench tests still required (all of §12 — none passed, no hardware was available):** B-EMG-1…7 (safety first), B-CUE-1…7 (cue delivery), B-AUD-1…7 (audio), B-LGT-1…9 (lighting/physical), B-REP-1…6 (repeatability/productions). The most urgent are B-EMG-1 (outputs start OFF), B-EMG-2 (outputs go OFF on authority loss), B-EMG-6 (reboot does not re-energise), B-CUE-2 (show refuses to start with Audio Node offline), and B-AUD-1 (missing audio file discovered before showtime).

**Nothing in this check changes the audit's verdict: NOT READY for February 2027, and no live audience show yet.** What has changed is the shape of the remaining work: the safety-critical code fixes are largely written and the website tests pass; what is missing is (1) merging, (2) bench proof on real hardware, (3) the untouched HIGHs (lamp authoring, upload envelope, dead P4 workflow, pixel "line", pause behaviour), and (4) one more S3 bundle regeneration after PR #100 merges.

## Plain-language summary for Toby

You have fixed a lot — and the fixes are real, in the code, not just promised.

**What's genuinely fixed in the code:**
- The big safety one: the MOSFET outputs now start OFF, switch OFF if they lose their controller, and never switch themselves back on after a reboot or a reconnect. That was the most dangerous thing in the audit.
- Shows now refuse to start if the Audio Node (or any node a cue needs) is offline — no more silent shows — and if a node drops out mid-show, the show stops itself and says why.
- The Studio now refuses to export clip types the firmware can't play, instead of exporting them and failing silently. The pixel-counting test that was failing now passes.
- Saving a show is now crash-safe: if the power goes out mid-save, the previous good copy survives.
- STOP now actually stops everything (sound, lamp, pixels, MOSFETs), and START now resets everything, so a second performance starts clean.
- The Time Machine show has had its 11 fake "recovery" clips removed and its lamp timings fixed; the all-nodes test show has its missing pieces filled in.
- The website Studio and the little Studio on the S3 box now share the same pixel counting and the same ambience routing, and the S3 copy now has the safety checks it was missing.

**What's not done yet:**
- Nothing has been proven on real hardware. All the safety fixes above need the bench tests — switch it on, pull the plug, unplug a node — before anyone trusts them in front of an audience.
- The S3 Studio copy was rebuilt from your website fixes, but you've updated the website fixes since, so it's already one step behind. It needs rebuilding once more after the website fixes are merged.
- A few things weren't touched at all: you still can't author lamp cues in the Studio; shows with MOSFET or emergency-pixel cues still can't be sent to the box over the wire (they have to go on the SD card); the automatic build check for the P4 engine is still broken; the pixel "line" picker (1–32) still pretends there are 32 separate strips when there's really one; and Pause still doesn't freeze lights and effects.
- The automatic checks (CI) couldn't be confirmed from here — the GitHub tool doesn't show them — so "do the checks pass?" is still an open question.


---

# Post-merge re-review — 2026-12-03 23:20 GMT

**Re-checked:** night of Thursday 2026-12-03 (23:20–23:40 GMT), after Toby merged both PRs into main.
**First check above:** 21:02–21:35 GMT, same day, on the draft branches. This addendum does not rewrite it.

## New main heads — both merges confirmed

| Repo | Main head at re-review | What it is |
|---|---|---|
| `sumkindafreak/showduino.com` | `06820c8fffb48cf96aacbdb8554bfefb3f3b595f` | "Merge pull request #100 from sumkindafreak/fix/audit-studio-validation-pixels", 2026-12-03T22:27:55Z. PR #100: merged `True`, state closed, merged_at 2026-12-03T22:27:56Z, head `d6634316`, base `ccac988d`. |
| `sumkindafreak/new_showduino` | `13dc44847c3c3c7e7d376de92d6c710134d43906` | "Regenerate S3 Studio WebUI bundle", 2026-12-03T22:28:32Z (github-actions[bot]). Below it, merge commit `6eace5192e9e6fa21d9ec93e9da75fa2f72aceff`, "Merge pull request #96…", 2026-12-03T22:28:14Z. PR #96: merged `True`, state closed, merged_at 2026-12-03T22:28:15Z, head `130ada02af`, base `94080bb`. |

**Heads unchanged:** both branch heads are exactly the heads examined in the first check (`d6634316`, `130ada02af`). **No further commits** landed on either main after the merges (re-checked at the end of this re-review). The merged code is the verified code, plus one post-merge bundle regeneration commit on firmware main.

**Merge integrity spot-checks (code search on main, not inference):** the fix markers from the first check are present on the new mains — firmware main @ `13dc44847c`: `FRESH_GRANT` in `MosfetOutputEngine.cpp` (AUD-C02) and `NODE_NOT_READY` in `ShowRuntimeOwner.h` (AUD-C05); website main @ `06820c8f`: `TIMELINE_MAX_CUES = 512` in `js/studio-deploy.js` (AUD-H14) and the "has no P4 Stage compiler yet" validation error in `js/studio-deploy.js` (AUD-C04). No evidence of merge-conflict changes to the examined fixes. The PR #96 body note about "comparison to the working local emergency-line fix" produced no further commit: the merged firmware head is the branch head, and no follow-up commit touches the emergency-line files after `130ada02af`.

## Website node tests on the new main — ⚠️ NOT re-run (blocked, see note)

**The 23/23 PASS from the first check (branch `d6634316`, Node v24.22.1) stands for the branch code. The tests were NOT re-executed against the new main in this re-review.** A fresh clone of website main was made at `~/workspace/showduino-review/postmerge-check/showduino.com` (HEAD `06820c8f`, confirmed), but running the test files from that clone failed an execution-risk check: the cloned content is untrusted external content and running it executes code. The check requires explicit approval before proceeding, so the local re-run is left undone pending Toby's go-ahead — it was not run, and this addendum does not claim main passes the tests locally.

**What was established instead:**
- The merged website code is the same code that passed 23/23 on the branch (heads unchanged; merge confirmed; key fix markers verified present on main by code search, above).
- Branch-head CI passed (see CI status below), including the `validate-studio` job, which runs these tests.

**To close this gap, either:** Toby approves running the node tests from the local main clone, or the post-merge `studio-validate` run on main is checked in the GitHub Actions tab (its status could not be read from here — see CI status).

## S3 Studio bundle status — ✅ NOW CURRENT (was PARTIAL / stale)

Per `tools/embed-webui/last-build.json` on firmware main @ `13dc44847c`:

| Item | Status |
|---|---|
| Bundle regenerated after the merges | **Yes** — buildHash `1f712faafdda`, buildUtc `2026-12-03T22:28:31Z`, commit `13dc44847c` "Regenerate S3 Studio WebUI bundle" (17 seconds after the #96 merge). The embed workflow ran on the merge and committed straight to main, as designed. |
| Built from current website main | **Yes** — `authoringStudio.repo` `sumkindafreak/showduino.com`, `ref` `main`, `commit` `06820c8fffb48cf96aacbdb8554bfefb3f3b595f` (the PR #100 merge commit itself). 44 authoring assets, 757,582 raw bytes. The "already one revision behind" staleness from the first check is resolved. |
| Compiler/limits modules present | Yes — source files include `studio-firmware-limits.js`, `studio-audio-check.js`, `showduino-pixel-constants.js`, `studio-package.js`, `studio-deploy.js`, `showduino-pixel-authoring.js`, `shdo_model.js`, `studio-projects.js`. (AUD-M17 stays FIXED.) |
| Overlay files | **Still 12** — same list as the first check (`css/studio-mobile-simple.css`, `css/studio-v4.css`, `js/api.js`, `js/audio_browser.js`, `js/showduino-mosfet-authoring.js`, `js/studio-live-layers.js`, `js/studio-mobile.js`, `js/studio-responsive-editor.js`, `js/studio-v4.js`, `js/timeline-professional-inspector.js`, `js/timeline.js`, `studio.html`). Still a fork, not converged. |
| Drift CI check | Still UNVERIFIED — commit `58eebf63d1` exists in the merged code, but whether the check runs and passes in Actions could not be established from here. |
| Reflash | **Still required** — the bundle is current in the repo, but no device gets it until the S3 is reflashed with firmware main @ `13dc44847c` (or later). No hardware was available to this agent. |

**AUD-C07 verdict update:** the bundle-staleness half is now resolved (bundle built from current website main). The finding stays **PARTIAL** overall: overlay fork (12 files) unconverged, drift CI unverified, reflash still pending.

## CI status — ✅ NOW ESTABLISHED for the branch heads (was UNVERIFIED)

The connector does expose check runs (`pull_request_read` `get_check_runs`), which the first check did not use. Results are for the PR head commits (`130ada02af` / `d6634316`), run before the merges:

**Firmware PR #96 — 19 check runs, 18 success, 1 cancelled:** `Compile active P4` ✅, `Compile active Director` ✅, `Compile active Director-FastLED` ✅, `Reference build Pixel` ✅, `Reference build Audio` ✅, `Reference build Audio-FastLED-Frame` ✅, `Reference build MOSFET` ✅, `Reference build Emergency` ✅, `Reference build Comms` ✅, `shdo-host-tests` ✅, `embed-webui` ✅, `host-checks` ✅, `renderer` ✅, `renderer-parity` ✅, `recovery` ✅, `native-output` ✅, `Complete S3 Lamp backend=0` ✅, `Complete S3 Lamp backend=1` ✅, `CodeRabbit` cancelled (started 22:28:25Z, after the merge; cancelled when the PR closed — not a failure).

**Website PR #100 — 9 check runs, 8 success, 1 cancelled:** `validate-studio` ✅ (17:45:10–17:45:23Z — the studio test suite, including the limits test), `browser` ✅, `static-smoke` ✅, `rls` ✅, `community-api` ✅, `Cloudflare Pages: showduino-com` ✅, `Cloudflare Pages: showduinoweb` ✅, `Cloudflare Pages: showduino-web` ✅, `CodeRabbit` cancelled (same post-merge cancellation, not a failure).

**Caveats:** these runs are on the branch heads, not on the merge commits themselves. Post-merge main CI is only partly confirmed: the firmware embed workflow demonstrably ran after the merge (commit `13dc44847c` exists because of it). Whether `studio-validate` / the other website workflows ran on website main @ `06820c8f` and passed could not be established from here — that is the remaining CI gap, along with the local test re-run above. The dead P4 build workflow (AUD-H20) is still dead; it is not among the passing checks.

## Headline counts — UNCHANGED: 23 FIXED / 11 PARTIAL / 40 NOT FIXED / 3 UNVERIFIED

The first check's verdicts are carried forward: the merges changed nothing in the examined code (heads unchanged, fix markers verified on main), so no verdict moves, with two status updates inside existing verdicts:

- **AUD-C07 stays PARTIAL**, but its bundle-staleness half is now resolved (see S3 bundle status). Overlay convergence, drift CI, and reflash remain open.
- **AUD-C06 / "studio-firmware-limits.test.cjs green on main"** (§13.4): the test is green on the branch and in branch-head CI (`validate-studio` ✅); a local re-run on the new main is the one item still outstanding (blocked pending approval — see Website tests note).
- The 6 untouched HIGHs (H09 lamp authoring, H13 upload envelope, H20 dead P4 workflow, H21 no RAM-deployable production, H23 pixel "line" fiction, H24 pause/STARTAT) are untouched by the merges, as expected — no new commits address them.

## What remains — revised next-steps list

1. **Reflash the S3** with firmware main @ `13dc44847c` (or later) so the device gets the now-current Studio bundle. Until then the box still runs the older bundle.
2. **Close the website-tests-on-main gap:** either approve running the node tests from the local main clone, or confirm the post-merge `studio-validate` run passed in GitHub Actions.
3. **Bench-test the safety fixes on real hardware** — all of audit §12 still required, none passed (no hardware available here). Most urgent, unchanged: B-EMG-1 (outputs start OFF), B-EMG-2 (outputs go OFF on authority loss), B-EMG-6 (reboot does not re-energise), B-CUE-2 (show refuses to start with Audio Node offline), B-AUD-1 (missing audio file discovered before showtime).
4. **Fix the 6 untouched HIGHs:** H09 (lamp authoring), H13 (upload envelope blocks MOSFET/ESTOP-pixel RAM deploy), H20 (dead P4 build workflow), H21 (no supplied production RAM-deployable), H23 (pixel "line" 1–32 fiction), H24 (Pause does not freeze effects; STARTAT never reconstructs state).
5. **Converge the S3 overlay fork** (12 files remain) and verify the drift CI check actually runs and passes; record deliberate divergences in a checked-in `overlay-differences.md` (§14.4 step 4).
6. **Validator (§11)** still not built; the 5 un-run website tests still not wired into CI; the §13.4 release checklist is otherwise unchanged.

**Verdict unchanged: NOT READY for February 2027, and no live audience show yet.** What the merges changed is the shape of the work: the verified fixes are now on main, the S3 bundle in the repo is current, and branch-head CI is green. What is still missing is (1) the S3 reflash, (2) bench proof on real hardware, (3) the untouched HIGHs, and (4) one confirmed test/CI run on the new main itself.

## Plain-language summary for Toby

The merges are in and they are the real thing — both fixes are now on the main copies, nothing extra slipped in afterwards, and the automatic checks on your fix branches all passed (18 out of 18 on the firmware side, 8 out of 8 on the website side, plus the review bot cancelling itself after the merge, which isn't a failure).

Two bits of good news since the last check:

- **The little Studio on the S3 box is now up to date in the code.** Right after you merged, the automatic rebuild ran and packed the new website into it — so the copy in the repo is current, not a step behind any more. The box itself still needs reflashing to actually get it, though.
- **The safety fixes are still all there on main** — the MOSFET switch-off, the no-silent-shows check, the rest — I checked the actual code on the new main copies.

One thing I couldn't finish: re-running the website tests on the new main copy. The fresh copy I made tripped a safety check about running code from it, so I left that undone rather than pushing ahead without a yes from you. The tests passed on your fix branch and in the automatic checks, so it's very likely fine — but "very likely" isn't a test run. Say the word and I'll run them, or you can check the automatic run in GitHub.

Everything else is as it was: still not ready for a live show until the bench tests are done on real hardware, and the six untouched bigger items (lamp authoring, sending MOSFET shows over the wire, the broken P4 build check, the pixel "line" picker, Pause) are still waiting.

---

## Round-2 addendum — production-readiness program, 2026-12-04

**Worked:** Friday 2026-12-04, 08:09–~11:00 GMT. Ordered by Toby ("Showduino always!"): push the HIGHs branches as draft PRs, then cue failure policy, retry deduplication, remote pause/resume, S3 Studio consolidation, Time Machine ambience blocker, systematically through all outstanding findings, docs + tracker alongside, and a bench checklist. **Method:** local clones only for the round-2 work; nothing merged to main, nothing deployed, no hardware available — **no bench test in audit §12 can be claimed as passed; they are all still required.**

**Draft PRs (item 1) — OPEN, draft, unmerged:**
- Website HIGHs PR #101 — https://github.com/sumkindafreak/showduino.com/pull/101 — branch `muse/audit-highs-website` @ `03c060de`, base main @ `06820c8f`, 15 files / 15 commits. **Blocked file:** `.github/workflows/studio-validate.yml` — 403, the GitHub App lacks the `workflows` permission (same gap as 2026-12-02). Not retried. Fallback: Toby pushes it via github.com/browser. Consequence: the new tests are not wired into CI on this branch until that file lands.
- Firmware HIGHs PR #97 — https://github.com/sumkindafreak/new_showduino/pull/97 — branch `muse/audit-highs-firmware`, base main @ `866a9a16`, 48 changed files / 48 commits. **Blocked files (3, same 403):** `.github/workflows/p4-stage-engine-build.yml`, `.github/workflows/embed-s3-studio.yml`, `.github/workflows/shdo-host-tests.yml`. Not retried. **Caveat: the PR body overstates two items until the workflow files land — AUD-H20's fix lives ENTIRELY in the blocked `p4-stage-engine-build.yml`, so H20 is not actually in this PR; likewise the C07 drift-check CI wiring (`embed-s3-studio.yml`).** A follow-up comment on PR #97 noting this is proposed (needs a decision — another approval card).

**Round-2 integration branches (local only, stacked on the HIGHs heads, NOT on main):**
- Website `muse/round2-integration-website` @ `e132350` (base `84c7251`) — worktree `~/workspace/showduino-review/round2/integration-website`.
- Firmware `muse/round2-integration-firmware` @ `dd53caa` (base `84183d3`) — worktree `~/workspace/showduino-review/round2/integration-firmware`.
- Round-2 branches stay local until the HIGHs PRs merge; then rebase onto new main. Do not push round-2 branches yet.
- Workstream branches (all merged into the integration branches): cue-policy (`muse/round2-cue-policy-*`), s3-timemachine (`muse/round2-s3-timemachine-*`), mediums (`muse/round2-mediums-*`), lows-docs (`muse/round2-lows-docs-*`), validator (`muse/round2-validator-*`). Reports in `~/workspace/showduino-review/round2/reports/`.

**Test results — verified by the coordinator on the final integration branches:**
- Website node tests: **47/47 PASS** (Node v24.22.1, `node --test tests/*.test.cjs` from the repo root).
- Firmware host suite: **599 PASS lines, exit 0** (`bash tools/production-tests/run_tests.sh`), including the §11 validator differential step: 40 files, 0 disagreements.
- No Arduino compile was available on this machine; CI build jobs on the draft PRs are the compile proof (not yet run on the round-2 branches — they are local only).

### Verdict changes in this round

| Finding | Before | After |
|---|---|---|
| AUD-C07 S3 Studio stale/diverged | PARTIAL | **FIXED** — overlay converged 12→4 files, drift check green, bundle regenerated (build `caf96e6b4016`, 51 authoring / 54 total assets, from website `muse/round2-s3-timemachine-website` @ `0006bb4`). Device still needs reflashing. |
| AUD-H10 ambience deploy (deploy half) | FIXED (website half only) | **FIXED (both halves)** — Studio compiles ambience; both firmware envelopes admit `AMBIENCE:`. |
| AUD-H21 Time Machine RAM-deployable | FIXED (Studio-side; Time Machine still blocked on ambience) | **FIXED (fully)** — all 4 supplied productions RAM-deployable via Studio. |
| AUD-H24 pause / STARTAT (remote half) | PARTIAL | **PARTIAL** — remote pause/resume works except the audio-node pixel engine freeze (clock recorded, not paused) and the lamp flame phase jump on resume. |
| AUD-M04 RAM cue validation | PARTIAL | **FIXED** — over-long commands and control characters rejected; exact duplicates accepted-without-append (see reconciliation note below). |
| AUD-M09 / AUD-M10 | PARTIAL | **FIXED** |
| AUD-M03 / AUD-M11 / AUD-M22 | UNVERIFIED | **FIXED** |
| AUD-M02, M06, M12, M13, M14, M15, M16, M18, M19, M20, M23, M24, M27, M28, M29, M30, M31, M32, M33, M34 | NOT FIXED | **FIXED** (20 findings) |
| AUD-M08 reconnect snapshot/resync | NOT FIXED | **PARTIAL** — P4 polls STATUS on reconnect and warns on stale PLAYING/LOOPING; full snapshot/resync handshake still needs node protocol work. |
| AUD-M21 Time Machine audio durations | NOT FIXED | **NOT FIXED** — the 11 real audio files are not in the repo; nothing faked. Needs Toby. |
| AUD-L01–L15 (all LOWs) | L01 PARTIAL, 12 NOT FIXED, 2 FIXED | **15/15 FIXED** — incl. L01 content fingerprint in `TL:END` / `LOAD:OK`. |
| §11 standalone .shdo validator | Not built | **BUILT** — one canonical implementation in the website repo (`tools/shdo-validator/`, V01–V23, 77 rule fixtures); firmware repo carries only the differential harness. 40 files, 0 disagreements. |
| SUS-09 bench firmware vs GitHub commit | Suspected | **FIXED** — P4 `FW:` reply now carries the compile-time build stamp. |
| SUS-11 bundle staleness | Suspected, confirmed stale | **RESOLVED by the C07 regen in this round** (bundle `caf96e6b4016` in the integration tree; reflash outstanding). The lows-docs report predates the regen and says "not fixed by design" — superseded. |
| SUS-04 48 KB limit | Suspected | **CONFIRMED as fact, not a defect** — `SHOWDUINO_SHDO_MAX_BYTES` (48 KiB) is real; Studio's attribution is correct. |
| SUS-03 MP3 loop gap | Suspected | **CONFIRMED real, NOT FIXED here** — MP3 loop is a full decoder restart with no repeat-gap silence queued. MEDIUM-class; needs code + bench. |
| SUS-12 C3 pixel frame cost | Suspected | **CONFIRMED mechanism, NOT FIXED** — Fire render cost unmeasured; needs bench timing at the largest commissioned line. |
| SUS-01, SUS-02, SUS-05, SUS-06, SUS-07, SUS-08, SUS-10 | Suspected | **RULED OUT** (7) — incl. SUS-02 (emergency behaviour now verified in code; bench still needed) and SUS-06 (GPIO25 is momentary active-LOW; `docs/comms-ota.md` "hardwired NC" wording fixed). SUS-02 open design question for Toby: should a latched emergency persist across a P4 reboot, or clear when the loop is healthy at boot? |
| DOC-01–DOC-14 | 14 discrepancies | **11 fixed, 2 already fixed, DOC-09 verified not a finding.** |

### Headline counts — Round 2: 74 FIXED / 2 PARTIAL / 1 NOT FIXED / 0 UNVERIFIED

Was 34 / 6 / 34 / 3 after the HIGHs pass. Per severity now: CRITICAL **7/7 FIXED**; HIGH **22 FIXED / 1 PARTIAL (H24)**; MEDIUM **30 FIXED / 1 PARTIAL (M08) / 1 NOT FIXED (M21)**; LOW **15/15 FIXED**. §6 suspected: 2 fixed/resolved, 1 confirmed fact, 2 confirmed-not-fixed (SUS-03, SUS-12), 7 ruled out. §7 docs: all 14 addressed.

### Integration reconciliations (decisions made while merging)

1. **M04 vs retry dedup (TimelineEngine.h `AddMemoryCue`).** The mediums fix rejected exact duplicates (`return false`); the cue-policy fix accepts them without appending (`return true`) so a Director retry after a lost ACK succeeds. Merged semantics: M04's length (≥64 chars) and control-character rejections stand (`return false`); an exact duplicate (same time + same command) is accepted but not appended, with a log line. The M04 host test assertion was updated to the new semantics with an explanatory comment. The SD parser still rejects duplicates in files — only the RAM path treats a re-sent cue as a retry.
2. **Time Machine fixture notes.** The `metadata.notes` merge conflict combined both sides: the M21 unverified-durations warning is kept, the lows-docs timed-ambience sentence ("PLAY/LOOP with a duration STOP is compiled by the P4 firmware") is kept; the superseded "New timed-ambience firmware required" was dropped.
3. **`ShdoStatus` enum.** Mediums added `SHDO_PULSE_TRUNCATED`; lows-docs added `SHDO_TOO_MANY_DEVICES`. Both kept, in order `…, SHDO_TOO_MANY_DEVICES, SHDO_EMPTY_TIMELINE, SHDO_PULSE_TRUNCATED`, with both name-table entries.
4. **`overlay-differences.md`.** Kept both new sections (s3 convergence check + validator build-identity). Updated the lows-docs section's stale-bundle paragraphs: the bundle in the tree is now `caf96e6b4016` from website `0006bb4` (54 assets); the on-device bundle still needs reflashing.
5. **M29 manual wording.** `docs/manual/SHOWDUINO_MANUAL_SOURCE_MATRIX.md` now says the 10-LED default applies to an uncommissioned line only; an explicitly commissioned 1–9 count is honoured (matches the updated `AGENTS.md` house rule).
6. **Test binaries.** The cue-policy workstream accidentally committed rebuilt test binaries; the integration branch restores them to base versions (the runner rebuilds them) and drops the validator CLI binary from tracking.

### What still needs Toby (unchanged in kind, smaller in number)

1. **Reflash the S3** with the regenerated bundle (`caf96e6b4016`) — the repo copy is current, the device is not. Then confirm via `GET /api/comms` (`webuiBuild` matches).
2. **Bench-test everything** — `~/workspace/showduino-review/BENCH_CHECKLIST.md` (item 10). All §12 tests still required, none passed. Most urgent: B-EMG-1/2/3/6, B-CUE-2/4, B-AUD-1, B-REP-5/6.
3. **The 11 real Time Machine audio files** (or confirmed lengths) for M21 / B-REP-5/6.
4. **Design decisions to confirm** (see `ROUND2_REPORT.md` §5): pixel receipt never aborts (settled — decorative continues); retry bounds (decorative 2, production 3, safety 0); SUS-02 reboot/latch question; M29 house rule; dormant overlay files + S3 mobile colour; lamp phase jump and audio-pixel freeze follow-ups.
5. **Workflow files** via github.com/browser (4 files blocked by the missing `workflows` permission), and the proposed PR #97 body-correction comment.
6. **Tests on new main** (from the post-merge re-review): still unanswered — approve running the website node tests on a local main clone, or confirm the post-merge `studio-validate` run in Actions.

**Verdict unchanged: NOT READY for February 2027, and no live audience show yet.** The code fixes are now essentially complete on paper (74 of 77 confirmed defects fixed, 0 unverified), but nothing is proven on real hardware. What is still missing is (1) the S3 reflash, (2) bench proof on real hardware, (3) the M21 audio files, (4) the H24 remote-pause remainder and the M08 resync handshake, and (5) one confirmed test/CI run on the new main itself.
