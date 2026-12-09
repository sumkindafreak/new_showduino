# Showduino audit reconciliation — 2026-12-07

**Reconciler:** audit-recovery subagent (coordinator session bff84f5f), 2026-12-07.
**Read-only except this file.** No merges, pushes, deletes, or repo changes.
**Sources read in full:** `SHDO_AUDIT.md` (77 items, audit baseline website `ccac988d` /
firmware `94080bb`, 2026-12-03), `AUDIT_FIXES_CHECK.md` (incl. post-merge re-review
and Round-2 addendum), `ROUND2_REPORT.md`, `HIGHS_FIX_REPORT.md`, `HANDOVER.md`,
`HANDOVER_INVENTORY.txt`, `BENCH_CHECKLIST.md`, `FIX_CLUSTER_PLAN.md`,
`BUG_REVIEW.md` (findings F01–F31 skimmed via headings + FIX_CLUSTER_PLAN summary),
`DIRECTOR_V11_REVIEW.md` (findings H1–H5 + M1–M8 skimmed via headings),
`round3/reports/` (ws-emergency, ws-h24, ws-m08, ws-studio, docs-audit,
github-integration-status, audio-inventory).

## 0. The single most important finding — the clone being checked is stale

`~/workspace/showduino-review/repo` is on `main` at **`94af311`** ("Regenerate S3 Studio
WebUI bundle"), a **2026-11-30 snapshot** (the BUG_REVIEW commit). It **predates** the
audit baseline (`94080bb`, 2026-12-02), the 2026-12-03 merges of PR #96 (firmware,
main `13dc44847c`) and PR #100 (website, main `06820c8f`), the HIGHs branches, the
Round 2 integration branches (`dd53caa` / `e132350`), and all Round 3 work.
**Nothing fixed after 2026-11-30 can be present in this clone, and it is not.**

Consequences, stated plainly:

- Every classification below is anchored to **`repo/` @ `94af311`** (firmware) and, for
  Studio-side items, to **`audit-repos/showduino.com` @ `ccac988d`** (the website audit
  baseline, the only website main clone in this workspace). A "recorded FIXED" status
  from the tracker therefore almost never confirms in this clone — that is expected,
  not a contradiction, but it means **this reconciliation does NOT verify the fixes
  themselves**. The fixes live on other branches (see §4).
- Spot cross-checks by plain file reading (no git, no test runs) confirm the key fix
  markers **do** exist on the later local branches: `fix-highs/new_showduino`
  (`muse/audit-highs-firmware` @ `84183d3`) contains `FRESH_GRANT`,
  `NODE_NOT_READY` (4 hits), `resetOutputs` (13 hits), `haveState` (3 hits) and the
  mandatory-safety check (`shdo.h:1434`); `round2/integration-firmware`
  (`dd53caa`) contains `protocol/showduino_cue_dedup.h`, the `SHDO_TOO_MANY_DEVICES` /
  `SHDO_PULSE_TRUNCATED` statuses and bundle `caf96e6b4016`; `round2/integration-website`
  (`e132350`) has `TIMELINE_MAX_CUES = 512`, `compileLamp`, and `tools/shdo-validator/`.
  Those branches were **not** re-verified item-by-item here — that is still open work
  for the coordinator.
- **No bench test has ever passed** (all reports agree; BENCH_CHECKLIST.md is entirely
  unticked). So even a fully code-fixed item can be at most FIXED—AWAITING HARDWARE
  VERIFICATION, never VERIFIED FIXED, until bench proof exists.

## 1. Method and classification rules (as tasked)

- Each of the 77 items was checked by `grep`/`sed` reading of the relevant source file(s)
  in `repo/` @ `94af311` (firmware) or `audit-repos/showduino.com` @ `ccac988d`
  (website Studio / productions fixtures where the item lives there). File:line
  evidence is given per row; "none found" means no source trace was found.
- **VERIFIED FIXED** — requires a recorded bench result or a passing test in the
  reports **for this code**. None qualifies (see §0).
- **FIXED—AWAITING HARDWARE VERIFICATION** — fix code present in the checked clone but
  untested on hardware. None qualifies: no fix code for any of the 77 is present in
  `repo/` @ `94af311` (see judgement note below).
