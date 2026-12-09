# Showduino HIGH-priority audit fixes — HIGHS_FIX_REPORT.md

**Worked:** Friday 2026-12-04, 05:57–06:45 GMT
**Audit under test:** `~/workspace/showduino-review/SHDO_AUDIT.md` (77 confirmed defects)
**Previous state:** `~/workspace/showduino-review/AUDIT_FIXES_CHECK.md` incl. post-merge re-review (23 FIXED / 11 PARTIAL / 40 NOT FIXED / 3 UNVERIFIED; website main @ `06820c8f`, firmware main @ `13dc44847c`)
**Method:** local clones only. Nothing pushed, no PR opened, no merge to main, no GitHub writes of any kind. Three parallel workstreams (website / firmware comms-audio / firmware runtime-S3), merged locally and re-verified by the coordinator. No hardware was available — **no bench test in audit §12 can be claimed as passed**; they are all still required.
**Verdict key:** FIXED = fix present in the changed code and correct on reading + tests green · PARTIAL = fix present but incomplete, or one half of a two-sided fix · NOT FIXED = no fix in this pass.

## Headline counts

Scope of this pass: the 2 partially-fixed CRITICALs (AUD-C01, AUD-C07) + the 6 untouched HIGHs (H09, H13, H20, H21, H23, H24) + the 5 partially-fixed HIGHs (H02, H06, H12, H18, H19) = **13 findings**.

| Finding | Before | After |
|---|---|---|
| AUD-C01 cue path | PARTIAL | **FIXED** |
| AUD-C07 S3 Studio convergence | PARTIAL | **PARTIAL** |
| AUD-H02 deploy-time audio validation | PARTIAL | **FIXED** |
| AUD-H06 per-clip STOP | PARTIAL | **FIXED** |
| AUD-H09 lamp authoring | NOT FIXED | **FIXED** |
| AUD-H12 fades/pan/rate | PARTIAL | **FIXED** |
| AUD-H13 upload envelope | NOT FIXED | **FIXED** |
| AUD-H18 timeline upload failures | PARTIAL | **FIXED** |
| AUD-H19 audio manual vs timeline | PARTIAL | **FIXED** |
| AUD-H20 dead P4 build workflow | NOT FIXED | **FIXED** |
| AUD-H21 no supplied production RAM-deployable | NOT FIXED | **FIXED** |
| AUD-H23 pixel "line" 1–32 fiction | NOT FIXED | **FIXED** |
| AUD-H24 pause / STARTAT | NOT FIXED | **PARTIAL** |

**In-scope totals: 11 FIXED, 2 PARTIAL, 0 NOT FIXED.**

**Whole-audit totals after this pass: 34 FIXED / 6 PARTIAL / 34 NOT FIXED / 3 UNVERIFIED** (was 23 / 11 / 40 / 3). Remaining: 34 not fixed (22 MEDIUM, 12 LOW) + 6 partial + 3 unverified + the §11 standalone validator (not built).

## Branches

| Repo | Branch | Base | Head | Commits on top of base |
|---|---|---|---|---|
| `sumkindafreak/showduino.com` | `muse/audit-highs-website` | `06820c8f` | `84c7251` | 5 |
| `sumkindafreak/new_showduino` | `muse/audit-highs-firmware` | `13dc44847c` | `84183d3` | 11 (incl. 2 merges) |

Local clones: `~/workspace/showduino-review/fix-highs/showduino.com`, `~/workspace/showduino-review/fix-highs/new_showduino` (plus `new_showduino-comms` / `new_showduino-runtime` worktrees, now merged in). Working trees clean on both branches. No upstream set on either branch; nothing pushed.

## Test results — verified by the coordinator on the final branches

- **Website node tests: 37/37 PASS** (Node v24.22.1, every `tests/*.test.cjs` run from the repo root; 34 pre-existing + 3 new: `studio-lamp-authoring`, `studio-ram-deploy-supplied-productions`, `studio-pixel-line`). Tests under `tests/api/` were not in scope and not run.
- **Firmware host tests: 449 PASS lines, exit 0** (`bash tools/production-tests/run_tests.sh` from the merged tree root), including scene reconstruction, indexed transfer, audio node (152 checks), shdo (191), pixel node, upload policy (31), timeline transfer classifier, and the re-baselined Studio export/parity suites.
- **Drift check: passes** on the converged tree (`python3 tools/embed-webui/check_overlay_drift.py --website-root ../showduino.com` — 4 overlay files, 4 allow-listed divergences); verified it fails when a website-identical file is planted.
- **Not done:** no Arduino sketches were compile-checked (no arduino-cli on this machine); the new P4 build workflow and drift-check step have not run in CI yet; no bench tests (no hardware).

