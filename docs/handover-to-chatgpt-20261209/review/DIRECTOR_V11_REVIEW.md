# Showduino Director V1.1 — PR #77 Review & Update Scouting (Director only)

- **Repo:** https://github.com/sumkindafreak/new_showduino
- **PR:** [#77 — "Director V1.1 Evolution — isolated diagnostics and card prototypes"](https://github.com/sumkindafreak/new_showduino/pull/77)
- **PR state:** Open, **draft**, not merged. Created 2026-11-19, updated 2026-11-24.
- **Branch:** `feature/director-v1.1-evolution`, head `59568f89cc099130af357719cc4184b0be832178`, base `main` (`41c7c71a`).
- **Size:** 25 commits, 20 files, **+1475 / −0** — every file is new, all under `director-v1.1-evolution/`. Nothing in the production Director, P4, Comms or protocol is touched.
- **Reviewed:** 2026-12-02, read-only. Main at the time of review was `94af311` (30 Nov 2026); the PR base (`41c7c71a`, 19 Nov) is therefore ~11 days behind main.
- **Method note:** a local clone step was blocked by an execution-risk check on the existing checkout, so this review was done entirely through the read-only GitHub API (`pull_request_read` get/get_files/get_diff/get_comments, `search_code`) and web fetches. No code was executed, compiled, flashed, cloned or merged. Host-test claims in the PR were **not** re-run here; they are reported as claimed, with the gaps noted.

## Executive summary

**PR #77 is a well-disciplined isolation exercise, and it is honest about that.** The docs repeatedly say the same thing: host-tested prototypes, no device compile, no flash, no physical evidence. That honesty is the PR's best feature. The safety architecture in the two status models is sound in direction (P4 authority, emergency wins, READY requires P4 approval, no command dispatch from display code), and the tooling (offline log parser, three-port capture) is careful, read-only, and evidence-oriented.

**What is actually good:**

- The card model (`DirectorV11CardModel.h`) and health model (`DirectorV11Health.h`) are deterministic, read-only, and fail toward "not ready" — a sent command or transport ACK never counts as authorisation.
- The timing collector (`DirectorV11Performance.h`) is genuinely allocation-free, O(1) observe, with correct ring-buffer rollover and a correct nearest-rank p95.
- The preview engine (`DirectorV11Preview.h`) is fixed-memory (static_assert ≤ 1024 bytes), capped at 10 Hz, safety-gated on six inputs, and cannot dispatch cues.
- The bench tools never write to a device, never overwrite an output file, and say plainly what they cannot measure.
- The acceptance doc (`ACCEPTANCE.md`) is a gate checklist, not a claim of passing — including a 24-hour endurance run and a rollback image.

**What must change before any runtime trial (the short list):**

1. **The LVGL card header has never been compiled anywhere** — not on host, not in a simulator, not on device. It is the most LVGL-dependent file in the PR and the least tested. (H1)
2. **`CardHandle` is copyable, and destroying one copy leaves the other dangling** — a use-after-free in LVGL, which on this board means a crash, not a warning. (H2)
3. **No NULL checks after `lv_obj_create` / `lv_label_create`** — on LVGL out-of-memory the card code keeps styling a NULL object. (H3)
4. **The two status models disagree on Fault-vs-Stale priority** — the same node can show FAULT on a card and STALE on the health display. (H4)
5. **There is still no LVGL adapter for the preview** — the 24×12 buffer has no canvas, no verified stride/lifetime, and no page-lifecycle wiring. Integration cannot start until it exists. (H5)

**Scouting headline:** the highest-value external updates for this Director are (1) an app-level ESP-NOW ACK + sequence + bounded retry on the Director side, (2) LVGL 9.6.0 (16 Sep 2026) for its software-renderer rewrite and style cache, and (3) pinning Arduino-ESP32 3.3.13 (17 Nov 2026) and staying on 3.3.x — while explicitly **not** adopting Arduino-ESP32 4.0.0, ESP-NOW v2, or LVGL 9.5 visual effects yet.

**Bottom line:** approve the approach, do not merge or flash anything yet. Fix H1–H5 on host, record the physical baseline, then trial one card behind a flag. F04/F05-style stutter work (P4 audio task, Audio Node ring buffer) is deliberately out of scope here — this report is Director-only.

---

## 1. PR #77 file inventory — what is actually in it

All 20 files added, 0 modified, 0 deleted. Line counts from the PR diff.

| File | Lines | What it is |
|---|---|---|
| `director-v1.1-evolution/README.md` | 96 | Lab status, mandatory rules, boundaries, planned stages, entrypoints |
| `director-v1.1-evolution/SCOUTING_001.md` | 61 | Research shortlist (19 Nov 2026), hardware traps, first opportunity |
| `director-v1.1-evolution/PHASE_01_BASELINE.md` | 59 | Baseline-before-changes plan, exit criteria (mostly unchecked) |
| `director-v1.1-evolution/ACCEPTANCE.md` | 57 | Mandatory invariants + functional/performance/rollback gates |
| `director-v1.1-evolution/DEVELOPMENT_01.md` | 36 | Dev 01 summary, host-test command, gated integration plan |
| `director-v1.1-evolution/DEVELOPMENT_02.md` | 45 | Dev 02 summary (24 Nov 2026), integration order, deferred list |
| `director-v1.1-evolution/components/DirectorV11Performance.h` | 104 | Bounded 64-sample timing collector, min/mean/max/p95 |
| `director-v1.1-evolution/components/DirectorV11CardModel.h` | 69 | Read-only node-card classification, P4 approval for READY |
| `director-v1.1-evolution/components/DirectorV11CardLvgl.h` | 97 | Lightweight LVGL 9 card prototype (2 labels + status rail) |
| `director-v1.1-evolution/components/DirectorV11Health.h` | 61 | Display-only health model, change tracker, rollover-safe freshness |
| `director-v1.1-evolution/diagnostics/DirectorV11Resources.h` | 48 | Resource minima/maxima monitor (heap, largest block, PSRAM, loop) |
| `director-v1.1-evolution/previews/DirectorV11Preview.h` | 118 | Fixed-memory RGB565 24×12 effect previews, 8 effects, 10 Hz cap |
| `director-v1.1-evolution/ui/DirectorV11DesignTokens.h` | 16 | Proposed palette/sizing tokens, touch target 48 |
| `director-v1.1-evolution/tests/test_director_v11.cpp` | 58 | Host tests: timing rollover, p95/mean, state priority, READY gating |
| `director-v1.1-evolution/tests/test_development_02.cpp` | 60 | Host tests: preview cadence/safety, health, tracker, freshness |
| `director-v1.1-evolution/tests/test_resources.cpp` | 22 | Host tests: resource minima, budget, clear |
| `director-v1.1-evolution/tests/test_bench_baseline.py` | 66 | Parser tests (boot markers, failure signatures, no-false-pass) |
| `director-v1.1-evolution/tests/test_bench_capture.py` | 39 | Capture tests (fragmentation, bounded line, port parsing) |
| `director-v1.1-evolution/tools/bench_baseline.py` | 197 | Offline UART-log observer (stdlib only) |
| `director-v1.1-evolution/tools/bench_capture.py` | 166 | Three-port receive-only capture + offline report (pyserial for live) |

**PR description vs actual — checked:**

- The description's Dev 01 claims match the diff (components, tests, DEVELOPMENT_01.md). The "five committed development files verified byte-for-byte" refers to Dev 01's five files; Dev 02 added 15 more, and its section of the description covers them.
- "Host C++ test source was compiled … and passed" — claimed for the Dev 01 suite; Dev 02 claims two further C++ suites passed under UBSan/bounds and three Python offline tests passed. **None of this was re-run in this review** (see Method note) — it is reported as claimed.
- "LVGL widget was not compiled against the physical Director toolchain" and "Physical Director was not flashed or tested" — **confirmed accurate**: no device build exists in the PR, and the LVGL header has no host compile path at all.
- The PR's only comment is CodeRabbit's auto-generated "Draft PR not reviewed" note — **no human review has taken place**, and no CI evidence is attached to the PR.
- Branch-base staleness: #77 branched 19 Nov from `41c7c71a`; PRs #79 and #78 merged 20 Nov, after that base; main has since moved to `94af311`. The PR is textually conflict-free (new files only) but its references to the Live screen and Emergency flows predate #79/#78.

## 2. Review findings — Director only

Severity: **High** = must fix before any device trial; **Medium** = fix before integration, or document the decision; **Low** = polish / consistency. Line numbers are from the PR diff; `≈` marks values derived from hunk order.

### High

#### H1 — High — The LVGL card header has never been compiled anywhere
- **File:** `components/DirectorV11CardLvgl.h` (whole file, 97 lines)
- **What the code does:** Creates LVGL objects, sets styles, reads label text, deletes the card. It is the only file in the PR that touches LVGL.
- **Why it is a finding:** Every other component has a host test. This header is excluded from all three C++ test binaries (they include only the model/health/preview/resources headers), and the PR states it was not compiled against the Director toolchain. So the file with the most API surface — `lv_obj_remove_style_all`, `lv_label_set_long_mode`, `lv_obj_set_style_*` with selector 0, `lv_obj_delete` — is verified by reading alone. LVGL 9 API mistakes (wrong enum, wrong selector, a call that needs a different object type) would only surface at device compile or, worse, at runtime.
- **Fix:** Add a compile check that does not need hardware: build the header against the LVGL PC simulator (`lv_port_pc_vscode`, already in SCOUTING_001.md's sources) or a minimal LVGL stub that type-checks the calls. Then compile it in the real Director toolchain on a trial branch before any flash.

#### H2 — High — `CardHandle` is copyable; destroying one copy leaves the other dangling
- **Files:** `components/DirectorV11CardLvgl.h:15-22` (struct), `:90-93` (`destroyCard`)
- **What the code does:** `CardHandle` is a plain struct of raw `lv_obj_t*` plus state. `destroyCard` deletes the LVGL objects and resets only the handle it was given. DEVELOPMENT_02.md warns "never retain a copied handle" — but nothing enforces it.
- **Why it is a finding:** `CardHandle copy = card; destroyCard(card); updateCard(copy, ...)` calls `lv_obj_*` on freed objects. On this board that is a crash or heap corruption, in UI code that runs on the operator's desk. A doc warning is not a guard.
- **Fix:** Delete the copy constructor and copy assignment on `CardHandle` (make it move-only), or add a generation/valid flag checked in `updateCard`. Do this before any trial — it costs four lines.

#### H3 — High — No NULL checks after `lv_obj_create` / `lv_label_create`
- **Files:** `components/DirectorV11CardLvgl.h:30` (root), `:42` (rail), `:53` (title), `:60` (state)
- **What the code does:** `createCard` validates `parent`, width and height, then creates four objects and styles them without checking any return. `updateCard` guards `card.state`/`card.rail` for NULL, but `createCard` never produces a NULL in those fields — it produces a handle whose fields are NULL and proceeds to style them.
- **Why it is a finding:** On LVGL heap exhaustion (the exact condition this Director is short of — PSRAM-backed buffers, internal-heap pressure), `lv_obj_create` returns NULL. Styling a NULL object is at best a no-op and at worst an assert/crash, and LVGL 9.6 adds ~2,900 `LV_CHECK_ARG` checks that will assert on NULL in debug builds. A card created during memory pressure must fail cleanly, not half-create.
- **Fix:** Check each create; on any NULL, delete what was created and return an empty handle. Return a bool or empty handle the caller must check.

#### H4 — High — The two status models disagree on Fault-vs-Stale priority
- **Files:** `components/DirectorV11CardModel.h:32-40` (`classifyNode`: Emergency → LinkOffline → AwaitingState → **Fault** → **Stale** → AwaitingState → Ready); `components/DirectorV11Health.h:≈18-26` (`classifyHealth`: Emergency → LinkLost → **Stale** → **Fault** → Unknown → Degraded → Ready)
- **Why it is a finding:** The same node at the same moment can show FAULT on its card and STALE on the health display. An operator troubleshooting a show fault gets two different answers from two screens. Both orders are individually defensible; having two is not.
- **Fix:** Pick one order (recommend Fault before Stale in both — a known fault is more actionable than age), apply it to both models, and add a host test that classifies the same evidence through both models and asserts they agree on the headline state.

#### H5 — High — There is no LVGL adapter for the preview engine
- **Files:** `previews/DirectorV11Preview.h` (renders to a local 24×12 `std::array<uint16_t,288>`); `DEVELOPMENT_02.md` step 5 (integration order)
- **What the code does:** The preview is deliberately LVGL-free; DEVELOPMENT_02 step 5 lists what an adapter must do (RGB565 image/canvas buffer with verified lifetime/stride, no per-frame allocation, disable before page destruction, invalidate only on changed frame) — but the adapter does not exist in the PR.
- **Why it is a finding:** This is the step where the preview meets the real display, and it is where the bugs live: canvas buffer lifetime vs page destruction, stride mismatches, per-frame allocation, and the 24×12 → on-screen upscale. None of it is written, let alone tested. The preview is safe in isolation precisely because it is not yet connected to anything.
- **Fix:** Treat the adapter as its own gated deliverable with its own host test (a stub canvas that records invalidations and allocations). Do not start it until H1–H3 are fixed and the baseline is recorded.

### Medium

#### M1 — Medium — `TimingWindow` is not thread-safe, and nothing enforces the single-task rule
- **Files:** `components/DirectorV11Performance.h:≈34-44` (`observe`), `≈54-67` (`snapshot`); comment "Calls from another task must be synchronised externally"
- **Why it is a finding:** `observe()` writes `count_`, `sum_`, `next_`, `total_`; `snapshot()` reads them and copies the array. If observe runs in the UI task and snapshot in a diagnostics task, a torn read gives a transiently wrong mean/p95 — the exact numbers the acceptance gates will be judged by. The comment is honest, but a comment is not a lock.
- **Fix:** Either document and enforce "observe and snapshot in the same task" in the integration guide, or guard with a critical section / mutex in the monitor. Prefer the single-task rule — it costs nothing at runtime.

#### M2 — Medium — `observe()` trusts the caller to pass a duration, not an absolute timestamp
- **Files:** `components/DirectorV11Performance.h:≈34-44`
- **Why it is a finding:** If the integration passes `micros()` / `esp_timer_get_time()` directly instead of a delta, the statistics are garbage (means of ~millions of µs) and nothing in the header can tell. The integration plan says "monotonic microsecond clock" but does not say "delta".
- **Fix:** Say "delta in µs" in the header comment and in DEVELOPMENT_01.md step 2, and consider rejecting samples above a sane bound (e.g. > 10 s) as likely absolute timestamps. Add a host test for it.

#### M3 — Medium — p95 is meaningless until the window fills, and the test enshrines p95 = max
- **Files:** `components/DirectorV11Performance.h:≈64` (`rank = (95 * count_ + 99) / 100`); `tests/test_director_v11.cpp:≈20-24` (asserts `p95_us == 1000` and `== 2000` at n = 10/11)
- **Why it is a finding:** The nearest-rank math is correct, but at n = 10 the 95th percentile *is* the max by construction. Anyone reading a p95 from a half-filled window is reading the max with a different name. The test asserts this without comment.
- **Fix:** Document a minimum sample count for p95 (e.g. report p95 only when `count_ == Capacity`, or label partial-window p95 as provisional). Add a host test at n = 64 showing p95 < max.

#### M4 — Medium — Card staleness: 6 s default lets READY persist after a node goes quiet; age is caller-computed without rollover handling
- **Files:** `components/DirectorV11CardModel.h:37` (`stateAgeMs > staleAfterMs`, default 6000); `components/DirectorV11Health.h:≈50-58` (`Freshness`, rollover-safe)
- **Why it is a finding:** Nodes announce every ~2.5–3 s, so 6 s is roughly two missed announces — defensible, but it is a magic number unrelated to the announce interval, and `stateAgeMs` is computed by the caller with no rollover protection, while the sibling `Freshness` struct in the same PR handles rollover correctly with unsigned subtraction. Two age mechanisms in one PR, one safe and one not.
- **Fix:** Derive the default from the announce interval (or name it `STALE_AFTER_MS` in one place), and compute age with the `Freshness` helper or unsigned subtraction. Note the boundary is `>` not `>=` (6001 ms is stale, 6000 ms is not) — the test pins this; keep it, but write it down.

#### M5 — Medium — Emergency wins even on stale data, with no "stale emergency" distinction
- **Files:** `components/DirectorV11CardModel.h:33` (`if (e.emergencyActive) return Emergency`); `components/DirectorV11Health.h:≈18` (same pattern; `emergencyKnown` only gates the Unknown branch)
- **Why it is a finding:** This is the fail-safe direction — a latched emergency must not clear on lost comms — but the reverse also matters: a *stale* emergency flag (last-known state, link now down) shows EMERGENCY indefinitely with no indication that the information is old, and there is no defined path for it to clear except fresh non-emergency state. An operator cannot tell "emergency now" from "emergency was true the last time we heard".
- **Fix:** Keep Emergency first, but define the clear path in the integration guide and consider a distinct display (e.g. EMERGENCY + stale marker) when the emergency evidence itself is stale. Do not change the priority.

#### M6 — Medium — Emergency and Fault share one red; colour alone cannot tell them apart
- **Files:** `components/DirectorV11CardModel.h:≈56-66` (`statusColorRgb`: Emergency and Fault both `0xF04A48`)
- **Why it is a finding:** Labels differ, so this is not a safety defect — but an operator scanning a wall of cards by colour sees the same red for "show-stopping emergency" and "a node has a fault". The status-colour standard should distinguish them.
- **Fix:** Either keep it (document that colour is not the discriminator, the label is) or give Fault a distinct colour. Do not change the Emergency red.

#### M7 — Medium — The card hardcodes colours that differ from the design tokens
- **Files:** `components/DirectorV11CardLvgl.h:34,37,58` (bg `0x171D26`, border `0x354252`, text `0xEAF0F6`); `ui/DirectorV11DesignTokens.h:≈5-11` (background `0x10151E`, panel `0x1B2634`, border `0x334155`, text `0xF1F5F9`)
- **Why it is a finding:** Two sources of truth for the same palette, already diverged by a few LSBs. The status colours *do* match the tokens (Ready `0x35BD81`, warning `0xE6AA43`, danger `0xF04A48`), which shows the intent was to share them — the card just doesn't.
- **Fix:** Have the card use `DesignTokens` for background/panel/border/text. Also confirm the accent: tokens propose sky `0x38BDF8`, while the project record says a green accent was chosen 28 Nov 2026. The tokens doc says they are a proposal, not the active theme — resolve which accent is intended before any card ships.

#### M8 — Medium — Resource minima/maxima are all-time since `clear()`; one transient dip reports forever
- **Files:** `diagnostics/DirectorV11Resources.h:≈22-46` (`observeMemory`, `observeLoop`, `observeTransition`)
- **Why it is a finding:** Minima and maxima never decay. A single dip during SD mount or a single long loop during boot permanently sets the reported low/high, which then dominates every acceptance comparison. That is arguably what a "minimum" means — but for budget decisions it is misleading without a timestamp or a window.
- **Fix:** Document that minima are "since last clear", and clear the monitor at the start of each benchmark run (or add a windowed variant). Add the sample timestamp to `ResourceSummary` so a dip can be correlated with an event.

#### M9 — Medium — `bench_capture.py` report crashes on corrupt base64 instead of flagging the line
- **Files:** `tools/bench_capture.py:≈118-130` (`iter_lines`: `base64.b64decode(rec["data"], validate=True)` unwrapped); `≈132-140` (`records_from` wraps only JSON errors)
- **Why it is a finding:** One corrupt JSONL line kills the whole report with a raw traceback, losing the rest of the evidence. `records_from` already wraps JSON errors with a line number — base64 errors deserve the same treatment.
- **Fix:** Catch the decode error in `iter_lines`, yield/flag the line as corrupt, and continue. Add a host test with a bad-base64 record.

#### M10 — Medium — The bench parser's tests are self-referential; no golden test from a real log
- **Files:** `tests/test_bench_baseline.py` (patterns tested against strings the parser was written to match); `tools/bench_baseline.py` (`EVENT_PATTERNS`)
- **Why it is a finding:** The tests prove the regexes match the test strings, not that they match the firmware's actual output. Verified in this review: the boot banner *does* exist verbatim in firmware (`ShowduinoDirector8048S050.ino` prints `Showduino Portable Director 5in - JC8048W550C starting...`). The remaining patterns (e.g. `LVGL: dual PSRAM partial buffers`, `[Link] retry:`, `Comms online`) were **not** verified against firmware source here.
- **Fix:** Add a golden-file test from a real bench capture, and verify each pattern against the Director firmware source before relying on the parser for acceptance evidence.

#### M11 — Medium — PR base is stale; rebase before integration
- **Files:** PR base `41c7c71a` (19 Nov); main now `94af311` (30 Nov)
- **Why it is a finding:** #79 (Live Status feedback) and #78 (Emergency clear wording) merged 20 Nov, after the PR base. The PR touches no existing files so it merges cleanly today, but its README entrypoints and its assumptions about the Live screen and Emergency flows predate those merges. Any future integration of V1.1 cards into the Live screen must be checked against #79's new CHECKING/ST received/timeout states and #78's confirmed clear workflow.
- **Fix:** Rebase the branch onto current main before any integration work, and re-verify the README entrypoint paths (`BoardConfig.h`, `lvgl_port.cpp`, `touch_lvgl.cpp`, `page_04_nodes.cpp`, `page_06_diagnostics.cpp`) still exist.

#### M12 — Medium — No human review, no CI evidence
- **Files:** PR #77 comments (1 comment: CodeRabbit "Draft PR not reviewed"); PR body (host tests claimed, not CI-run)
- **Why it is a finding:** The PR's own rule is "no merge to production until applicable physical tests and explicit review pass". The first half of that rule has no automation: host tests are claimed from a local run, not from CI, so a future commit can silently break them.
- **Fix:** Add a CI job that compiles and runs the three C++ host suites and the Python tests on every push to the branch. Cheap, and it makes the "host-tested" claim checkable.

#### M13 — Medium — Preview frame content is barely tested
- **Files:** `tests/test_development_02.cpp` (asserts tick return values and black-after-clear, not frame content)
- **Why it is a finding:** All eight effects are exercised, but the only frame assertion is that a blocked preview is black. A Fire effect that renders all-black, a Rainbow that never varies with step, or a wheel() colour error would pass every test.
- **Fix:** Add frame-content assertions: Fire bottom row non-zero after ticks, Rainbow varies with step, Chase has exactly the expected lit run. These are cheap on host.

#### M14 — Medium — Design tokens are included in tests but never asserted
- **Files:** `tests/test_development_02.cpp` (includes `DirectorV11DesignTokens.h`, no token assertions); `ui/DirectorV11DesignTokens.h:13` (only `static_assert(touchTarget >= 44)`)
- **Why it is a finding:** The include proves the header parses, nothing more. Token values (palette, 800×480, padding/gap/radius) are the values the future UI will be built on; a typo there propagates everywhere.
- **Fix:** Assert the token values in the host test, or drop the include.

### Low

#### L1 — Low — `staleAfterMs` default 6000 is duplicated in two headers
- **Files:** `components/DirectorV11CardModel.h:32`, `components/DirectorV11CardLvgl.h:71`
- **Fix:** One named constant, used by both.

#### L2 — Low — `bench_baseline.py` `analyse_lines` accepts any iterable of str; bytes input raises TypeError
- **Files:** `tools/bench_baseline.py:≈80-110`
- **Fix:** Accept bytes by decoding, or document str-only. The CLI path already decodes with errors=replace.

#### L3 — Low — SCOUTING hardware traps are asserted, not re-verified in the PR
- **Files:** `SCOUTING_001.md` (GPIO19/20 GT911 I2C, GPIO17 ambient NeoPixels, GPIO18 GT911 INT, SD-before-RGB boot order, READY fade freeze)
- **Note:** Cross-checks agree — an independent driver read lists SDA 19 / SCL 20, INT GPIO 18, RST GPIO 38 for the JC8048W550C, and the #55 PR confirms GPIO17 ambient pixels. Still verify against `BoardConfig.h` at integration; do not treat the scouting doc as the pinout.

#### L4 — Low — `Preview::select` with seed 0 is handled (→ 1); `step_` overflow is irrelevant at 10 Hz
- **Files:** `previews/DirectorV11Preview.h:≈21-23`
- **Note:** No action. Recorded because it was checked, not because it is broken.

### Verified non-issues (checked, correct)

- **TimingWindow rollover and p95 math:** ring subtraction, `sum_` as `uint64` (max ≈ 2.7×10¹¹, no overflow), nearest-rank p95, empty-window handling — all correct. Host test values verified by hand (rollover mean 740, p95 2000).
- **Preview Fire diffusion:** neighbour indices wrap correctly, no out-of-bounds access; heat values stay in 0–255; RGB565 packing has no overflow (verified branch by branch).
- **Preview tick/rollover:** unsigned `now - last_` subtraction is rollover-safe; the host test's UINT32_MAX-50 → 20 → 50 case is correct.
- **ResourceMonitor:** inconsistent samples (`largest > free`) and unknown samples are ignored; minima logic and the UINT32_MAX sample cap are correct.
- **bench_capture port handling:** distinct-port enforcement, DTR/RTS disabled before open, `open("x")` never-overwrite outputs, per-role line reassembly, MAX_LINE truncation — all correct as written.
- **CardModel priority order itself** (Emergency → LinkOffline → Awaiting → Fault → Stale → Awaiting → Ready) is sound; the issue is only that Health uses a different order (H4).
- **The PR description's claims** about isolation, host-test status and missing device evidence are accurate.

## 3. Gaps vs the physical Director — what no file in this PR proves

| Gap | Status in PR | What would close it |
|---|---|---|
| LVGL card compiles (host simulator or device toolchain) | Not done | H1 |
| Director flashed with any V1.1 code | Not done | Trial build behind a flag |
| FPS / frame-time distribution on hardware | No numbers | PHASE_01 baseline capture + instrumentation |
| Touch latency (down → visual response), P95 | No numbers | Timestamped touch tracing on device |
| Internal heap low-water, largest free block, PSRAM on hardware | No numbers | ResourceMonitor wired to real `ESP.getFreeHeap()` etc. |
| ESP-NOW reconnect timing | No numbers | Bench capture during link loss/restore |
| Emergency assert / clear on a candidate build | Not tested | ACCEPTANCE.md emergency gates on hardware |
| 24-hour uninterrupted run | Not tested | Endurance run per ACCEPTANCE.md |
| Baseline toolchain / library versions of the flashed Director | Not recorded | PHASE_01 Step A/B |
| Rollback image / recovery flash procedure | Not created | ACCEPTANCE.md safe-delivery gates |
| Golden real-log test for the bench parser | Not present | M10 |

## 4. Scouting — updates that could be added to this Director

Researched 2 Dec 2026 from page text fetched via search/open (not live browser visits). Versions and dates are as read; where a candidate depends on a fact not supplied (notably the Director's current LVGL / core / driver pins — the PR does not record them), that is stated. Scope is Director-only throughout.

### Top 3 — do first

#### S1 — App-level ESP-NOW ACK + sequence + bounded retry (Director side only)
- **What:** Do not rely on the MAC-layer send callback. Espressif's own IDF guide: `ESP_NOW_SEND_SUCCESS` means the MAC heard it — *"It is not guaranteed that application layer can receive the data. If necessary, send back ack data… If receiving ack data timeouts, retransmit… A sequence number can also be assigned… to drop the duplicate data."* Pattern: unicast peer (not broadcast), fixed channel on both ends, 1-byte sequence, receiver ACKs with the same sequence and ignores duplicates, sender retries e.g. 3–5× at ~300 ms, then reports failure to the UI — never silently.
- **Sources:** https://docs.espressif.com/projects/esp-idf/en/release-v5.4/esp32/api-reference/network/esp_now.html ; https://lightturtles.github.io/play/supercon26/espnow-messages/
- **Why for this Director:** Directly addresses the known fire-and-forget cue-path risk (the top finding of the earlier full-repo review). The operator needs to *see* "cue not acknowledged" instead of assuming it fired. P4 remains authoritative; the Director only changes its own request/confirmation handling.
- **What it would change:** Director TX state machine + Comms/P4 ACK contract (interface touch only). **Emergency path must never wait for an ACK/retry — keep it on a separate, immediate path.**
- **Risk: Medium, Effort: Medium. Earns its place: YES — highest safety value.**

#### S2 — LVGL 9.6.0 (16 Sep 2026) — software-renderer rewrite + style cache on by default
- **What:** Blend/transform paths rewritten word-at-a-time, not pixel-at-a-time. Changelog figures as read: average render −25% (RA8D2), −22% (RT700), −20% (MCXN947); alpha-blended images −76%/−60% on those boards; ESP32-S3-Korvo-1 layered-opacity frame 14 ms faster; ESP32-P4 rotated-ARGB 27→60 FPS. Also: *"Object style cache is now enabled by default, blur invalidation is expanded once per frame instead of per draw, arc invalidation skips hidden knobs"*; ~2,900 `LV_CHECK_ARG` checks; test coverage 78.66% → 82.23%.
- **Sources:** https://github.com/lvgl/lvgl/blob/HEAD/docs/src/changelog/CHANGELOG.mdx (LVGL 9.6.0, 16 Sep 2026; 9.5.0, 18 Feb 2026; 9.4.0, 16 Oct 2025; 9.3.0, 3 Jun 2025)
- **Why for this Director:** Free speed for an 800×480 card UI with no config change and no extra RAM — exactly what the PR #77 card prototypes need. The argument checks also catch bad widget calls in diagnostics code (relevant to H3).
- **What it would change:** Bump the LVGL pin; fix deprecation warnings (`lv_list`/`lv_win`/`lv_menu`/`lv_file_explorer` deprecated, removed in v10; public headers moved to `include/lvgl/`; `LV_COLOR_DEPTH` deprecated). Host-test first — ideal for PR #77's host-tested stage.
- **Risk: Medium, Effort: Medium. Earns its place: YES.**

#### S3 — Pin Arduino-ESP32 3.3.13 (17 Nov 2026), stay on 3.3.x
- **What:** 3.3.13, ESP-IDF 5.5.6+. As read: I²C slave fix for newer SoCs, BLE repeated-UUID/MTU fixes, OTA `onPrepare()` + stalled-stream timeout 30 s (was 300 reads), Wi-Fi/networking clean-up (DNS bounded, stop connect on DNS failure, LwIP AsyncUDP lock avoidance).
- **Sources:** https://esp32.co.uk/arduino-esp32-3-3-13-matter-i2c-network-fixes/ ; https://sourceforge.net/projects/arduino-core-esp32.mirror/files/3.3.13/
- **Why for this Director:** Defensive reliability for the Director's I²C (GT911), Wi-Fi/ESP-NOW radio and OTA — no feature churn, no new chip. Note a secondary source warns core 3.x uses ~30 KB more heap than 2.x — watch LVGL heap on the S3.
- **What it would change:** Boards Manager pin only; re-run host + flash smoke test.
- **Risk: Low, Effort: Low. Earns its place: YES.**

### Prioritised table — remaining candidates

| # | Candidate | What / date read | Why for Director | Risk / Effort | Verdict |
|---|---|---|---|---|---|
| 4 | LVGL Observer/Subject binding for node cards | In LVGL since 9.0, extended in 9.4 (subject increment, `lv_obj_bind_style`, float subjects). Bind card labels/bars to `lv_subject_t`; only changed cards redraw instead of polling + full refresh. Source: https://lvgl.io/docs/open/9.4/CHANGELOG.html | Cleaner card UI, less CPU, less dirty-area churn — ideal for PR #77 diagnostics cards | Low / Low–Med | **YES** |
| 5 | GT911 deterministic init — reset/address-latch hardening | GT911 latches I²C address (0x5D vs 0x14) from INT level at reset; Waveshare BSP waits 200 ms after reset then probes 0x5D→0x14; an ESPHome GT911 reset at 56 ms failed every time on one board. Polling GT911 can cost >80% CPU vs <10% with INT (ESP3D, 8048S070C — hardware-mod note, see trap below). For JC8048W550C a driver read lists SDA 19 / SCL 20, INT GPIO 18, RST GPIO 38 — **verify against Toby's wiring, do not assume**. Sources: https://www.esp3d.io/esp3d-x/version_2x/hardware/esp32s3-8048s070c/ ; https://github.com/aungmoekhine/AMK_CYD_Universal_TFT | Prevents dead-touch after flash/power-cycle — an operator show-stopper | Med / Low–Med | **YES — flash-test** |
| 6 | LVGL Sysmon (perf + memory monitor), diagnostics-only | `LV_USE_SYSMON`, `LV_USE_PERF_MONITOR`, `LV_USE_MEM_MONITOR`, default refresh 300 ms; shows FPS, CPU%, render/flush ms, used/peak memory + fragmentation. Source: https://lvgl.io/docs/open/9.5/debugging/sysmon.html | Gives PR #77 a built-in FPS/CPU/memory overlay to prove card-UI performance, hidden in show mode | Low / Low | **YES — diagnostics only, off in show** |
| 7 | `esp_lvgl_adapter` 0.7.4 (28 Oct 2026) | ESP-IDF component. Fixes LVGL 9 flush deadlock (0.7.4), tear-avoid races (0.7.3, 9 Oct 2026), TE pipeline (0.7.0, 14 Aug 2026), partial-framebuffer repair for double/triple-buffer tear-avoid (0.6.3, 17 Jul 2026), `DOUBLE_PARTIAL` mode (0.4.2, 31 Mar 2026). LVGL 9.6 compat in 0.7.1/0.7.2. Source: https://components.espressif.com/components/espressif/esp_lvgl_adapter/versions/0.7.4/changelog?language=en | Only if the Director moves to the ESP-IDF / `esp-iot-solution` path; directly relevant to RGB-panel tearing / partial refresh | Med / Med | **CONDITIONAL — evaluate, do not swap driver stack mid-PR #77 if on Arduino + LovyanGFX** |
| 8 | LovyanGFX bump within 1.2.x first (e.g. 1.2.36, 30 Oct 2026), test 1.3.0 (5 Nov 2026) separately | Arduino Libraries listing read: https://www.arduinolibraries.info/libraries/lovyan-gfx . A 1.2.26 + LVGL 9.1.0 + Arduino 3.3.9 pin was used as a verified baseline in an Elecrow CrowPanel migration. Watch LovyanGFX discussion #672 (8048S043, ST7262/GT911): blue-as-green colour inversion at 15 MHz — check RGB565 byte order on the 8048S050. Source: https://github.com/lovyan03/LovyanGFX/discussions/672 | Keeps the display driver current without jumping a major | Med / Low | **YES, cautiously — 1.2.x first** |
| 9 | LVGL 9.5 blur / drop-shadow, glTF, NanoVG (18 Feb 2026) | Sources: https://github.com/lvgl/lvgl/blob/HEAD/docs/src/changelog/CHANGELOG_v9.5.0.mdx ; https://forum.lvgl.io/t/lvgl-v9-5-is-here/23544 | Pretty, but software blur/shadows cost render time on an S3 with no GPU; glTF/3D irrelevant to node cards | Med / Low | **NO — does not earn its place** |
| 10 | Arduino-ESP32 4.0.0 — DO NOT ADOPT YET (19 Nov 2026) | IDF 6.1.1, adds ESP32-S31 (RISC-V, irrelevant to the S3 Director). `ledcWrite` full-on is now `1<<resolution` (256 at 8-bit, not 255), WebServer hardened/limits, third-party libs lag a major rebase. Advice read in multiple sources: project due soon → stay on 3.3.13. Source: https://github.com/espressif/arduino-esp32/releases/tag/4.0.0 | No Director benefit, real regression risk | High / Med | **DO NOT ADOPT YET** |
| 11 | ESP-NOW v2 (1470-byte payloads) — DO NOT ADOPT | IDF ≥ 5.4 / Arduino ≥ 3.2. Espressif FAQ: v1.0 = 250 B, v2.0 = 1470 B; ESPHome notes ~44 KB RAM at 1470 B vs ~8 KB at 250 B, and >250 B to a v1 peer fails/truncates. Source: https://docs.espressif.com/projects/esp-faq/en/latest/application-solution/esp-now.html | Cue packets should stay small; larger frames cost RAM and break v1 peers for no show benefit | Med / Low | **DO NOT ADOPT — keep ≤ 250 B** |

**Traps explicitly checked while scouting:**

- **ESP32-P4 PPA acceleration (LVGL 9.4, ~30% faster / ~30% less CPU) is P4-only, not S3.** Do not chase it for the Director. Source: https://lvgl.io/docs/open/9.4/CHANGELOG.html
- **`esp32-smartdisplay` (rzeldent, LVGL 9.2.2) / `esp32_display_panel` v1.0.0 (17 Feb 2025, adds JC8048W550C board + GT911 fixes):** useful as pinout/reference only. The smartdisplay repo has open issues on LVGL 9.3/DMA breakage and display breaking after Arduino framework updates — do not swap to it as a driver. Sources: https://deepwiki.com/rzeldent/esp32-smartdisplay ; https://components.espressif.com/components/espressif/esp32_display_panel/versions/1.0.0/changelog?language=en
- **GT911 INT hardware mod (solder R17 to GPIO 18) in the ESP3D note applies to the 8048S070C, not the JC8048W550C — do not apply it.**
- **PR #77's own SCOUTING_001.md already shortlisted** ESP32_Display_Panel (reference only), LVGL 9 perf instrumentation (first diagnostic experiment), LVGL PC simulator (after baseline), RasterFireRainSnow algorithms only, Shadowtrance JC8048W550C examples (comparison only), and deferred the JC8048W550C AVI player (high resource cost). This report agrees with all of those calls. Note the Raster FPS project does **not** list JC8048W550C among its supported boards (SPI CYD, not RGB).

### Already in the PR's own scouting (SCOUTING_001.md) — agreed

- LVGL 9 built-in performance/memory instrumentation → first diagnostic experiment (now concretely S6 Sysmon above).
- LVGL PC simulator → explore after baseline (now concretely H1's fix).
- Existing LVGL 9 primitives for cards → recommended first UI enhancement (now concretely S4 Observer binding).
- ESP32_Display_Panel → reference only, no migration. Agreed.

## 5. Director-related PRs & issues in the same repo (context for #77)

From the read-only GitHub API (list_pull_requests latest 30, #52–#83; list_issues; `search_issues` returned 0 results for every query despite matching titles existing, so it is unreliable here — findings rest on the PR/issue lists).

### Anchor PRs

- **#72 — "Reconcile Showduino v1.0 firmware and close the integration backlog"** — closed, **merged 2026-11-18**, 158 commits, 291 files, +32360/−8433. The v1.0 baseline #77 builds on. https://github.com/sumkindafreak/new_showduino/pull/72
- **#77** — as reviewed above. https://github.com/sumkindafreak/new_showduino/pull/77

### Director-relevant PRs

- **#79 — "Make the Director Live Status button show playback refresh results"** — closed, **merged 2026-11-20**. Live screen STATUS button now requests `SHOW:STATE?` with CHECKING / STAGE / STATUS RECEIVED / failure / timeout feedback, duplicate-press suppression, Emergency priority preserved. Owner still needs to verify the feedback on the physical Director. **Any V1.1 card/status work touching the Live screen must account for these new feedback states.** https://github.com/sumkindafreak/new_showduino/pull/79
- **#80 — "docs: document Director Live Status refresh behaviour"** — open, 2026-11-20. Docs companion to #79. https://github.com/sumkindafreak/new_showduino/pull/80
- **#81 — "docs: record repeat playback and Director SD production boundary"** — open, 2026-11-23 (updated 30 Nov). Clarifies SD cleanup is Director-only and `.shdo` is deployed/compiled to the P4, not executed from Director SD. **V1.1 diagnostics/storage work must respect this boundary.** https://github.com/sumkindafreak/new_showduino/pull/81
- **#78 — "WebUI: fix misleading Emergency clear help text with regression coverage (#76)"** — closed, **merged 2026-11-20**. Confirms the authoritative clear workflow: physical input latches Emergency, 8 s hold = Locate (not clear), clear requires physical release + Director **CLEAR EMERGENCY → CONFIRM CLEAR** + P4 authorisation, no auto-resume. **V1.1 must preserve this.** https://github.com/sumkindafreak/new_showduino/pull/78
- **#55 — "Add opt-in Director ambient FastLED and design Audio rendering/transport boundary"** — closed, **not merged**, draft, 2026-11-02. Opt-in FastLED for the two Director GRB pixels (GPIO17) and a fix for a reproduced Emergency-priority defect (locator could render black during Emergency). **Open question: whether this fix reached `main` via the #72 reconciliation — the API result does not establish it; verify before V1.1 rendering work assumes it.** https://github.com/sumkindafreak/new_showduino/pull/55
- **#75 — "Docs: Showduino V1 source-by-source operating manual rewrite (#74)"** — closed, merged 2026-11-19/20. Background. https://github.com/sumkindafreak/new_showduino/pull/75

Out of scope (checked, not Director): #83 (STOMP node), #82 (Studio WebUI CI), #66/#64/#63/#60/#52–#54/#56–#58 (node/FastLED work), #65 (Lamp docs).

### Director-relevant issues

- **#42 — "Halloween 2026 Showduino v1 RELEASE GATE"** — closed 2026-11-21, created 2026-10-28. **Important: closed with its Phase A Director checkboxes still unchecked.** The open Director bugs/gaps V1.1 should address:
  1. **Mic touch controls unreachable** — CALIBRATE, ENABLE/DISABLE, THRESHOLD ±, TEST TRIGGER sit below the bottom dock; need reflow above the dock or into a usable scroll area, verified by real touch targets.
  2. **Audio Node asset browser pagination** — node inventory is 6/page but Director/P4 forwarding caps at 3; request/page/total/selection incoherent; items can be skipped/truncated (test with ≥7 genuine WAVs + long names).
  3. **Director feature-route audit** — Home, Productions, Show Details, Live, Nodes, Audio/Lamp desks, Settings, Diagnostics, Logs, modals, touch/back navigation; notes disabled Cue Library / Home Outputs, log-export no-op, and missing I²C Plug-in Bus operator view.
  
  There are 0 open issues in the repo, so these survive only as unchecked boxes in closed #42 — easy to lose track of. https://github.com/sumkindafreak/new_showduino/issues/42
- **#76** — Emergency clear wording on Live page — closed 2026-11-20, fixed by #78. https://github.com/sumkindafreak/new_showduino/issues/76
- **#43** — Post-Halloween roadmap (status pixels etc.) — closed 2026-11-21. Future ideas only, explicitly not v1 scope; adjacent to V1.1's status-card work but not authorised work. https://github.com/sumkindafreak/new_showduino/issues/43
- **#3 / #1** — Historical Director scope (LVGL 9 UI, touchscreen, navigation; CYD as field control panel). Background only.

### Conflicts / blockers for #77

- **No direct contradiction or duplicate found.** #77 touches only new files, so it cannot file-conflict with #79/#78/#81.
- **Branch-base staleness (flag, not a blocker):** #77 branched 19 Nov from `41c7c71a`; #79 and #78 merged 20 Nov. Rebase before integration (M11).
- **Unverified carry-over:** whether #55's Emergency-priority locator fix is in `main` via #72 — verify before V1.1 rendering assumes it.

## 6. Recommended next-step order — Director only

1. **Host fixes first (no hardware needed):** H2 (move-only `CardHandle`), H3 (NULL checks), H4 (align Fault/Stale priority + cross-model test), M7 (card uses DesignTokens; resolve sky-vs-green accent), M2/M3 (delta-only + p95 sample-count docs), M13/M14 (frame-content + token assertions), M9 (base64 error handling), M12 (CI job for the three C++ suites + Python tests).
2. **Host evaluation:** H1 — compile `DirectorV11CardLvgl.h` against the LVGL PC simulator (or a stub); evaluate LVGL 9.6.0 (S2) + Observer binding (S4) + Sysmon overlay (S6, diagnostics only) on host.
3. **Baseline (physical Director, current firmware):** record flashed version, toolchain and library pins; capture cold-boot / navigation / comms-loss / emergency logs with `bench_baseline.py`; add a golden-log test (M10); create the rollback image.
4. **Flash trial (separate test build, one card behind a flag):** pin Arduino-ESP32 3.3.13 (S3); GT911 init hardening (S5); LovyanGFX 1.2.x bump (S8, test 1.3.0 separately); measure FPS, touch latency, heap/PSRAM, reconnect timing vs baseline; verify #79 Live Status states and the #78 Emergency clear workflow still intact; rebase the PR (M11).
5. **Bench with Comms/P4:** ESP-NOW app-level ACK + sequence + bounded retry, Director side (S1, emergency path exempt); confirm duplicate PLAY does not restart a cue and a stale PLAY after STOP does not resurrect it.
6. **Decide V1.1 scope against #42:** the three unchecked Director bugs (mic touch controls, asset-browser pagination, feature-route audit) are the open Director work V1.1 should address — confirm which are in scope before building more cards.
7. **Defer:** Arduino-ESP32 4.0.0 (S10), ESP-NOW v2 (S11), LVGL 9.5 visual effects (S9), `esp_lvgl_adapter` evaluation (S7), JC8048W550C AVI player.

## 7. Limitations of this review

- Host-test claims were not re-run (no code executed, per the method note); the C++ and Python suites are reported as claimed in the PR.
- The Director's current LVGL / Arduino-core / LovyanGFX pin versions were not supplied and were not verified from main in this review — scouting candidates 7 and 8 are conditional on the actual driver stack.
- Remaining `bench_baseline.py` patterns (other than the boot banner, verified verbatim in firmware) were not checked against Director firmware source.
- `search_issues` returned 0 results for all queries despite matching titles existing; the PR/issue context in §5 rests on list endpoints instead.
- No physical Director was available to this review; every hardware claim is a gate to be closed on the bench, not a finding.