- **PARTIALLY FIXED** — fix partly implemented in the checked clone. None qualifies:
  pre-existing fragments the audit already described as insufficient (e.g. the
  Director's lone `esp_now_register_send_cb`, the ambience command-shape check) do
  not count as a partial fix.
- **UNRESOLVED** — defect still present in the checked clone, or no source trace of a
  fix found. 76 items.
- **BLOCKED** — cannot proceed without something external. 1 item (AUD-M21, Toby's
  real Time Machine audio files).
- **SUPERSEDED** — the item no longer applies. 0 items. (Two *Round 2 decisions* were
  superseded by Round 3 — the "clear-then-resume a running show" recovery path, and
  the SUS-06 doc-only wording fix — but no audit item itself is superseded.)
- **Recorded status** column = the tracker status after Round 2
  (`AUDIT_FIXES_CHECK.md` Round-2 addendum + `ROUND2_REPORT.md`): **74 FIXED /
  2 PARTIAL (H24, M08) / 1 NOT FIXED (M21) / 0 UNVERIFIED**. The Dec-2026-03 check
  had been 23 FIXED / 11 PARTIAL / 40 NOT FIXED / 3 UNVERIFIED. Recorded statuses are
  **worker/coordinator claims on other branches, with host-test evidence only** —
  they are not bench proof.
- **Limits of this pass:** no `git log` / `git log -S` / test runs were executed —
  the runtime raised execution-risk checks on repo-content exec calls, so commit-level
  attribution below reuses SHAs already recorded in HANDOVER.md and the workstream
  reports instead of re-deriving them. No Arduino compile, no host test suite, and
  no bench test was run. `BUG_REVIEW.md` and `DIRECTOR_V11_REVIEW.md` were skimmed
  (headings + finding lists) rather than read line-by-line; they are prior reviews,
  not part of the 77. SUS-01–SUS-12 and DOC-01–DOC-14 are summarised in §5, not
  tabulated (they are not among the 77 confirmed defects).

## 2. Counts summary

### 2.1 Against the checked clone (`repo/` @ `94af311` + website @ `ccac988d`)

| Classification | CRITICAL (7) | HIGH (23) | MEDIUM (32) | LOW (15) | Total (77) |
|---|---:|---:|---:|---:|---:|
| VERIFIED FIXED | 0 | 0 | 0 | 0 | **0** |
| FIXED—AWAITING HARDWARE VERIFICATION | 0 | 0 | 0 | 0 | **0** |
| PARTIALLY FIXED | 0 | 0 | 0 | 0 | **0** |
| UNRESOLVED | 7 | 23 | 31 | 15 | **76** |
| BLOCKED | 0 | 0 | 1 (M21) | 0 | **1** |
| SUPERSEDED | 0 | 0 | 0 | 0 | **0** |

### 2.2 Recorded tracker status after Round 2 (for contrast — other branches, host tests only)

| Recorded status | CRITICAL | HIGH | MEDIUM | LOW | Total |
|---|---:|---:|---:|---:|---:|
| FIXED | 7 | 22 | 30 | 15 | **74** |
| PARTIAL | 0 | 1 (H24) | 1 (M08) | 0 | **2** |
| NOT FIXED | 0 | 0 | 1 (M21) | 0 | **1** |
| UNVERIFIED | 0 | 0 | 0 | 0 | **0** |

**Gap:** 74 items recorded FIXED could **not** be confirmed in `repo/` @ `94af311`
— the full list is §4. This is a clone-staleness gap, not evidence the fixes do not
exist: the spot checks in §0 confirm the headline fix markers exist on the HIGHs /
Round 2 branches. What is still missing is (a) item-by-item verification on the
current main / integration branches, (b) integration of Round 3, and (c) all bench
proof. Verdict remains **NOT READY for a live show**.

## 3. The 77-item reconciliation table

Sev: C=CRITICAL, H=HIGH, M=MEDIUM, L=LOW. "Recorded" = Round-2 tracker status.
Evidence paths are relative to `repo/` unless marked `WEB:` (= `audit-repos/showduino.com`).

### 3.1 CRITICAL (7)

| ID | Sev | Component | Recorded | Classification | Evidence in checked clone |
|---|---|---|---|---|---|
| AUD-C01 | C | Cue path end-to-end (Director→Comms→P4→nodes) | FIXED | UNRESOLVED | No indexed transfer, no ACK/retry/seq validation: no `SHOW:TL:B:`/`handleIndexedTimeline` in `firmware/stage-engine-p4/`; no `esp_now_register_send_cb` on Comms/P4 cue path (only Director `firmware/director-esp32-8048s050/ShowduinoDirector8048S050/EspNowTransport.h:51` and unrelated relay sketch). Recorded fix is PR #96 + HIGHs (indexed transfer, audio receipts, pixel receipts, 3-abort ESTOP) — not in this clone. |
| AUD-C02 | C | MOSFET node fail-safe | FIXED | UNRESOLVED | Defect present as audited: `firmware/mosfet-node-esp32/ShowduinoMosfetNode/src/MosfetOutputEngine.cpp:153-171` `mosfetOutputEnginePauseForControlLoss()` holds levels unchanged (PULSE/FADE→HOLD); `:173-186` `ResumeOnGrant()` re-applies persisted steady levels; `:84-87` `Begin()` loads persisted levels via `mosfetRecoveryLoad` and sets `sRestoreMask`. No `FRESH_GRANT`/`AllOff("CONTROL_LOST")` in this clone (present in fix-highs branch). |
| AUD-C03 | C | MOSFET `state:false` (firmware compiler) | FIXED | UNRESOLVED | No `state` field in `ShdoParams` (`protocol/showduino_shdo.h:279-318`); `shdoCompileMosfet()` reads duty/mode/timings only. No `haveState` in this clone (3 hits in fix-highs branch). |
| AUD-C04 | C | Studio validator (`validateShdo`) | FIXED | UNRESOLVED | WEB: `js/studio-package.js:396-414` `validateShdo()` checks schema/package/authority/safety/array fields only — **no clip-type check** (no `relay`/`trigger`/`dmx`/`video`/`prop` rejection). Recorded fix is PR #100 — not in website @ `ccac988d`. |
| AUD-C05 | C | `SHOW:START` node-presence gate (P4) | FIXED | UNRESOLVED | `firmware/stage-engine-p4/ShowduinoStageEngineP4/ShowduinoStageEngineP4.ino:814-831`: START gates only emergency (`:817`), maintenance (`:822`), `cueTotal()==0` (`:825-826`). No `preflight`/`showCueNodeReady`/`NODE_NOT_READY` anywhere in `firmware/stage-engine-p4/` (present in fix-highs branch). |
| AUD-C06 | C | Pixel segment allocation (website vs firmware) + limits test | FIXED | UNRESOLVED | Contradiction present: firmware `protocol/showduino_shdo.h:675-707` `shdoAllocatePixelSlot()` is time-aware (reuse when free, `DURATION:0` reset); WEB `js/showduino-pixel-authoring.js:739` `allocatePixelSegments()` is static per-device (duplicate authored segment = error, no reuse, no reset). Audit records `tests/studio-firmware-limits.test.cjs` failing on main (pixel-17 fixture at `tests/studio-firmware-limits.test.cjs:50`). |
| AUD-C07 | C | S3 Studio stale/diverged | FIXED | UNRESOLVED | `tools/embed-webui/last-build.json`: buildHash `8295d5a77cab`, buildUtc `2026-11-30T18:24:30Z`, authoring commit `850dea0`, 41 assets; `web/studio-v4-overlay/` has **16 files** (incl. `studio-deploy.js`, `studio-package.js`, `studio.html`); 0 hits for `studio-firmware-limits`/`studio-audio-check`/`showduino-pixel-constants` in `last-build.json`. Recorded Round-2 state: bundle `caf96e6b4016`, 4 overlay files — not in this clone. |

### 3.2 HIGH (23)

| ID | Sev | Component | Recorded | Classification | Evidence in checked clone |
|---|---|---|---|---|---|
| AUD-H01 | H | Deploy persist atomicity (P4 `ProductionStore`) | FIXED | UNRESOLVED | `firmware/stage-engine-p4/ShowduinoStageEngineP4/src/ProductionStore.cpp:354-385`: staging files written, then live `manifest.json`/`timeline.json` written directly via `writeText()` (truncates first), staging files deleted — no rename-into-place, no `.previous` backup. |
| AUD-H02 | H | Deploy-time audio file validation | FIXED | UNRESOLVED | `protocol/showduino_shdo.h:955-958` (`shdoCompileAudio`): only `!file[0] \|\| strstr(file,"..")` checked; no existence/extension/format/inventory check. Ambience branch only checks command shape (`showduinoAmbienceTimelineCommandAllowed`). |
| AUD-H03 | H | Interrupted cue delivery (link loss) | FIXED | UNRESOLVED | `ShowduinoStageEngineP4.ino:262-267` `serviceCommsLink()` only flips `sCommsLinkUp` after timeout; no queue/pause/replay/resync anywhere in `ShowRuntimeOwner.h` / `TimelineEngine.h`. |
| AUD-H04 | H | `SHOW:STOP` / completion stop remote nodes | FIXED | UNRESOLVED | STOP (`ShowduinoStageEngineP4.ino:892-908`) stops P4-local only: `stageAudioStopShow()`, `stageAmbienceStop()`, `showPixelsBlackout()`, `mosfetNodeLinkAllOff()`, `showduinoIOAllOff()` — no `AUDIO:NODE:STOP`, `LAMP:NODE:EXTINGUISH`, or remote pixel blackout (contrast STARTAT `:843-846`, which dispatches all three). `ShowRuntimeOwner.h:109-117` `onFinished()` only logs + sends `SHOW_FINISHED`. |
| AUD-H05 | H | Output reset on START / LOAD | FIXED | UNRESOLVED | `ShowRuntimeOwner.h:255-300` `handleRun()` has no `resetOutputs`/`AllOff` call (grep over the whole function: none). No reset on LOAD either; STARTAT is the only path that clears outputs. |
| AUD-H06 | H | Clip-end STOP global, not per-clip | FIXED | UNRESOLVED | `protocol/showduino_shdo.h:967` emits bare `AUDIO:NODE:STOP` at clip end (no filename/sequence); ambience likewise bare `AMBIENCE:STOP`. No `STOP:<file>` anywhere in this clone. |
| AUD-H07 | H | Safety block optional in firmware | FIXED | UNRESOLVED | `protocol/showduino_shdo.h:1337`: `if (seenSafety) { …fail(SHDO_SAFETY_WEAKENED)… }` — no `else`/mandatory check; a document with no `safety` block passes. (Fix-highs branch has `if (!seenSafety …)` at `:1434`.) |
| AUD-H08 | H | MP3: Studio refuses, firmware accepts; picker accepts unplayable formats | FIXED | UNRESOLVED | Firmware accepts MP3: `firmware/audio-node-esp32-a1s/ShowduinoAudioNode/src/AudioMp3Playback.cpp` (`AudioGeneratorMP3`). WEB: `js/studio-sounds.js:29` `AUDIO_EXT = /\.(wav\|wave\|mp3\|ogg\|oga\|flac\|m4a\|aac)$/i`, `:331` input accepts `.mp3,.ogg,.flac,.m4a,.aac`. MP3 playback on hardware remains UNVERIFIED (SUS-03); Toby's standing decision is WAV-only authoring until MP3 is physically verified. |
| AUD-H09 | H | Lamp authoring in Studio | FIXED | UNRESOLVED | WEB: `js/studio-package.js:72,96` maps `lighting`→`lantern-node` (no `lamp` case, no `lamp-node` route); no `compileLamp` / lamp branch in `js/studio-deploy.js`. Recorded fix is HIGHs (lamp track/clip type + `compileLamp`) — not in website @ `ccac988d`. |
| AUD-H10 | H | Ambience routing (website Studio) | FIXED | UNRESOLVED | WEB: `js/studio-package.js:59,83` maps every audio clip to route `audio-node` unconditionally; no `p4-ambience` routing. Firmware `shdoCompileAudio` p4-ambience branch exists (`showduino_shdo.h:922-948`). |
| AUD-H11 | H | MOSFET compile divergence (Studio vs firmware) | FIXED | UNRESOLVED | Divergences present in the checked code: firmware `shdoClampU32` returns the **fallback** (`showduino_shdo.h:346-349`: pulseMs>max→500, fade>max→0; speed 0→50 at `:762`); Studio JS uses capping clamp (audit D7, website `showduino-mosfet-authoring.js`). **Discrepancy found in this pass:** audit H11(a) says firmware emits *no* end cue for pulse, but at `94af311` `shdoCompileMosfet()` *does* emit a trailing `OUT:n:OFF` at `start+duration` for pulse (and hold) when `durationMs>0` (tail block after the mode branches); only fade-with-`fadeOut>0` returns early without it. Re-check H11(a) against `94080bb` before relying on it. Hold-with-`durationMs==0` emits no OFF in firmware, as audited. |
| AUD-H12 | H | Audio fades/pan/rate silently dropped | FIXED | UNRESOLVED | `ShdoParams` (`showduino_shdo.h:279-318`) has no audio `fadeIn`/`fadeOut`/`pan`/`rate` fields (only MOSFET `fadeInMs`/`fadeOutMs` at `:296-297`); `shdoCompileAudio` never reads them. |
| AUD-H13 | H | Upload policy blocks MOSFET + ESTOP-pixel RAM deploy | FIXED | UNRESOLVED | WEB: `js/studio-deploy.js:343-351` `uploadEnvelopeAllowed()` returns true only for `PIXEL:*` / `AUDIO:NODE:*` (+ BEGIN/END). Firmware policy mirror not re-checked in this pass; audit cites `protocol/showduino_web_timeline_upload_policy.h`. |
| AUD-H14 | H | Cue cap 2048 (Studio) vs 512 (firmware) | FIXED | UNRESOLVED | WEB: `js/studio-deploy.js:18` `TIMELINE_MAX_CUES = 2048`. Firmware: `SHOWDUINO_SHDO_MAX_CUES 512` (`showduino_shdo.h:31`). |
| AUD-H15 | H | `all-nodes-bench-test.shdo` has no `action` blocks | FIXED | UNRESOLVED | `examples/productions/all-nodes-bench-test.shdo`: **0** `"action"` occurrences, 9 `"params"` — Studio `compileAudio`/`compilePixel` read only `action.params`, so Studio miscompiles it (audit A2). |
| AUD-H16 | H | All-nodes lamp sequence mistimed | FIXED | UNRESOLVED | `examples/productions/all-nodes-bench-test.shdo`: IGNITE @15000, UNSTABLE @16000, FLARE @17000, EXTINGUISH @18000. Flame needs 220 ms strike + 1600 ms ignite (~16820 ms), so UNSTABLE @16000 is lost and FLARE @17000 marginal (audit A3, `showduino_carbide_lamp.h:472-484`). |
| AUD-H17 | H | Time Machine "scene recovery" does not exist | FIXED | UNRESOLVED | `examples/productions/time-machine-first-journey.shdo`: **11** clips matching `recovery` (grep count 11); `log` clips compile to `INTERNAL:LOG:` only (`showduino_shdo.h:1422-1433` per audit). Recovery metadata claim still present in the file. |
| AUD-H18 | H | Timeline upload failures (no retry/timeouts) | FIXED | UNRESOLVED | No retry in Studio deploy or `.shdo` persist path in the checked code; Director waits 2 s for `ACK:SHOW:TL:END` (`firmware/director-esp32-8048s050/ShowduinoDirector8048S050/ShowduinoDirector8048S050.ino:734-736`, count-only `toInt()`); P4 deploy session timeout exists (`ProductionDeploy.cpp:146-147,191-192,332`) with no client retry/abort. |
| AUD-H19 | H | Audio manual vs timeline divergence | FIXED | UNRESOLVED | Two-send fragility present: `shdoCompileAudio` emits separate `VOLUME` then `PLAY` (`showduino_shdo.h:960-965`); pre-emption gate present: `firmware/audio-node-esp32-a1s/ShowduinoAudioNode/src/AudioCommand.cpp:190` (`fromShow && !showduino_audio_can_preempt`). Which mechanism bit the bench remains UNVERIFIED (needs hardware). |
| AUD-H20 | H | Dead P4 build workflow | FIXED | UNRESOLVED | `.github/workflows/p4-stage-engine-build.yml:6,10,21`: paths `stage-engine/esp32-p4/**`, working-directory `stage-engine/esp32-p4` — tree has `firmware/stage-engine-p4/**`, no top-level `stage-engine/`. **Delivery note:** the fix exists in the HIGHs branch but lives entirely in this blocked workflow file (GitHub App lacks `workflows` permission, 403); it is NOT in firmware PR #97 as pushed — PR #97 body now carries the Round 3 correction (verified live 2026-12-04). |
| AUD-H21 | H | No supplied production is RAM-deployable | FIXED | UNRESOLVED | Follows from H09/H13/H15 + log clips: `first-audio-test.shdo` has a `log` clip (`:102`); `all-nodes` has lamp + MOSFET + log; `audio-dual` has ESTOP-pixel + log; Time Machine has lamp + log + ambience. None can pass `compileShdoForStage()` + `uploadEnvelopeAllowed()` in the checked code. |
| AUD-H23 | H | Pixel "line" 1–32 is a Studio-only fiction | FIXED | UNRESOLVED | WEB: `js/showduino-pixel-constants.js:14` `PIXEL_LINE_MAX: 32`; `js/showduino-pixel-authoring.js:826` clamps line to 32. Neither compiler reads `line` (no `line` handling in `shdoParseParams`/`shdoCompilePixel`); firmware has one physical line, P4 GPIO23. |
| AUD-H24 | H | Pause does not pause effects; STARTAT never reconstructs state | PARTIAL | UNRESOLVED | `ShowRuntimeOwner.h:327-366` `handlePause`/`handleResume` freeze only cue dispatch. Pixel/MOSFET engines run on wall-clock `millis()` (`firmware/shared-pixel/ShowduinoPixelEngine.cpp:523,744,851` `startedMs = millis()`; render uses `now - seg.startedMs`). STARTAT comment in `.ino:843`: "Clear present outputs; never execute old timeline cues to reconstruct a scene." Recorded: PARTIAL after Round 2; Round 3 WS2 claims FIXED in code on branch `299d007` (not in this clone, not bench-proven). |

### 3.3 MEDIUM (32)

| ID | Sev | Component | Recorded | Classification | Evidence in checked clone |
|---|---|---|---|---|---|
| AUD-M01 | M | Volume >100 silently becomes 100 | FIXED | UNRESOLVED | `shdoClampU32` returns fallback, not the bound (`showduino_shdo.h:346-349`); audio volume clamp fallback 100 (`:958-960`). Recorded Round-2 fix refuses volume >100 — not in this clone. |
| AUD-M02 | M | Ambience subdirectories rejected, kill whole deploy | FIXED | UNRESOLVED | `protocol/showduino_ambience_command.h:22-26`: filename charset loop allows only `[A-Za-z0-9_\-.\ ]` — `/` excluded, so any subdirectory path fails `showduinoAmbienceTimelineCommandAllowed()` → `SHDO_UNSUPPORTED_ACTION`; one bad clip fails the whole production. |
| AUD-M03 | M | `/audio/play` existence on S3 UNVERIFIED | FIXED | UNRESOLVED | No `/audio/play` or `/audio/list` route found in firmware (`grep` over `firmware/` + `web/`); only hit is a mock short-circuit in WEB overlay `web/studio-v4-overlay/js/api.js:64` (`/audio/list` → empty list). Evidence not found in firmware source. |
| AUD-M04 | M | RAM vs SD validation strictness differs | FIXED | UNRESOLVED | P4 `TimelineEngine.h:43-52` `AddMemoryCue()`: checks only `memLoadActive`, non-empty command, capacity — no duplicate check, no type/prefix check. SD path (`ProductionFormat.cpp:452-540` per audit) rejects duplicate cue IDs and validates types. |
| AUD-M05 | M | `SHOW:TL:BEGIN` not rejected while running | FIXED | UNRESOLVED | `ShowRuntimeOwner.h:167-170` `handleTlBegin()` sets `tlLoadOpen = true` unconditionally — no RUNNING/PAUSED/EMERGENCY check. |
| AUD-M06 | M | `snprintf` return unchecked in `AudioNodeLink.route()` | FIXED | UNRESOLVED | `firmware/stage-engine-p4/ShowduinoStageEngineP4/src/nodes/AudioNodeLink.cpp:207-210` `route()`: `snprintf(line,180,…)` return value unused; `stageCommsSendLine(line)` called unconditionally. |
| AUD-M07 | M | Stale outputs cross production boundaries | FIXED | UNRESOLVED | No output reset on `PRODUCTION:LOAD` in the checked code (follows H05; `handleRun`/`handleLoadName` have no reset call). |
| AUD-M08 | M | No state snapshot / resync on node reconnect | PARTIAL | UNRESOLVED | No `RECONCILE`/snapshot code anywhere in `repo/` (`grep` over `firmware/stage-engine-p4/src/nodes/` + `protocol/`: none). On `ANNOUNCE` the P4 re-grants ownership and requests inventory page 0 only (`AudioNodeLink.cpp:266`). Recorded: PARTIAL after Round 2 (STATUS poll + loud warning); Round 3 WS3 claims host-fixed on branch `ef1cbf2` (not in this clone; node-side replies uncompiled, no bench). |
| AUD-M09 | M | Stale/duplicate cues contaminate later performances | FIXED | UNRESOLVED | Follows M04/M05: RAM load accepts duplicates silently (`AddMemoryCue`, no dedup); a failed/partial RAM upload leaves the previous timeline active and startable. |
| AUD-M10 | M | Firmware more lenient than Studio in both directions | FIXED | UNRESOLVED | Follows H07 (absent safety/package accepted) + ignored `nodeAddressing`/`compatibility`/`tracks`/`scenes`/`markers`/`assets`/`config` in `shdoCompile()`; WEB `validateShdo()` never checks `project.id` charset (no `shdoIdOk` reference in `js/studio-package.js`). |
| AUD-M11 | M | Pixel effects: firmware accepts any token, Studio rejects unknown | FIXED | UNRESOLVED | `shdoEffectToken()` (`showduino_shdo.h:381-397`) canonicalises any token (unknown → passed through, empty → `SOLID`); no allow-list. Node-side behaviour for unknown tokens UNVERIFIED at audit baseline (SUS-07). |
| AUD-M12 | M | Pixel parameter defaults differ (firmware vs Studio) | FIXED | UNRESOLVED | Firmware defaults: intensity 100, randomness 0 (`showduino_shdo.h:762-763`); WEB model defaults: intensity 80, randomness 70 (`js/shdo_model.js:139-140`). |
| AUD-M13 | M | `clip.command` raw-command path is firmware-only | FIXED | UNRESOLVED | Firmware accepts raw commands (`showduino_shdo.h:1364-1370`: `PIXEL:`/`AUDIO:NODE:`/`AMBIENCE:`/`LAMP:`/`MOSFET:NODE:`/`INTERNAL:`); Studio never emits `clip.command` and its deploy ignores it. |
| AUD-M14 | M | Studio test bound wrong (`<=100` vs real 63) | FIXED | UNRESOLVED | WEB: `tests/studio-shdo-v2.test.cjs:91` asserts `cmd.length <= 100`; firmware limit is 63 (`SHOWDUINO_SHDO_CMD_MAX 64` incl. NUL). |
| AUD-M15 | M | `line`/`groupSize`/`markerOffset`/`segmentMode` have no runtime effect | FIXED | UNRESOLVED | No `line`/`groupSize`/`markerOffset` handling in `shdoParseParams`/`shdoCompilePixel` (grep for `"line"` in `showduino_shdo.h`: none); WEB authors them (`js/studio-v4.js:87` etc.). Follows H23. |
| AUD-M16 | M | `project.version "2.0.0"` becomes firmware revision 2 | FIXED | UNRESOLVED | `protocol/showduino_shdo.h:1164`: `revision = (uint32_t)strtoul(ver, nullptr, 10)` — `"2.0.0"` → 2. |
| AUD-M17 | M | S3 Studio lacks P4 limits and audio checks | FIXED | UNRESOLVED | Bundle `last-build.json` (build `8295d5a77cab`, website `850dea0`) contains none of `studio-firmware-limits.js`, `studio-audio-check.js`, `showduino-pixel-constants.js` (0 hits). |
| AUD-M18 | M | No track numbers; filename ≤47 chars (63-char cap) | FIXED | UNRESOLVED | No track concept in firmware; audio addressed by filename only; 63-char command cap (`showduino_shdo.h:420-427` `SHDO_COMMAND_TOO_LONG`). |
| AUD-M19 | M | Audio-dual estop clip names contradict colours | FIXED | UNRESOLVED | `examples/productions/audio-dual-pixel-bench.shdo:185,279,373`: clips named "Red estop-pixels" / "Green estop-pixels" / "Blue estop-pixels". Colour params not re-verified numerically in this pass; audit A6 records params Blue/Red/Green respectively (names wrong). Inert `reverse:true` on SOLID/RAINBOW/BREATHE clips per audit — not re-verified. |
| AUD-M20 | M | Audio-dual `.txt` deploy instruction misleading | FIXED | UNRESOLVED | `examples/productions/audio-dual-pixel-bench.txt` exists in `repo/`; audit A7 records it instructs "normal Studio production import/deploy workflow" (RAM deploy refused for ESTOP cues, H13/H21). Instruction text not re-read verbatim in this pass. |
| AUD-M21 | M | Time Machine audio `durationMs` unverified vs real file lengths | NOT FIXED | **BLOCKED** | 13 audio cues (11 distinct files, e.g. `dinosaur.wav` 21.5 s window); none of the 11 files is in the repo (confirmed by `round3/reports/audio-inventory.md`, which measures only `test.wav` 4.000 s and `bench_sync.wav` 4.000 s from repo copies). **Blocked on Toby supplying the 11 real files or measured lengths. Nothing fabricated.** |
| AUD-M22 | M | Parity fixture undeployable as a production | FIXED | UNRESOLVED | WEB: `tests/fixtures/shdo-parity-canonical.shdo:26` has `devices: []` and its audio clip has no `targetDeviceId` → `SHDO_MISSING_DEVICE` (`showduino_shdo.h:922-927`). Audit: do not "fix" without updating the parity regenerator/test. |
| AUD-M23 | M | Time Machine has no scenes / no `sceneId`/`cueId` | FIXED | UNRESOLVED | `examples/productions/time-machine-first-journey.shdo:2247`: `"scenes": []`; **0** clips with `"sceneId"`, 0 with `"cueId"`. |
| AUD-M24 | M | Studio e-stop test covers routing only | FIXED | UNRESOLVED | WEB: `tests/studio-estop-node-pixels.test.cjs` exists; audit records it covers routing only, not safety behaviour. Test contents not re-read in this pass. |
| AUD-M27 | M | Speed range mismatch (inspectors 1–1000, firmware 1–100) | FIXED | UNRESOLVED | WEB: `js/studio-v4.js:87` clamps speed 1–1000 (default 50). Firmware: `firmware/shared-pixel/ShowduinoPixelEngine.cpp:94` `speed = constrain(speed, 1, 100)`; out-of-range SPEED → `PIXEL:ERROR:PARAMETER` (`:813-814`). |
| AUD-M28 | M | Range validation gap when binding region undeclared/offline | FIXED | UNRESOLVED | `protocol/showduino_shdo.h:750`: range error only when `device->pixelCount > 0 && localStart + pixCount > device->pixelCount` — undeclared region (`pixelCount` 0) or missing/offline output skips the check. |
| AUD-M29 | M | `PIXEL:COUNT:1–9` silently becomes 10 | FIXED | UNRESOLVED | `protocol/showduino_pixel_defaults.h:6-9` `showduino_pixel_boot_count()`: stored < 10 (or 0/invalid) → 10 (`SHOWDUINO_PIXEL_DEFAULT_COUNT`). |
| AUD-M30 | M | MOSFET `pulseMs` longer than clip duration silently truncated | FIXED | UNRESOLVED | `shdoCompileMosfet()` emits trailing `OUT:n:OFF` at `start+duration` (tail block, see H11) — a 60 s `pulseMs` on a 5 s clip is cut to 5 s with no warning. Recorded Round-2 fix refuses over-long pulses — not in this clone. |
| AUD-M31 | M | `FADE_IN`/`FADE_OUT` conflate fade time with cue duration | FIXED | UNRESOLVED | `firmware/shared-pixel/ShowduinoPixelEngine.cpp:131,138` `FadeIn`/`FadeOut` cases use `seg.durationMs` as the fade duration (audit §5.9); no independent fade-time parameter in the checked code. |
| AUD-M32 | M | Concurrent effects on same target resolve silently, last-wins | FIXED | UNRESOLVED | `protocol/showduino_pixel_node.h:429`: "Overlap is allowed. Later slot IDs win. No reject." No conflict detection in Studio allocator or firmware. |
| AUD-M33 | M | Pixel global brightness persistent, invisible in Studio | FIXED | UNRESOLVED | `firmware/shared-pixel/ShowduinoPixelEngine.cpp:15` `sGlobalBrightness = 255`, applied via `setPixelScaled` (`:46-48`); persisted (audit cites NVS key `bri` — not re-verified in this pass). Studio authors only per-segment brightness. |
| AUD-M34 | M | Lamp `SPD=`/`INT=`/`RAND=` never emitted by `.shdo` compiler | FIXED | UNRESOLVED | Node parses them (`protocol/showduino_lamp_node.h:420,428,436` `SPD=`/`INT=`/`RAND=`); compiler emits only `FX:<token>:BRI=<n>` (`showduino_shdo.h:1017`). |

### 3.4 LOW (15)

| ID | Sev | Component | Recorded | Classification | Evidence in checked clone |
|---|---|---|---|---|---|
| AUD-L01 | L | TL/LOAD success replies certify cue *count*, never content | FIXED | UNRESOLVED | Director compares counts only: `ShowduinoDirector8048S050.ino:734-736` parses `ACK:SHOW:TL:END:<n>` via `toInt()`; no content hash in the checked code. Recorded Round-2 fix adds FNV-1a fingerprint — not in this clone. |
| AUD-L02 | L | `>32 devices` fails with mislabeled `SHDO_TOO_MANY_CUES` | FIXED | UNRESOLVED | `protocol/showduino_shdo.h:1277`: `return fail(SHDO_TOO_MANY_CUES, "too many devices")`. |
| AUD-L03 | L | Pixel slot allocation silently falls back to device index 0 | FIXED | UNRESOLVED | `protocol/showduino_shdo.h:1395-1405` (pixel dispatch): `if (di >= deviceCount) di = 0;` before `shdoAllocatePixelSlot(&pixelOutputs[di], …)`; `MISSING_DEVICE` only surfaces later from `shdoCompilePixel`. |
| AUD-L04 | L | Lamp invalid `nodeId` silently degrades to broadcast | FIXED | UNRESOLVED | `protocol/showduino_shdo.h:988-990` (`shdoCompileLamp`): invalid nodeId → bare `LAMP:NODE:` broadcast prefix instead of error. |
| AUD-L05 | L | Studio import accepts up to 5 MB vs P4 limit 48 KB | FIXED | UNRESOLVED | WEB: `js/studio-projects.js:117` `IMPORT_MAX_BYTES = 5 * 1048576`; P4 limit 48 KiB (`protocol/showduino_deploy.h:26` `SHOWDUINO_SHDO_MAX_BYTES (48u * 1024u)` — confirmed present in this clone). |
| AUD-L06 | L | JSON escape handling drops/space-converts control chars; `\uXXXX` rejected | FIXED | UNRESOLVED | Audit §3.2 (verified against `ShdoJson` at `94080bb`); not re-traced line-by-line in `repo/` @ `94af311` in this pass — recorded here as UNRESOLVED per the audit's code trace, with that caveat. |
| AUD-L07 | L | `shdoCompile` requires C++ despite `extern "C"` guard | FIXED | UNRESOLVED | `protocol/showduino_shdo.h:1464-1472`: `#else` branch returns `fail(SHDO_INVALID_JSON, "SHDO compiler requires C++")`. |
| AUD-L08 | L | Filename not file checked; ambience VOLUME even with no volume set; STOP only if `durationMs>0` | FIXED | UNRESOLVED | `shdoCompileAudio` emits `AMBIENCE:VOLUME:` / `AUDIO:NODE:VOLUME:` unconditionally at clip start, and `STOP` only `if (clip.durationMs > 0)` (`showduino_shdo.h:942-973`). |
| AUD-L09 | L | Stale metadata notes | FIXED | UNRESOLVED | Time Machine notes still say "New timed-ambience firmware required." (verified in `examples/productions/time-machine-first-journey.shdo`); all-nodes notes still say "runtime format v1 does not accept ESTOP cue type" (verified in `examples/productions/all-nodes-bench-test.shdo`). Both wrong at this commit (ambience branch exists; ESTOP route accepted). |
| AUD-L10 | L | Time Machine `recovery-lamp-fx` clips silently change brightness | FIXED | UNRESOLVED | Recovery clips present (11, see H17); audit A12 records UNSTABLE bri 70 at 102500/158500 vs scene cues' 65/55. Brightness values not re-verified numerically in this pass. |
| AUD-L11 | L | All Time Machine pixel clips carry both `count: 10` and `length: 10` | FIXED | UNRESOLVED | `examples/productions/time-machine-first-journey.shdo`: 24 clips with `"count": 10` and 24 with `"length": 10`. Firmware prefers `count`, Studio prefers `length` — equal here, harmless until one is edited. |
| AUD-L12 | L | `CUES_PER_CLIP` says mosfet 3; real max is 2 | FIXED | UNRESOLVED | WEB: `js/studio-firmware-limits.js:44` `CUES_PER_CLIP = { pixel: 12, audio: 3, mosfet: 3, lamp: 2 }`; firmware mosfet max is 2 (command + OFF, or 2 fade commands). |
| AUD-L13 | L | Invalid `secondary` colour silently falls back to `#101820` | FIXED | UNRESOLVED | Firmware fallback 16,24,32 in `shdoCompilePixel` (`showduino_shdo.h`, `r2/g2/b2` defaults); WEB `js/studio-deploy.js:71` `hexRgb(value, fallback = [16, 24, 32])`. |
| AUD-L14 | L | Expired pixel segments still count as "active" in status | FIXED | UNRESOLVED | `firmware/shared-pixel/ShowduinoPixelEngine.cpp:563-569` `pixelEngineActiveSegments()` counts `configured && count`, not `active` — DURATION-expired segments still report active. |
| AUD-L15 | L | `PIXEL:SOLID` overwrites segment 0 wholesale | FIXED | UNRESOLVED | `firmware/shared-pixel/ShowduinoPixelEngine.cpp:127` `case ShowduinoPixelFx::Solid` and `:735,745` `PIXEL:SOLID` handler replace segment 0 (audit §5.9; handler body not re-read line-by-line in this pass). Studio never emits `PIXEL:SOLID`. |

## 4. Items recorded FIXED but NOT confirmed in source (the gap list)

All 74 items recorded FIXED after Round 2 fall in this list **for the checked clone**
(`repo/` @ `94af311` + website @ `ccac988d`). Grouped so the coordinator can target
verification on the real branches:

- **CRITICAL (7):** C01, C02, C03, C04, C05, C06, C07.
- **HIGH (22):** H01, H02, H03, H04, H05, H06, H07, H08, H09, H10, H11, H12, H13, H14,
  H15, H16, H17, H18, H19, H20, H21, H23.
  (H24 is recorded PARTIAL, not FIXED; H20's fix is additionally **blocked from its
  PR** by the missing `workflows` permission — see §6.)
- **MEDIUM (30):** M01, M02, M03, M04, M05, M06, M07, M09, M10, M11, M12, M13, M14,
  M15, M16, M17, M18, M19, M20, M22, M23, M24, M27, M28, M29, M30, M31, M32, M33, M34.
  (M08 is recorded PARTIAL; M21 is recorded NOT FIXED.)
- **LOW (15):** L01–L15 (all).
- **Headline fix markers confirmed present on later local branches by spot check only
  (§0):** C02 (`FRESH_GRANT`), C05 (`NODE_NOT_READY`), H04/H05 (`resetOutputs`),
  C03 (`haveState`), H07 (mandatory safety), H20 (workflow paths), H14 (cap 512),
  H09 (`compileLamp`), C07 (bundle `caf96e6b4016`), validator (`tools/shdo-validator/`).
  **Spot checks are not item-by-item verification** — the coordinator still needs to
  verify each of the 74 on the integration candidate, with tests re-run.

## 5. Suspected defects (§6) and documentation discrepancies (§7) — status note

Not part of the 77; recorded here so the reconciliation is complete.

- **SUS-01** (336-vs-346 cue discrepancy): still open. Audit mechanisms: different
  source files, duplicate delivery, pixel-clip expansion (+10). No bench log with
  Director `sent` / P4 ACK / SD hashes exists. This is a coordinator priority
  (emergency/safety, 336-vs-346, audio reliability).
- **SUS-02** (emergency behaviour largely unverified at audit): Round 2 ruled it out
  in code; Round 3 **decided and implemented** the open question in WS1 (latched
  emergency persists across P4 reboot; healthy loop does not auto-clear) — code on
  branch `cdd4c1a`, bench still required. The Round 2 "clear-then-resume a running
  show" rule is **superseded** by the Round 3 rule (RESUME refused after any
  emergency; new START required).