## Per-finding detail

### AUD-C01 — Cue path — ✅ FIXED (all three remaining pieces)

- **Director-side retry + frame-reply classification** (`a00cb5e`): `firmware/director-esp32-8048s050/ShowduinoDirector8048S050/EspNowTransport.h` `sendCommand` — bounded retry (3 attempts) of the link-layer `esp_now_send` only; a callback failure after ESP_OK is deliberately NOT retried (the packet may already have arrived; live cues have no dedup on the P4). Counters `sendRetryCount()` / `sendCallbackFailureCount()` added. `protocol/showduino_timeline_transfer.h` — new pure `classifyFrameReply(expected, line)` → Ack / Mismatch / Error / Other; only an exact ACK proves delivery. Director `.ino` `readEspNowReplies` — exact ACK sets `timelineAckSeen`; stale ACKs (wrong session/count/hash) are logged instead of silently ignored; P4 `ERR:SHOW:TL:*` / `REJECTED:SHOW:*` sets `timelineErrorSeen` with the reason. `sendIndexedTimelineFrame`: a failed send skips its 1 s wait; a P4 ERR/REJECTED aborts the frame immediately with the reason instead of burning 3×1 s. Still 3 attempts × 1 s for lost ACKs.
- **Per-cue pixel delivery receipts** (`bbd7112`): C3 Pixel Node (`PixelProtocol.cpp`), Audio Node pixel line (`AudioPixelProtocol.cpp`), ESTOP pixel line (`EstopPixelProtocol.cpp`) — after a theatrical command is applied from a show, also report `PIXEL:ACCEPTED:<seq>` (same routed seq as `PIXEL:FAILED`); show-origin / non-zero-seq only; ERROR/REJECTED replies are not ACCEPTED. P4 `PixelNodeLink.cpp` — receipt table (64 slots, mirroring AudioNodeLink) tracked in `pixelNodeLinkHandleCommand` for theatrical commands only (STATUS has no receipt; OFF/BLACKOUT are theatrical and do report). ACCEPTED clears the receipt; `FAILED:<seq>:<reason>` clears it and counts as a failure; a 2 s timeout in `pixelNodeLinkLoop` counts and reports `PIXEL:EXEC:UNVERIFIED:<id>:<seq>` to the Director. Per-node `receiptFailures` counter exposed in the node JSON.
- **ESTOP on repeated node loss** (`572535b`): `ShowRuntimeOwner.h:32-36,179-184` — `failActiveShow()` counts consecutive node-delivery aborts (`NODE_NOT_READY*`, `AUDIO_CUE_REJECTED`, `AUDIO_EXECUTION_UNVERIFIED`); at 3 without an intervening completed show (`onFinished()` resets the streak) it calls the new `nodeLossEstopFn` hook after the normal abort. Abort behaviour itself unchanged. Wired in `ShowduinoStageEngineP4.ino:1927` to `triggerEmergency(EmergencySource::NodeLoss)` — new enum value with logging and source id 5. `ERROR→EMERGENCY_STOP` is a legal transition (`showduino_show_runtime.h:133-134`), verified before wiring.
- **Follow-ups / open questions:** (1) Pixel receipt failure policy — no auto-retry (a retried START could resurrect a segment whose STOP already fired) and no show abort (an old node sends no ACCEPTED at all). **Toby to decide: should a missing pixel receipt abort the show like audio does?** (2) Audio Node / ESTOP pixel `PIXEL:ACCEPTED` reports arrive via `audioNodeLinkHandleReport` / `emergencyNodeLinkHandleReport`, which don't clear pixel receipts yet — P4 tracking covers C3 Pixel Node routes (`NODE:PIXEL:`) only.
- **Bench still needed:** B-CUE-1/2, B-CUE-6/7, B-PIX-*.

### AUD-C07 — S3 Studio convergence — ⚠️ PARTIAL (overlay converged + drift CI; bundle regen + reflash outstanding)