- **SUS-03** (MP3 loop gap): confirmed real, NOT FIXED (Round 2). MP3 decoder present
  in this clone (`AudioMp3Playback.cpp`, `AudioGeneratorMP3`).
- **SUS-04** (48 KB limit): **confirmed as fact in this clone** —
  `protocol/showduino_deploy.h:26` `#define SHOWDUINO_SHDO_MAX_BYTES (48u * 1024u)`.
  Not a defect.
- **SUS-05** (Audio Node silence/underrun semantics): ruled out per Round 2 (per
  tracker); not re-verified here.
- **SUS-06** (P4 GPIO25 NC vs momentary active-LOW): in this clone GPIO25 is
  momentary active-LOW (`BoardConfig.h:142-144,152-153`
  `SHOWDUINO_ESTOP_ASSERTED_LEVEL LOW`). Round 2 "ruled it out" by re-wording one
  doc line; Round 3 WS1 changed the code to a normally-closed loop (asserted level
  LOW→HIGH) on branch `cdd4c1a`. **Wiring consequence (WS1 report): if the installed
  GPIO25 wiring is actually a momentary NO button, it must be replaced with an NC
  loop before this firmware is flashed, or the rig sits in permanent emergency.
  Bench continuity test (B-EMG-6) is the gate. Pin unchanged (GPIO25).**
- **SUS-07** (node-side pixel effect rendering BREATHE/RAINBOW/CHASE/SOLID, unknown
  tokens): ruled out per Round 2 (per tracker); not re-verified here.
- **SUS-08** (WAV loop-restart gap): ruled out per Round 2 (per tracker); bench listen
  (B-AUD-3) still required.
- **SUS-09** (bench firmware vs GitHub commit): Round 2 FIXED in code (P4 `FW:` reply
  carries build stamp); no bench log exists yet.
- **SUS-10** (UART buffer limits): ruled out per Round 2 (per tracker); not re-verified.
- **SUS-11** (bundle staleness): resolved on the repo side by Round 2 regen
  (`caf96e6b4016`); device reflash still outstanding.
- **SUS-12** (C3 pixel frame cost at 512 px, Fire): confirmed mechanism, NOT FIXED;
  needs bench timing.
- **DOC-01–DOC-14:** Round 2 records 11 fixed, 2 already fixed, DOC-09 verified not a
  finding. Round 3 WS7 docs audit found **16 further contradictions/gaps (3 HIGH,
  8 MEDIUM, 5 LOW)** in `round3/reports/docs-audit.md` — findings only, no repo docs
  edited. Headline: D-10 (obsolete `Showduino_Manual.docx` describing relay/DMX and
  "Auto Resume Last Show"), D-07/D-13/D-16 (emergency-latch wording, now overtaken by
  WS1), D-01/D-12 (old 10-pixel floor wording), D-02 (MP3 described as planned),
  D-08 (ambience RAM-deploy doc stale after Round 2).