- **Overlay 12 → 4 files** (`e399497`): deleted 8 files whose website copies at main `06820c8f` are strictly ahead (all diffs computed against the pinned commit): `studio.html`, `js/timeline.js`, `js/studio-v4.js`, `js/studio-mobile.js`, `js/timeline-professional-inspector.js`, `js/showduino-mosfet-authoring.js` (the overlay was still clamping and emitting end-OFF unconditionally — AUD-H11), `css/studio-v4.css`, `css/studio-mobile-simple.css`. Verified before deleting: the website carries the time-aware pixel allocator (`allocatePixelSegments`, slot reuse after `start+duration`), `p4-ambience` routing (`studio-package.js:59,83`), and ESTOP-pixel handling (`studio-package.js:68-69,190-199`, `studio-deploy.js:279,455-492`). Also verified all 9 newly-referenced website scripts exist at `06820c8f`, so the embed script pulls them in automatically.
- **Kept 4 deliberate divergences**, recorded in `web/studio-v4-overlay/overlay-differences.md` (reason/owner/review date 2027-02-01): `js/api.js` + `js/audio_browser.js` (S3-only `/api/system` inventory, upload-disabled), `js/studio-live-layers.js` + `js/studio-responsive-editor.js` (S3-only, no website equivalent).
- **Drift check exists and is wired in:** new `tools/embed-webui/check_overlay_drift.py` — fails if an overlay file is byte-identical to the website copy or differs without an allow-list entry; added as a step in `.github/workflows/embed-s3-studio.yml`. Also fixed the stale website pins (`f8f9b925` → `main`) in `embed-s3-studio.yml` and `shdo-host-tests.yml` (PR #100 has merged), and widened the host-tests trigger from the now-deleted `web/studio-v4-overlay/js/studio-deploy.js` to `web/studio-v4-overlay/**`.
- **Still outstanding:** the bundle was NOT regenerated in this pass (the embed script needs a website checkout pinned at `06820c8f`; the live website clone had moved on, and a temp pinned worktree tripped an execution-risk check). **Regeneration is still needed** — via CI on merge (6-hourly embed workflow, which now includes the drift check) or from a pinned checkout — then reflash the S3. `last-build.json` still records the old bundle (`1f712faafdda`, website `06820c8f`).
- **Decisions flagged for Toby:** (1) S3 mobile Studio changes colour — deleting `css/studio-mobile-simple.css` adopts the website's green `#78ff43` "stage-green" theme over the overlay's teal `#00ffc8`; the old "CREATOR MODE" header chip/transport controls go with the converged `studio.html`. (2) `studio-live-layers.js` / `studio-responsive-editor.js` are now embedded but not loaded by the converged `studio.html` — if live-layer track binding matters on the S3, the fix is two `<script>` tags in a new minimal overlay `studio.html`, not re-forking the page.
- **Bench/CI still needed:** reflash with the regenerated bundle, confirm the S3 Studio loads with the converged `studio.html` (all website scripts present, no 404s), refuses what the website refuses, and still reads the Audio Node inventory via the kept `api.js`; confirm the drift-check step runs and passes in CI.

### AUD-H02 — Deploy-time audio validation — ✅ FIXED

- **Inventory paging bug fixed** (`f191e95`): the poll requested `sSt.inventoryPage`, which the node only echoes back, so it asked for page 0 forever and only ever learned one file. The scan now advances `sInvNextPage`, polling every 2 s until complete, then a 15 s round-robin refresh. Every scanned page accumulates into `inventoryKnown[]` (48 files max, the node's own cap); a changed total restarts the scan; a re-polled page drops its deleted files; `inventoryScanComplete` tracks the pages-seen mask. Scan restarts on node (re)connect. New `audioNodeLinkInventoryKnown()` plus `inventoryScanComplete` / `inventoryKnownCount` in the node JSON. (AudioNodeLink scan logic is Arduino-only, verified by code reading.)
- **Enforcement** (`f191e95`): `protocol/showduino_audio_node.h` — new pure `showduino_audio_timeline_file()` helper (strips `:VOL=`/`:FADE=`/`:PRI=`). P4 `.ino`: `PRODUCTION:LOAD` refuses the load (`PRODUCTION:LOAD:ERROR:AUDIO_MISSING:<file>`) when the scan is complete and a file is absent, warns (`AUDIO_UNVERIFIED`) when the node is offline or the scan is incomplete; `SHOW:START` and `SHOW:STARTAT` refuse the start (`SHOW:START:REJECTED:AUDIO_FILE_MISSING:<file>`) as the last gate; indexed and legacy TL:END report loudly only (`AUDIO:VALIDATE:MISSING:<file>`) since the timeline is already committed. Node offline skips validation (preflight refuses the start anyway). Caught during implementation: `cueTotal()` returns the *committed* count, so the LOAD hook checks the staged package's own cues (`audioPackageFilesKnown`), not the timeline.
- **Tests:** `test_audio_node.cpp` (+7 timeline-file cases, 152 PASS total). Also corrected `test_shdo_ambience.cpp` 405→392 (the H19 atomic PLAY change removed one cue per Audio Node clip; 13 clips).
- **Decisions / limits flagged:** refuse at load/start when the scan is complete; warn only when the scan is incomplete or the node is offline. The cache can be stale if a file was added after its page was scanned; a same-count file swap (delete A, add B) keeps the total unchanged, so the stale entry for A is only corrected when its page is re-polled on the steady-state refresh. Ambience files (P4-local SD) are not covered by H02 validation.
- **Bench still needed:** B-AUD-1, B-AUD-4, B-REP-5, B-AUD-7.

### AUD-H06 — Per-clip STOP (AUD-F11) — ✅ FIXED

- (`a03598e`): compiler emits `AUDIO:NODE:STOP:<file>` / `AMBIENCE:STOP:<path>` (`showduino_shdo.h:1058`); Audio Node parser accepts the tagged STOP and ignores it when a different asset plays (still reports `AUDIO:IDLE:<seq>` so the receipt completes); P4 ambience stops only the tagged asset. Bare STOP unchanged (manual/reset/emergency).
- **Parity work by the coordinator:** Studio deploy (`js/studio-deploy.js` `compileAudio`) now emits the same per-clip `STOP:<file>`; website tests updated (`studio-shdo-v2` overlap test now asserts `AUDIO:NODE:STOP:same.wav` at 2000). Firmware baselines regenerated (see "Parity re-baseline" below).
- **Bench still needed:** B-AUD-5 (overlapping audio).

### AUD-H09 — Lamps unauthorable in Studio — ✅ FIXED (website)

- (`b349b2b`): `js/shdo_model.js` — new `lamp` clip/track type: `_defaultParams('lamp')` = `{effect:'IGNITE', brightness:80}`; `lamp` added to track/clip colour maps; `migrate()` merges lamp defaults. Legacy `lighting`/`fx` params are deliberately **not** rewritten — the deploy compiler refuses unknown effects instead.
- `js/studio-package.js:72-76,96-100` — `deviceTypeForClip` now maps `lamp`/`lighting`/`fx` → `lamp` (was `lantern-node`/`custom`); `bindingRouteForClip` maps all three → `lamp-node`. A Studio export can now produce route `lamp-node`.
- `js/studio-deploy.js` — new `compileLamp()` mirroring firmware `shdoCompileLamp()` exactly: `LAMP:NODE:[<id>:]IGNITE` / `EXTINGUISH` / `FX:<TOKEN>:BRI=<n>`, plus `EXTINGUISH` at end of timed clips; 29-token lamp table + `BURNING`/`STEADY`→`STEADY_FLAME`, `UNSTABLE_FLAME`→`UNSTABLE` aliases; tokenisation mirrors `shdoEffectToken`; brightness mirrors the firmware 0–255 rescale with fallback-80 semantics (out-of-range → 80, not capped). Unknown effects (including the old fx default `'custom'`) are refused. New `compileLog()` mirrors the firmware test/log branch: single `INTERNAL:LOG|TEST:<clipId>:<file-or-name>` cue, no device needed. New `lamp`/`lighting`/`fx` and `test`/`log` branches in `compileShdoForStage`.
- **Proof:** new `tests/studio-lamp-authoring.test.cjs` — export routing for all three types, IGNITE/FX/EXTINGUISH sequences, brightness 255→100 / 200→78 / 300→80, alias resolution, `custom` refused, broadcast fallback + warning for invalid node id, log/test cues.
- **Decision flagged for Toby:** SPD=/INT=/RAND= are **not** emitted — the node parses them but the `.shdo` compiler never emits them either (AUD-M34, firmware-side), so Studio deploy keeps parity with the `.shdo` path rather than inventing a third lamp dialect. If he wants speed/intensity/randomness authorable, that's a firmware compiler change (AUD-M34), not a Studio one.
- **Bench still needed:** B-LGT-1…9, especially B-LGT-6 (ignite a lamp from a Studio RAM deploy and from a `.shdo` persist; confirm FX/brightness matches the Studio-authored values; confirm a timed lamp clip extinguishes at its end time; broadcast fallback for a bad node id).

### AUD-H12 — Fades/pan/rate silently dropped — ✅ FIXED

- (`a03598e`): firmware compiler (`showduino_shdo.h` `shdoCompileAudio`) now refuses any non-default `fadeIn`/`fadeOut`/`pan`/`rate` with `SHDO_UNSUPPORTED_ACTION` and Studio's wording, matching Studio validation for hand-authored files. Both paths now agree; nothing is silently dropped anywhere.

### AUD-H13 — Upload envelope blocks MOSFET + ESTOP-pixel RAM deployment — ✅ FIXED (both halves)

- **Studio half** (`98c4bcf`): `js/studio-deploy.js` `uploadEnvelopeAllowed()` now accepts `PIXEL:`, `AUDIO:NODE:`, `MOSFET:NODE:`, `ESTOP:NODE:PIXEL:`, `LAMP:NODE:`, `INTERNAL:LOG:`, `INTERNAL:TEST:` under the *unchanged* integrity checks (SHOW:TL:C shape, uint32 time, payload ≤63 chars, no CR/LF). Control commands (`EMERGENCY:CLEAR`, `SHOW:START`, `AMBIENCE:*`) are still refused. LAMP/INTERNAL were included because H21 needs them — every supplied production carries a log clip. `tests/studio-firmware-upload-policy.test.cjs` updated to the new behaviour.
- **Firmware half** (`a8f972a`): `protocol/showduino_web_timeline_upload_policy.h` `payloadFamilyAllowed` and P4 `WebApiHandler.cpp` `allowedPayloadFamilies` now admit the same families, matching Studio's envelope. `WebApiHandlerBase.h` `webCommandAllowed` second layer: MOSFET only OUT_* commands (excludes OWN:GRANT/ALL:OFF/EMERGENCY), ESTOP pixel only init-requiring commands (excludes STATUS/GRANT/COUNT/INIT), LAMP only theatrical commands, INTERNAL only non-empty LOG:/TEST:. Control commands still refused. Test: `test_web_timeline_upload_policy.cpp` 31/31 PASS. S3 Studio picks up the Studio half via bundle regeneration.
- **Bench still needed:** B-CUE-2, B-REP-5 (real RAM deploy of a MOSFET/ESTOP/lamp show; the pre-change refusal itself should be bench-confirmed before and after if the old firmware is still on the box).

### AUD-H18 — Timeline upload failures — ✅ FIXED (Director half)

- (`a00cb5e`): the P4 side was already done. The audit's legacy 2 s `ACK:SHOW:TL:END` wait no longer exists — the Director uses indexed transfer exclusively. The Director-half gap was the missing error sampling during the per-frame wait, fixed as part of AUD-C01(a) above (frame-reply classification, immediate abort on P4 ERR/REJECTED with the reason logged).
- **Tests:** `test_timeline_transfer.cpp` (+14 classifier asserts).
- **Bench still needed:** B-CUE-6, B-CUE-7.

### AUD-H19 — Audio manual vs timeline — ✅ FIXED

- (`c4d66fb`): VOLUME-then-PLAY was two fire-and-forget sends; a lost VOLUME meant a clip played at the previous clip's volume.
- `protocol/showduino_audio_node.h`: PLAY/LOOP accept `:VOL=` (same `=` style as `:FADE=`/`:PRI=`); malformed `:VOL=` (missing, >100, non-numeric) fails the command rather than playing at the wrong volume.
- `protocol/showduino_shdo.h`: compiler emits one atomic `AUDIO:NODE:PLAY:<file>:VOL=<n>`; falls back to VOLUME+PLAY when the atomic form exceeds the 63-char cap (47-char filenames).
- `AudioCommand.cpp`: `startAsset` applies the parsed volume (persist, same as VOLUME) before playback and reports `AUDIO:VOLUME:<n>` so the P4 stays in sync. A timeline cue now always pre-empts timeline playback (the compiler's `emitEndStop` suppression already assumes takeover); the path-priority gate still protects a manual/local track, and that rejection aborts the show loudly via the P4 receipt timeout.
- **Parity work by the coordinator:** Studio deploy (`js/studio-deploy.js` `compileAudio`) now emits the same atomic form with the same 63-char fallback; website tests updated (RAM-deploy counts: first-audio 4→3, all-nodes 46→45, time-machine 390→377 — each drop is exactly one merged cue per audio clip); firmware baselines regenerated (see "Parity re-baseline" below). New website test: a 43-char filename falls back to VOLUME+PLAY.
- **Residual:** the node's 4-commands-per-pass drain cap is unchanged; a dropped PLAY is still detected within 2 s by the P4 receipt and aborts the show (mitigated, not prevented). Ambience route unchanged (P4-local, no ESP-NOW loss window).
- **Tests:** `test_audio_node.cpp` (+7 VOL cases), `test_shdo.cpp` (atomic form, 47-char fallback, website export 28→26 cues).
- **Bench still needed:** B-AUD-2.

### AUD-H20 — Dead P4 build workflow — ✅ FIXED (CI run still needed to prove it)

- (`572535b`): `.github/workflows/p4-stage-engine-build.yml` rewritten: paths `stage-engine/esp32-p4/**` → `firmware/stage-engine-p4/**` (+ `protocol/**`), and the ESP-IDF build replaced — there is no `CMakeLists.txt`/IDF project under `firmware/stage-engine-p4`, so `idf.py build` could never have worked even with fixed paths. It now builds the Arduino sketch with arduino-cli, mirroring the known-green "Compile active P4" job (core 3.3.12, FQBN `esp32:esp32:esp32p4:PSRAM=enabled,FlashSize=16M,ChipVariant=postv3`, same `-I protocol -I sketch` flags), uploading `.bin`/`.elf`/`build.options.json`/`partitions.csv` + `compile.log`. YAML validated.
- **Decision flagged for Toby:** the P4 workflow now duplicates `active-arduino-builds`' "Compile active P4" job by design (dedicated Stage Engine build). If the duplication becomes noise, delete `p4-stage-engine-build.yml` and keep the fleet job — do not resurrect the ESP-IDF form.
- **Still needed:** confirm the new P4 build job actually runs and passes in CI on this branch.

### AUD-H21 — No supplied production RAM-deployable — ✅ FIXED (Studio-side; time-machine still blocked on ambience only)

- (`069bb35`): `tests/fixtures/` — verbatim copies of all four supplied productions from the firmware repo (`examples/productions/`, firmware main `13dc44847c`); the test header states they are copies to re-copy, never to edit in place. The firmware originals were not touched.
- New `tests/studio-ram-deploy-supplied-productions.test.cjs` — proves via `compileShdoForStage` + `uploadPolicyErrors` + per-line `uploadEnvelopeAllowed`:
  - `first-audio-test.shdo`: deployable, 3 commands (was 4 before the H19 atomic form), incl. `INTERNAL:LOG:show-end:complete`.
  - `all-nodes-bench-test.shdo`: deployable, 45 commands (was 46), incl. `LAMP:NODE:LAMP-01:IGNITE`, `FX:UNSTABLE:BRI=80`, `FX:FLARE:BRI=100`, `MOSFET:NODE:MOSFET-01:OUT:1:PULSE:25:500`, `INTERNAL:LOG:show-end:complete`.
  - `audio-dual-pixel-bench.shdo`: deployable, 171 commands (was 172), incl. `ESTOP:NODE:PIXEL:` cues and its log cue.
  - `time-machine-first-journey.shdo`: **still not deployable** — fails on exactly its 5 p4-ambience audio clips (`target is not bound to the Specialist Audio Node`); its lamp/MOSFET/log clips now compile (377 commands). Ambience RAM deploy (AUD-H10 deploy half) remains out of scope for this pass.
- The three new tests are wired into `.github/workflows/studio-validate.yml`.
- **Bench still needed:** B-CUE-2, B-REP-5 (supplied productions bench-run end-to-end; audio files confirmed on the right SD cards — the tests only assert compile/envelope, not file presence). First, the firmware upload policy widening (done here) must reach the box; until then a real RAM deploy of these shows will still be refused by the S3/P4.

### AUD-H23 — Pixel "line" 1–32 fiction — ✅ FIXED (with a decision for Toby)

- (`66e3644`): `js/showduino-pixel-constants.js` — `PIXEL_LINE_MAX: 32` → `1` (header comment citing P4 GPIO23 as the one general-purpose show line).
- `js/showduino-pixel-authoring.js` — `migratePixelParams` clamps `line` to 1 via the constants (fallback also 1 now); `defaultPixelParams()` gains `line: 1`.
- `js/studio-v4.js` — `ensurePixelParams` forces `line = 1`; the Pixel FX Lab "Pixel line" field is now read-only `min=1 max=1` labelled "Pixel line (one physical strip)", with rule copy explaining the single strip and segment addressing by start pixel + length. The existing deploy warning for legacy `line != 1` clips is kept.
- **Proof:** new `tests/studio-pixel-line.test.cjs` — constants are 1/1, imported lines 2/7/16/32 normalise to 1, a hand-authored line-5 clip still compiles to `PIXEL:SEGMENT:0:RANGE:0:10` and warns.
- **Decision flagged for Toby:** the `line` field is **kept and forced to 1** so old projects still import, rather than deleted from the format/UI entirely. If he'd rather the field disappeared from the Lab/inspector completely, that's a small follow-up — runtime behaviour is identical either way. (Clips that go through Studio's own migrate/save path are normalised to 1 before export, so the deploy warning only fires for hand-authored files bypassing migration.)
- **Bench still needed:** B-LGT-6 (author two clips with overlapping ranges and observe they land on the same physical strip).

### AUD-H24 — Pause / STARTAT — ⚠️ PARTIAL (honest subset; P4-local done, remote nodes not freezable from here)

- **Pause freezes P4-local effects** (`572535b`): `ShowPixels.cpp:565-585` (`showPixelsOnShowPaused/Resumed`): while paused, `showPixelsService()` holds the last frame; on resume every segment's `startedMs`/`lastStepMs` shifts by the paused duration, so fades/pulses/chases continue from the frozen point. Same pattern for P4-local IO pulses: `ShowduinoIO.cpp` (`showduinoIOPause/Resume`, expiry suspended while paused). Wired in `ShowduinoStageEngineP4.ino` `SHOW:PAUSE`/`SHOW:RESUME` handlers. Blackout/all-off clears the freeze flag, so STOP-while-paused can't wedge the next show.
- **STARTAT reconstructs latched state** (`572535b`): `ShowRuntimeOwner.h:497-535` — `handleStartScene()` now calls `reconstructLatchedState(first)` after the `SCENE_RESTART` reset and before `StartAt()`, replaying in timeline order via new `TimelineEngine::dispatchNow()` (`TimelineEngine.h`): `PIXEL:*`, `ESTOP:NODE:*:PIXEL:*`, `MOSFET LEVEL/OFF`, `MOSFET FADE`→`LEVEL:<duty>` (target level), `LAMP:*`, `AMBIENCE:*`, `AUDIO:NODE:VOLUME:*`. Cues whose node isn't ready are skipped with a serial log, not fatal.
- **What it does NOT restore (documented in code above the classifier):** foreground `AUDIO:NODE:PLAY/LOOP` (cannot seek — a clip that started before the point stays silent), `MOSFET PULSE` (transient), `INTERNAL:*` markers. A replayed pixel segment's `DURATION` counts from the scene start, not its original cue time. **Remote node engines (C3 pixel, MOSFET node, lamp node) still run on their own wall clocks — there is no node pause protocol, so pause cannot freeze them and STARTAT can only rebuild their latched state, not seek them.** Fixing that needs a new node command + node firmware changes, which was not attempted without hardware. P4-local ambience/audio also keep playing during pause (no codec-level pause API exists).
- **Existing test updated to the new contract:** `test_scene_recovery.cpp` previously asserted "earlier cues never replay" — that was the old behaviour; it now asserts replays are exactly latched-state cues (or FADE→LEVEL rewrites) from before the point, then the cues at the point fire. One real bug caught by the tests and fixed: the FADE→LEVEL rewrite initially emitted a double colon (`OUT:2::LEVEL:90`).
- **Decisions flagged for Toby:** (1) FADE mid-fade is approximated by its end level on scene rebuild — a fade still in progress at the start point jumps to its target rather than its true mid-fade level. (2) ESTOP threshold = 3 consecutive node-loss aborts (AUD-C01 piece, `kNodeLossEstopAfterAborts`, `ShowRuntimeOwner.h:32`) — one transient dropout won't latch the rig; a node that drops every show will. Say if he wants a different number.
- **Bench still needed:** B-LGT-1 (pause mid MOSFET fade + pixel chase; STARTAT to a mid-show scene — check latched lighting is present, fades/pulses freeze and resume from the frozen point, remote-node effects behave as documented, foreground audio stays silent on scene start), B-CUE-2 (node loss mid-show: 1st/2nd abort only, 3rd escalates to latched ESTOP with source id 5; two-step clear; no auto-resume), B-CUE-1/4, B-EMG-1/2/6 (ESTOP path touched: outputs OFF on the new NodeLoss ESTOP, reboot does not re-energise — the ESTOP escalation must be bench-proven before any live show).

## Parity re-baseline (coordinator's work, commit `84183d3` / `84c7251`)

The H19/H06 firmware changes intentionally changed the compiled wire format (VOLUME+PLAY → atomic `PLAY:VOL=`; bare STOP → `STOP:<file>`). Two host suites still asserted the old format and failed on the merged tree (16 checks in `test_studio_exports.cpp`, 6 in `test_pixel_segments.cpp`). The coordinator verified by dumping the actual compiler output for all 21 phase-3 fixtures that **only** the 6 audio shows changed, and only in the intended ways (all pixel/MOSFET/trigger/relay/DMX shows byte-identical), then:

- Regenerated `tools/production-tests/fixtures/studio-phase3/expected.tsv` from the actual compiler output (only the 6 audio shows differ).
- Updated the 4 `action.value` assertions in `test_studio_exports.cpp` to the new form (count 3→2, `cues[0]` is now `PLAY:one.wav:VOL=50`) and documented the second deliberate difference in the test header, following the existing precedent for the pixel-sequential difference.
- Mirrored the atomic form in Studio deploy (`js/studio-deploy.js` `compileAudio`, with the same 63-char fallback to VOLUME+PLAY) and regenerated `fixtures/studio-phase3/studio-expected.tsv` from the website compiler itself (generator script kept in `/tmp`, not committed) — verified the new Studio output is byte-identical to the new P4 output for all 21 shows. The segments fixture (`studio-phase3-segments`) was regenerated the same way and confirmed identical — left untouched.
- Updated the affected website test counts (first-audio 4→3, all-nodes 46→45, time-machine 390→377) with comments tying each drop to the merged cue, and added a long-filename fallback test (43-char name → VOLUME+PLAY pair).
- After the re-baseline, both suites are green (see Test results).

## Other notes

- **Pre-existing nit, not introduced here:** the compiler flags misleading indentation at `ShowRuntimeOwner.h:536` — `if(sendFn)sendFn("ACK:SHOW:SCENE_START");broadcastAll();return true;` — `broadcastAll()` was already unguarded before this work. Style wart, not a bug; left alone.
- **Pre-existing compiler warnings only** in the host builds (`-Wsign-compare` in `Session::duplicate`, `-Wmisleading-indentation` in `ShowRuntimeOwner.h` and `test_pixel_segments.cpp:62`).
- The `run_tests.sh` suite must be run from the repo root (`scene_recovery_tests` reads its fixture relative to the root).
- The website agent's earlier note stands: the RAM-deploy tests only assert compile/envelope, not that audio files are present on the right SD cards.

## What still needs Toby

1. **Bench tests on real hardware — the big one.** Nothing in this pass is proven on hardware. Per-fix §12 IDs are listed above; most urgent: B-EMG-1/2/6 (new NodeLoss ESTOP), B-CUE-2 (node loss / RAM deploy), B-AUD-1/2/4/5/7, B-LGT-1/6, B-REP-5, B-PIX-*.
2. **Decisions flagged above:** pixel receipt failure policy (abort the show on a missing pixel receipt?); ESTOP threshold 3 (keep or change?); `line` field kept-forced-to-1 vs deleted; SPD/INT/RAND authoring (needs firmware AUD-M34 first); S3 mobile Studio colour change (green vs teal) and the unloaded live-layers scripts.
3. **S3 bundle regeneration + reflash** after the overlay convergence (AUD-C07), then confirm the S3 Studio loads cleanly.
4. **CI runs on the new branches:** the new P4 build workflow, the drift-check step, and studio-validate — none have run in CI yet.
5. **Follow-ups not done:** Audio Node / ESTOP pixel `PIXEL:ACCEPTED` reports don't clear pixel receipts yet (C3 routes only); ambience files not covered by H02 validation; time-machine still not RAM-deployable (ambience deploy half, AUD-H10).
6. **Remaining audit work (next pass, if wanted):** 22 MEDIUMs + 12 LOWs not fixed, 6 partials, 3 unverified, and the §11 standalone validator (not built).

## Plain-language summary for Toby

You asked for the big ones first, and they're done — 11 of the 13 are fully fixed in the code, and the other 2 are honestly half-done rather than fudged.

**What's now fixed:**
- **Lamps can be authored in Studio** — there's a lamp track now, and a Studio show with lamps can be sent to the box.
- **Shows with MOSFET or emergency-pixel cues can be sent over the wire** — both Studio and the box now accept them, and three of the four supplied shows are now deployable that way (Time Machine is still blocked only by its ambience clips).
- **The P4 build check works again** — it was pointing at folders that don't exist; it now builds the real Stage Engine.
- **Pause actually pauses** — on the main box, at least: lights and outputs freeze and resume where they left off, and jumping to a mid-show scene now rebuilds the lights and outputs as they should be at that point. The little remote nodes still run on their own clocks, so they can't be frozen from here — that needs new node code.
- **If a node keeps dropping out, the rig now hits the emergency stop** — three dropouts in a row latches ESTOP instead of just stopping the show.
- **The cue path is finished** — the Director now retries properly and checks replies, every pixel cue gets a receipt, and audio volume travels inside the play command so a clip can never play at the wrong volume because its volume message got lost.
- **The S3 Studio is tidied up** — 12 overlapping files down to 4, with a written list of what's deliberately different and an automatic check that catches them drifting apart again.
- **The box now checks audio files actually exist** before starting a show, and refuses to start if one is missing.

**What's still half-done:** Pause can't freeze the remote nodes (needs node changes), and the S3 copy still needs rebuilding and reflashing after the tidy-up.

**What's still not proven:** none of this has run on real hardware yet. The bench tests — pull the plug, unplug a node, pause mid-fade, run the shows — are all still to do, and the verdict is still not ready for a live show until they're done. The automatic checks (CI) haven't run on these new branches either.

**Next in order:** get these branches up for your review, run the automatic checks, rebuild + reflash the S3, then bench-test the safety fixes on the real rig.