## 6. BLOCKED / SUPERSEDED items

- **BLOCKED (1): AUD-M21** — needs Toby's 11 real Time Machine Audio Node files
  (or confirmed lengths) plus `machine.wav` / `whales.wav`. Nothing fabricated;
  durations in `round3/reports/audio-inventory.md` are authored values only, except
  `test.wav` (4.000 s) and `bench_sync.wav` (4.000 s) measured from repo copies.
  Also blocks bench B-REP-5/B-REP-6.
- **Delivery-blocked (not an audit classification, flagged): AUD-H20 + C07 drift-check
  CI wiring** — the fixes exist in local branches but live entirely in the 4 workflow
  files the GitHub App cannot push (403, missing `workflows` permission). Ready copies
  + instructions are in `round3/manual-workflow-files/` (see §7). PR #97's body now
  carries the correction; PR #101's body likewise. Do not re-file the feature
  request (filed once, 2026-12-02).
- **SUPERSEDED (0 audit items).** Superseded *decisions* (not items): Round 2
  clear-then-resume recovery (→ Round 3 RESUME-refused rule); Round 2 SUS-06 doc
  re-wording (→ Round 3 NC-loop code change).

## 7. Round 3 inventory (`~/workspace/showduino-review/round3/`)

Full-repo copies per workstream (each `new_showduino/` / `showduino.com/` is a near-
complete tree, hence the sizes). No patches/branches were applied to `repo/`; nothing
was merged, pushed, or integrated. Claims below are the workstreams' own, **not
independently verified** (no test re-run, no bench).

| Dir | Contents (files / size) | Branch / head | Claims (workstream report) |
|---|---|---|---|
| `ws-emergency/` | 1,723 files / 109 MB (`new_showduino` only) | `muse/round3-emergency-firmware` @ `cdd4c1a` (base `dd53caa`) | WS1 COMPLETED (claimed): persistent NVS emergency latch across reboots/power cycles; healthy loop never auto-clears; clear needs healthy loop + two-stage Director confirmation; any emergency invalidates the performance; RESUME refused after emergency; new START required; emergency lighting independent of playback/audio files; GPIO25 resolved in code as NC loop. Host suite claimed **682 PASS** (599 + 53 new latch checks + 30 changed runtime expectations); new `protocol/showduino_emergency_latch.h`, `src/EmergencyLatchStore.{h,cpp}`, `tools/production-tests/test_emergency_latch.cpp` (53 checks); new doc `docs/emergency-latch-persistence.md`. Protocol tests: 2 pre-existing failures on base (stale pixel-default expectations). No bench. |
| `ws-h24/` | 1,704 files / 109 MB (`new_showduino` only) | `muse/round3-h24-firmware` @ `299d007` (1 commit, base `dd53caa`) | WS2 COMPLETED (claimed): H24 FIXED in code — audio-node pixel engine genuinely freezes on PAUSE; lamp flame phase continuous across pause/resume (C3 + S3); MOSFET fades use show clock; audio resumes from frozen position (code-verified only); no accumulated timing error; emergency overrides paused states. Host suite claimed **600 PASS**; new `tools/production-tests/test_pixel_engine_pause.cpp`, `tools/lamp-node-tests/test_lamp_pause.cpp`, `test_c3_lamp_pause.cpp`. Incidental fix: removed duplicate `pixelEngineEmergency()` definition in `firmware/shared-pixel/ShowduinoPixelEngine.cpp` that made the C3 Pixel Node sketch uncompilable on the Round-2 branch. No bench. |
| `ws-m08/` | 999 files / 55 MB (`new_showduino` only) | `muse/round3-m08-firmware` @ `ef1cbf2` (base `dd53caa`) | WS3 PARTIAL: handshake implemented + host-tested, **600 PASS claimed incl. new 167-check suite** (`tools/production-tests/test_node_reconcile.cpp`); new `protocol/showduino_node_reconcile.h` (~600 lines), P4 wiring in all four node links, node-side snapshot replies (`AudioCommand.cpp`, C3 pixel/lamp, S3 lamp, MOSFET protocols), spec `docs/node-reconciliation-protocol.md`. Node-side replies **uncompiled** (no Arduino toolchain); nothing bench-tested. Known limits: pixel resume last-command-only, MOSFET mid-fade reconnect stops the channel, pixel effect identity by segment count only. **Working-tree caveat (HANDOVER §4):** the `round2/integration-firmware` worktree checked out on this branch is DIRTY — the M08 reconcile files are deleted there and node links modified (partial integration/revert attempt). The committed branch is the safe reference. |
| `ws-policy/` | 2,549 files / 231 MB (`new_showduino` + `showduino.com`) | Firmware branch literally named `muse/round3-m08-firmware` @ `dd53caa` (**no new commits — naming leftover, NOT the M08 work**); website `muse/round3-policy-website` @ `e132350` (no new commits) | WS4 CANCELLED incomplete — no report. Partial uncommitted work only: modified `showduino.com/js/showduino-cue-policy.js` (present, 13,286 bytes, 2026-12-04 11:23). Scope not done: cue-policy consistency audit (emergency signage never decorative; author upgrades preserved), M30 re-check, SUS-03, SUS-12, Round 2 regressions. |
| `ws-studio/` | 2,549 files / 232 MB (`new_showduino` + `showduino.com`) | Website `muse/round3-studio-website` @ `0e707b4` (2 commits, base `e132350`); firmware `muse/round3-studio-firmware` @ `39186eb` (2 commits, base `dd53caa`) | WS6 COMPLETED (claimed): overlay converged 4→**1 file** (`js/audio_browser.js` only; `js/api.js` converged/deleted, dormant `studio-live-layers.js` + `studio-responsive-editor.js` removed after dependency check, dead teal `css/studio-mobile-v4.css` removed from embed script); green accent kept; pixel counts <10 honoured (new website test `studio-pixel-commissioned-count`); bundle regenerated **build `7b7a9c1e5512`** (52 total / 49 authoring assets, from website `041d20f`); website tests claimed **48/48 PASS**, firmware host suite 599 PASS. Time Machine: **new finding** — Studio Export-button file is 69,403 bytes, over the 48 KiB persist limit (cue-policy enrichment in `toShdo`); plain-compact file 45,920 bytes fits (both in `reports/`). First-audio-test window corrected 22,000→4,000 ms (measured `test.wav`). M21 still open. Device reflash still required. |
| `ws-validator/` | 2,512 files / 231 MB (`new_showduino` + `showduino.com`) | Firmware `muse/round3-validator-firmware` @ `dd53caa` (no new commits); website `muse/round3-validator-website` @ `e132350` (no new commits) | WS5 CANCELLED incomplete — no report. Partial uncommitted work only: new `showduino.com/js/studio-validator.js` + `tests/studio-validator-integration.test.cjs`, modified `js/studio-deploy.js`, `js/studio-package.js`, `js/studio-projects.js`, `studio.html`, several tests, `tools/shdo-validator/*`; validator **not** integrated into the six Studio paths. Also: modified (rebuilt) test binaries + untracked `shdo_compile_cli` in `new_showduino` (per HANDOVER §4). |
| `reports/` | 9 files / 210,874 bytes | — | `ws-emergency.md`, `ws-h24.md`, `ws-m08.md`, `ws-studio.md`, `docs-audit.md` (16 findings), `github-integration-status.md` (DRAFT), `audio-inventory.md` (DRAFT; 16 files, 16 missing incl. 11 M21), `time-machine-first-journey.compact.shdo` (45,920 B, fits), `time-machine-first-journey.studio-export.shdo` (69,403 B, over limit). No `ROUND3_REPORT.md`, no release candidate manifest, no February release gate. |
| `manual-workflow-files/` | 5 files / 36 KB | — | `INSTRUCTIONS.md` + the 4 blocked workflow files, byte-identical to the HIGHs branches: `showduino.com/.github/workflows/studio-validate.yml` (252 lines), `new_showduino/.github/workflows/p4-stage-engine-build.yml` (77 lines), `embed-s3-studio.yml` (112 lines), `shdo-host-tests.yml` (51 lines). For Toby to add via github.com (GitHub App 403). One Round 3 write attempt timed out at 180 s; file verified **not** landed. |

**Round 3 headline (from HANDOVER.md):** 5 of 7 workstreams worker-reported complete
(WS1, WS2, WS3 partial, WS6, WS7), WS4/WS5 cancelled, no integration, no final
deliverables, tracker and bench checklist NOT updated by Round 3. PRs #97 (firmware)
and #101 (website) remain open drafts, unmerged. S3 reflash outstanding (Round 2
bundle `caf96e6b4016`; Round 3 WS6 bundle `7b7a9c1e5512` — the device has neither).

## 8. Most important gaps (for the parent/coordinator)

1. **The checked clone is not the current system.** `repo/` @ `94af311` (2026-11-30)
   contains none of the Dec 3 merges, HIGHs, Round 2, or Round 3 work. The next
   verification pass must run against the real integration candidate (HIGHs PRs
   merged → Round 2 rebased → Round 3 integrated), not this clone. Until then, the
   74 recorded FIXED items rest on branch claims + host tests, not on a verified
   main.
2. **No bench proof anywhere.** All §12 bench tests (B-EMG, B-CUE, B-AUD, B-LGT,
   B-REP, B-S3) are unperformed. Safety-critical items (C02, C05, WS1 latch, GPIO25
   NC loop) are code-only. The GPIO25 polarity change is a **wiring change**: if the
   installed wiring is a momentary NO button, flashing WS1 firmware leaves the rig
   in permanent emergency (B-EMG-NC-2 gate).
3. **M21 is the only BLOCKED audit item** (Toby's 11 Time Machine files + 2 ambience
   files). Everything else is unblocked in principle but unverified in practice.
4. **H24 and M08 are the two recorded PARTIALs**, and Round 3 claims to close both
   in code (WS2 `299d007`, WS3 `ef1cbf2`) — but WS3's node-side replies are
   uncompiled, WS2's audio resume is code-verified only, and the M08 working tree
   is dirty (reconcile files deleted). Both need compile + bench proof, and the
   dirty worktree must be resolved explicitly before integration.
5. **WS4/WS5 never finished.** Cue-policy consistency (emergency signage never
   decorative; author upgrades preserved through compile/transport/dispatch), M30
   re-check, SUS-03/SUS-12, Round 2 regressions, and validator integration into all
   six Studio paths are all still open, with only partial uncommitted work in
   `round3/ws-policy/` and `round3/ws-validator/`.
6. **Two audit sub-claims did not reproduce and need re-checking:** (a) H11(a) —
   at `94af311` the firmware *does* emit a trailing MOSFET OFF for pulse clips with
   `durationMs>0`; (b) L06/L15/M19/M20/M24/L10 details were taken from the audit's
   code traces rather than re-traced line-by-line here (noted per row).
7. **Workflow/CI gap persists:** 4 workflow files blocked (403); PR #97's H20 fix
   and C07 drift-check wiring are not in the PR as pushed; CI has never run on the
   Round 2/3 integration branches; the website-tests-on-new-main check is still
   unanswered.
8. **New Round 3 finding to decide:** Time Machine's Studio Export-button file
   (69,403 B) exceeds the 48 KiB persist limit because of Round 2 cue-policy
   enrichment in `toShdo`; the plain-compact file (45,920 B) fits. Options in
   `round3/reports/ws-studio.md` (slim `toShdo` vs persist-via-compact/RAM-only).
9. **Verdict unchanged: NOT READY for February 2027 / no live audience show.**
   Code fixes are largely written on branches; what is missing is merging,
   integration, the S3 reflash, and bench proof on real hardware.

## 9. What this pass could not verify (explicit)

- No `git log` / `git log -S` / diff / test / build / Arduino compile was run (runtime
  execution-risk checks on repo-content exec calls; see §1). Commit SHAs for branches
  are taken from HANDOVER.md and the workstream reports, not re-derived.
- Fix presence on the HIGHs / Round 2 / Round 3 branches was spot-checked only
  (§0) — full item-by-item verification on those branches was out of scope for this
  pass and remains to be done by the coordinator.
- Website items were checked against `audit-repos/showduino.com` @ `ccac988d` (audit
  baseline), not against website main @ `06820c8f` or the Round 2 website branch
  (no local clone of post-merge website main was used except `postmerge-check/`,
  which was not re-read here).
- `BUG_REVIEW.md` / `DIRECTOR_V11_REVIEW.md` were skimmed, not read in full.
- No bench test, no hardware, no live GitHub/CI state was checked.
- The `round3/ws-*` workstream reports were read and inventoried, but their test
  claims (682 / 600 / 600 PASS, 48/48) were **not** re-run or independently verified.

*End of reconciliation. Method: read-only grep/sed/file reads; this file is the only
write. No repository was modified.*
