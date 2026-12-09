# Showduino — Integration register (WORKING DRAFT)

**Prepared:** 2026-12-07 (evening) · **By:** reconciliation subagent for coordinator session `bff84f5f`
**Status:** WORKING FILE — not the final `INTEGRATION_REGISTER.md`. Read-only task; no repo,
branch, PR or file was modified except this file. Nothing merged, pushed or flashed.
**Bases verified live via the GitHub connector (read-only) on 2026-12-07 ~23:00 GMT:**
firmware main `c0c2ddff`, website main `06820c8f`; PRs #97/#98/#99 (firmware),
#101/#102/#103 (website). Local material: `~/workspace/showduino-review/` (HANDOVER.md,
`round3/` workstream reports + clones). The local firmware clone
`~/workspace/showduino-review/repo` is at main `94af311` (2026-11-30) and is **stale** —
GitHub main is authoritative wherever they differ (see §3).

**Inviolable rules carried in:** emergency latch persists across reboots/power cycles;
healthy loop never auto-clears; clearing needs healthy loop + two-stage Director
confirmation; any emergency invalidates the performance; RESUME refused after emergency,
new START required; emergency lighting independent of playback/audio files. FastLED is
mandatory for addressable LEDs. WAV-only production authoring until MP3 is physically
verified. No merges into main without Toby.

---

## 1. What ChatGPT actually shipped (verified, not taken as given)

All four ChatGPT PRs are open drafts, authored on GitHub under `sumkindafreak` /
Toby Brandon on branches `chatgpt/*`. No hardware verification, no flashing, no merges.

| PR | Repo | Base | Head | Files / commits | CI (verified live) |
|---|---|---|---|---|---|
| #98 — "Test-only: repair Director retry regression harness for Muse #97" | `new_showduino` | `muse/audit-highs-firmware` | `89048351` | **1 file, 1 commit:** `tools/director-tests/test_timeline_delivery.cjs` (+11/−8) | `host-checks` **success** (run 47802265683, 2026-12-07 10:39) |
| #99 — "Docs: pre-Muse cross-system integration register and release gates" | `new_showduino` | `main` (`c0c2ddff`) | `49a2e2c1` | **1 file, 1 commit:** `docs/handover/PRE_MUSE_INTEGRATION_REGISTER_2026-12-07.md` (new, 45 lines) | **No check runs** (docs-only) |
| #102 — "Test-only: run all Muse deployment regressions in Studio Validate" | `showduino.com` | `muse/audit-highs-website` | `7c561149` | **1 file, 1 commit:** `tests/studio-firmware-upload-policy.test.cjs` (+16) | `validate-studio` **success** + 3× Cloudflare Pages success (run 47825517889) |
| #103 — "Fix explicit P4 ambience binding in SHDO export" | `showduino.com` | `muse/audit-highs-website` | `b76c9624` | **2 files, 2 commits:** `js/studio-package.js` (+4/−1), `tests/studio-shdo-v2.test.cjs` (+16) | **8/8 success** incl. `validate-studio`, `browser`, `static-smoke`, `rls`, `community-api` |

So the brief's "3 repair PRs + 1 docs PR" is confirmed: #98, #102, #103 repair; #99 docs.
**Correction to PR #99's own text:** it says of #103 "browser CI pending" — that is now
stale: the `browser` check on #103 completed **success** 2026-12-07 13:06:54Z.

### 1.1 PR #98 — what it really is
Test-only. It repairs the Node-VM harness that translates the C++ `sendCommand()` from
`EspNowTransport.h` into JS so the existing assertions can run. The underlying firmware
fix was already Muse's: I read `EspNowTransport.h` at `muse/audit-highs-firmware` and
verified the bounded retry loop is there — `for (uint8_t attempt = 0; attempt < 3;
++attempt)`, `sendRetries++`, callback-failure NOT retried (`sendCallbackFailures++` +
`break`), same packet/sequence on SDK retry, safety (`EMERGENCY:*`) bypass of a stuck
callback. PR #98 adds the translations (`uint8_t attempt` → `let attempt`,
`esp_now_send` → `radioSend`) and new assertions: bounded SDK retries (3 attempts,
`sendRetries` = 2), no replay after accepted-send callback failure, same sequence on
retries, no retry of a timed-out accepted send, safety retries preserve the outstanding
callback. **Why it was needed:** PR #97's checks show **17 check runs, 16 success,
1 failure — `host-checks`** (the harness choked parsing the C++ retry syntax as JS).
#98 fixes exactly that one failing check. #98 must land into #97's branch, not main.

### 1.2 PR #102 — what it really is
Test-only wiring, no new tests and **no workflow-file change**. It appends an
`execFileSync` loop to `tests/studio-firmware-upload-policy.test.cjs` that runs three
existing suites in separate processes: `studio-lamp-authoring.test.cjs`,
`studio-pixel-line.test.cjs`, `studio-ram-deploy-supplied-productions.test.cjs`.
That test file is already run by the existing `studio-validate.yml` (line 109 on main),
so the three suites now execute under the existing `validate-studio` CI job.
PR #99's claim "log confirms all three actually executed" is **not re-verified here**
(check-run success verified; per-suite log lines were not re-read — no log-read tool
in the reviewed read set). Note the suites run on the **HIGHs base** (`03c060de`),
where the RAM-deploy test asserts 3-of-4 productions deployable (see §2, item 14).

### 1.3 PR #103 — what it really is
Production-code fix + tests in `studio-package.js` `toShdo` device derivation: an audio
clip with explicit `route: 'p4-ambience'` but a blank `routing.nodeId` now derives a
binding with `nodeId: 'p4-ambience'` instead of being dropped (no device at all).
Ordinary unbound Audio Node clips still get no guessed destination. Tests assert the
binding round-trips through `fromShdo` → `toShdo`, and assert
`compileShdoForStage(implicitNodeDoc).ok === false` ("Do not widen the RAM deployment
policy"). That last assertion is written against the HIGHs base and **conflicts with
the Round 2 integration base** (see §2 item 12).

### 1.4 PR #99 — what it really is
A 45-line docs-only register. Its verifiable claims check out as follows (verified by me):
- Firmware main `c0c2ddff`, website main `06820c8f` — **correct**.
- "#97 … seven original workflows passed; host check failed parsing C++ retry syntax
  as JS" — the failure mechanism is **correct**, but the count does not match the
  current check list: #97 shows **17 check runs** (16 success + `host-checks` failure),
  not seven. Possibly counted differently at review time; flag, don't rely on "seven".
- "#98 … host CI passed" — **correct** (see §1.1).
- "#102 … Studio CI passed" — **correct** (see §1.2).
- "#103 … Studio Validate, static smoke and DB tests passed; browser CI pending" —
  **correct except "browser pending", now success** (see above).
- "Candidate is 49 commits ahead / 6 behind the inspected firmware main; six
  main-side commits only modify generated WebAssets.generated.h and last-build.json" —
  **6-behind VERIFIED:** exactly 6 commits sit between #97's base `866a9a16` and main
  `c0c2ddff` (`7cee5295`, `44f58c6e`, `826929f6`, `5c219009`, `4d13d671`, `c0c2ddff`),
  all titled "Regenerate S3 Studio WebUI bundle", and the `embed-s3-studio.yml`
  "Commit regenerated bundle" step only ever `git add`s those two paths — strong
  support. **49-ahead NOT verifiable with the available read tools:** `list_commits`
  and PR commit/file lists are capped at 30 results and the base is never reached.
  WS7 recorded the remote #97 branch as 48 per-file commits, which is consistent
  with ~49 but is not proof. Treat "49 ahead" as **unverified-but-plausible**.
- "#93 runtime abort, #94 audio compiler, #95 persistent upload retry heads are
  ancestors of #97. #87, #88 and #90 are their stacked predecessors. Do not merge
  individually… #84, #85 and #89 are already merged to main" — **verified in
  substance, mechanism corrected:** heads `0078ac26` (#93), `d9646c77` (#94),
  `6b71a07c` (#95) are all present in main's history, so they are ancestors of #97
  **via its base** (`866a9a16`), i.e. they reached main through PR #96
  (`fix/chamber-audit-integration`, merged 2026-12-03), not through #97's own commits
  (#97's first 30 commits are all AUD-C01/H02/H06/H12/H13/H18/H19/H24/C07).
  The "do not merge individually" conclusion stands and is agreed.
- "Website #99 is 46 commits behind main; #96 is 215 behind" — **not verified by me**
  (not checked; no bearing on the integration sequence proposed here).
- "Website #101 … all four existing workflows passed" — **correct:** 8/8 check runs
  success on #101 (incl. `validate-studio`, `browser`, `static-smoke`).
- "#102 compiles three supplied productions in RAM; fourth intentionally refused due
  to five P4 ambience clips" — **true only on the HIGHs base** (see §2 item 14).
- Emergency row ("Older clear-recovery branch is ancestor of main, not additional
  work") — **does not cover Muse WS1 at all**: WS1's persistent-latch/NC-loop work
  is local-only and was invisible to this GitHub-only review. Do not treat it as a
  verdict on WS1.
- STOMP / FastLED / OTA rows — context/flags only; no code on either side. FastLED
  migration remains undone everywhere (see §2 item 20).

---

## 2. Muse-vs-ChatGPT comparison table

Verdicts: **duplicate** (same fix/coverage in both) · **conflict** (both touch the same
thing differently — manual resolution required) · **superseded** (one side already
contains / replaces the other — do not redo) · **incomplete** (claimed but no evidence,
or unfinished) · **independent** (only one side touches it; no overlap).

| # | Item | Muse evidence | ChatGPT evidence | Verdict |
|---|---|---|---|---|
| 1 | Director ESP-NOW bounded retry + sequencing (AUD-C01) | #97: `EspNowTransport.h` retry loop, `sendRetries`/`sendCallbackFailures` counters, same-sequence retry (verified in file at `muse/audit-highs-firmware`); commits `2f24c7bb`, `2f7a2802`, `eaf0a025` | #98: test-only harness repair + bounded-retry/same-sequence/no-replay assertions; `host-checks` green | **Independent** (complementary: firmware vs test repair — not a duplicate) |
| 2 | Director emergency-command handling (safety bypass of stuck callback; safety-clearance ownership) | #97: `sendCommand()` safety bypass (`if (safety) { lastSendOk = true; return true; }`); `EMERGENCY:CLEAR` uses P4 app ACK, never the radio callback (verified in file) | #98: assertions "Rejected safety retries preserve the earlier outstanding callback", "Safety submission preserves ownership of the older missing normal callback" | **Independent** (complementary: test pins behaviour #97 implements) |
| 3 | P4 runtime abort on in-show dependency/delivery failure (AUD-H03, PR #93) | In main via PR #96 (head `0078ac26` found in main history); #97 also carries abort logic | #99 register: "#93 head is ancestor of #97" (true via base — see §1.4) | **Superseded** — do NOT merge #93 individually; already in main |
| 4 | Audio compilation / path validation (AUD-F09/F11, PR #94; AUD-H02/H19 in #97) | In main via PR #96 (head `d9646c77` in main history); #97: deploy-time audio validation, atomic `PLAY:<file>:VOL=<n>` | #99 register: ancestry note only; no new code | **Superseded** — do NOT merge #94 individually; already in main |
| 5 | Persistent SHDO upload retries without duplicating chunks (AUD-F21, PR #95) | In main via PR #96 (head `6b71a07c` in main history) | #99 register: ancestry note only; no new code | **Superseded** — do NOT merge #95 individually; already in main |
| 6 | Emergency latch persistence + GPIO25 NC loop (WS1) | Local only, branch `muse/round3-emergency-firmware` @ `cdd4c1a`, 32 files: new `protocol/showduino_emergency_latch.h`, `src/EmergencyLatchStore.{h,cpp}` (NVS), `BoardConfig.h` asserted level LOW→HIGH, `ShowRuntimeOwner.h` invalidation flag, 682 PASS host suite (53 new latch checks). No bench test passed | No code. #99 emergency row does not address it (GitHub-only review) | **Independent** (Muse-only). **Preserve verbatim** — see §4 |
| 7 | H24 remote pause/resume (WS2) | Local only, branch `muse/round3-h24-firmware` @ `299d007`: audio-node pixel freeze, lamp flame-phase continuity (C3+S3), MOSFET show-clock, boundary re-anchor, emergency overrides pause. Also fixed a real bug: **two identical `pixelEngineEmergency()` definitions in `firmware/shared-pixel/ShowduinoPixelEngine.cpp` meant the C3 Pixel Node sketch could not compile** on the Round 2 branch. 600 PASS host suite | No code. #99 lists "remote pause … limitations" only as a bench gate | **Independent** (Muse-only). Keep the duplicate-definition fix — it is a compile fix, not optional |
| 8 | M08 auto node reconciliation (WS3) | Local only, branch `muse/round3-m08-firmware` @ `ef1cbf2`: `protocol/showduino_node_reconcile.h` (~600 lines), 4 P4 link wirings, 5 node-side snapshot replies, 167-check host suite (600 PASS claimed) | No code. #99 gates mention MOSFET reconnect fail-off only | **Incomplete** (Muse-only, PARTIAL by its own report: node-side replies **uncompiled** on Arduino, **no bench test** passed) |
| 9 | Review of Muse firmware consolidation (audio compilation, runtime abort, persistent upload retries) | The consolidated work itself: HIGHs #97 + Round 2 integration `dd53caa` (599 PASS) | #99 register only — ancestry + gate findings, no code changes | **Independent** (verification/docs only; claims mostly verified in §1.4, except "49 ahead") |
| 10 | 336-vs-346 cue-count discrepancy (SUS-01 / B1) | Audit §4.2 B1 + §6 SUS-01: Director 336 transmitted vs Stage 346 received, HYPOTHESIS (HIGH), **which counters were compared is UNVERIFIED**. Mechanisms: different sources (most likely), duplicate delivery, expansion arithmetic (1 pixel clip = 1 authored cue but 11 compiled commands = exactly +10), limits ruled out. Settlement needs a bench log (Director `sent`, P4 `ACK:SHOW:TL:END:<n>`, SD hashes). Mitigations exist: #97 receipts/dedup, #98 same-sequence assertions, M08 dedup/epoch | #99 gate: "Indexed 336-cue upload with duplicates/missing receipts; P4-confirmed counts" — a bench gate, **not** a reproduction or a fix | **Incomplete** (open on both sides; neither workstream reproduces or closes SUS-01) |
| 11 | Studio regression wiring (lamp, pixel-line, supplied-productions suites in CI) | Manual `studio-validate.yml` (HIGHs version + 3 steps: AUD-H09 lamp, AUD-H21/H13 supplied-productions, AUD-H23 pixel-line) + WS6 Round 2 version (+ M29 step, validator steps — see §3) | #102: same 3 suites wired into `studio-firmware-upload-policy.test.cjs`, run by the existing `validate-studio` job; green 2026-12-07 | **Duplicate** (same 3 suites, different mechanism). If both land, the suites run twice — pick ONE mechanism at integration (§4 step 3) |
| 12 | P4 ambience export device-binding (explicit `p4-ambience` route, blank node ID) | Round 2 H10/H21: `compileAmbience()` (`studio-deploy.js:280`, routed :315–316); all four supplied productions RAM-deployable on the Round 2 base, incl. Time Machine's 5 ambience clips → 15 `AMBIENCE:` cues | #103: `toShdo` derives binding `nodeId: 'p4-ambience'` for explicit route + blank node ID; no guessed external route; no RAM allowlist widening. Test asserts `compileShdoForStage(implicitNodeDoc).ok === false` | **Conflict** (test-level, on rebase): the production-code change is complementary (fixes a binding gap Round 2 did not cover — blank nodeId previously yielded *no device at all*), but the `ok === false` assertion contradicts Round 2 behaviour, where ambience **does** compile for RAM deploy. The assertion must be updated at rebase; the round-trip assertions should still hold. Patch applies textually (same anchor lines at `studio-shdo-v2.test.cjs:129–136` on both bases) |
| 13 | Studio consolidation + S3 bundle regen (WS6) | Local only: website `muse/round3-studio-website` @ `0e707b4`, firmware `muse/round3-studio-firmware` @ `39186eb`: overlay 4 files → 1 (`js/audio_browser.js`), dead teal stylesheet removed, bundle regenerated build `7b7a9c1e5512` (52 assets) from website `041d20f`; M29 pixel counts honoured; Time Machine compact export fits (see item 14) | No code. #99: "overlay drift checker on #97" + gate "regenerate pinned approved Studio bundle" | **Conflict** (generated bundle): WS6's `WebAssets.generated.h` (11,619 changed lines) **will conflict** with main's 6 newer bundle regens. **Regenerate, never merge** the generated file (§4 step 5) |
| 14 | Time Machine re-export / persist limit + RAM-deploy of ambience | WS6 (Round 2 base): all 4 productions RAM-deployable via Studio; Time Machine plain-compact export 45,920 B **fits** the 48 KiB persist limit; canonical Studio Export-button file 69,403 B **does not fit** (cue-policy enrichment in `toShdo`); open decision (slim `toShdo` vs persist via compact file / RAM only). M21: 11 audio files still missing | #99: "#102 compiles three supplied productions in RAM; fourth intentionally refused due to five P4 ambience clips. Do not claim RAM support for ambience." | **Conflict** (apparent — resolved by base difference, must be recorded, not "fixed" by picking a side): #99's statement is true **only on the HIGHs base** (`03c060de`), where the RAM-deploy test asserts 3-of-4 and Time Machine fails on its 5 ambience clips. WS6's statement is true **on the Round 2 base** (`e132350`), where H10-deploy-half landed. After rebase onto Round 2, the 4-of-4 behaviour is the correct one |
| 15 | Cue-policy audit + remaining mediums/suspected (WS4: emergency signage never decorative; author upgrades preserved; M30, SUS-03, SUS-12, Round 2 regressions) | **Cancelled incomplete, no report.** Partial uncommitted work only: `round3/ws-policy/showduino.com`, 1 file modified, `js/showduino-cue-policy.js` (+104/−8), untested as a set. Firmware clone clean | Nothing | **Incomplete** (Muse-only, unfinished) |
| 16 | Validator integrated into all six Studio paths (WS5) | **Cancelled incomplete, no report.** Partial uncommitted work only: `round3/ws-validator/showduino.com`, 19 files modified + 7 new (`js/studio-validator.js`, `tests/studio-validator-integration.test.cjs`, 5 cue-class fixtures), untested as a set. Firmware clone: only rebuilt test binaries, no source change | Nothing (beyond #102 wiring existing tests into CI — different thing) | **Incomplete** (Muse-only, unfinished) |
| 17 | Documentation audit — 16 contradictions/gaps (3 HIGH, 8 MEDIUM, 5 LOW) | Findings only (`round3/reports/docs-audit.md`), no repo docs edited by WS7. Partially addressed in-branch since: D-01 + D-12 fixed by WS6 (pixel-default-policy, user manual); D-07 (emergency-node.md) + D-13 ("run/resume" wording, user manual + quick start) touched by WS1 — wording not line-verified here; **D-16 (GAP-004, `MANUAL_GAPS.md`) NOT touched by WS1** — still open. All other findings unfixed in any branch | #99 register (docs only, different document, GitHub-only view). No repo-doc fixes | **Incomplete** (mostly unfixed) + **Independent** (different docs) |
| 18 | Integration register itself | WS7 draft `round3/reports/github-integration-status.md` (local-only, predates ChatGPT's PRs) | #99 `docs/handover/PRE_MUSE_INTEGRATION_REGISTER_2026-12-07.md` (on GitHub, GitHub-only view, misses all local Round 3 work) | **Duplicate** (two registers covering the same ground from different bases). Reconcile into ONE register at integration (§4 step 9) |
| 19 | FastLED migration / STOMP / OTA | WS2 lamp tests run both FastLED backends; emergency pixels use RMT; no migration of addressable-LED paths done. STOMP untouched locally | #99 flags: legacy Adafruit includes still in shared-pixel, Audio, C3 Lamp, MOSFET, optional S3 Lamp and Director paths; STOMP #83 is a stale isolated prototype (4 ahead / 101 behind main), README uses legacy NeoPixel; OTA: Comms self-OTA only, `setInsecure` TLS, no signed manifest | **Independent** (open on both sides; no code either side). Do NOT bulk-merge any stale FastLED foundation branch; do NOT touch the dedicated emergency output without validation |

**Headline counts (19 rows, item 20 is not a row): duplicates 2 (#11, #18) · conflicts 3
(#12, #13, #14) · superseded 3 (#3, #4, #5) · incomplete 5 (#8, #10, #15, #16, #17) ·
independent 6 (#1, #2, #6, #7, #9, #19).**

### 2.1 What ChatGPT's review did NOT see (GitHub-only blind spots)
- All five Round 3 workstream branches (WS1/WS2/WS3/WS6 + WS7 drafts) — local only,
  never pushed. In particular the entire WS1 emergency-latch/NC-loop change and the
  WS2 duplicate-`pixelEngineEmergency()` compile fix.
- The Round 2 integration branches (`dd53caa` / `e132350`) — local only. This is why
  #99's Time Machine / ambience statements describe the older HIGHs behaviour.
- The uncommitted WS4/WS5 partial work and the dirty `round2/integration-firmware`
  worktree (which **deletes** the M08 reconcile files and modifies node links against
  branch `ef1cbf2` — see HANDOVER.md §4 item 1; the committed `ef1cbf2` branch is the
  safe reference, the worktree state must be decided explicitly, never assumed).
- The 336-vs-346 bench setup (no bench logs exist anywhere in the workspace).

---

## 3. Workflow-file comparison — 4 manual files vs current main vs PR #102

Current main verified live (blob SHAs match WS7's 2026-12-04 record exactly — **none of
the four has landed anywhere**). Local clone `~/workspace/showduino-review/repo` is
stale (Nov 30): its `p4-stage-engine-build.yml` matches GitHub main exactly, but its
`embed-s3-studio.yml` (87 lines) and `shdo-host-tests.yml` (41 lines) are older than
GitHub main's versions (110 / 50 lines — canonical-checkout steps were added after
Nov 30). GitHub main is authoritative below.

| # | Manual file (from `round3/manual-workflow-files/`) | On current main? | Covered by PR #102? | Verdict |
|---|---|---|---|---|
| 1 | `showduino.com/.github/workflows/studio-validate.yml` — 252 lines. HIGHs-branch version of the website `Studio Validate` workflow + 3 new test steps: lamp authoring (AUD-H09), supplied productions RAM-deployable (AUD-H21/H13), pixel line single physical strip (AUD-H23) | **No.** Main still has the old 244-line version (blob `c1151e4e`), without the 3 steps | **Functionally YES, file NO.** #102 wires the *same 3 suites* into `tests/studio-firmware-upload-policy.test.cjs`, which main's `studio-validate.yml` already runs (line 109). `validate-studio` green 2026-12-07. The file itself is still absent | **Covered in effect by #102 once #102 merges — do not also apply the manual file** (suites would run twice). ⚠️ The manual file is **stale vs the Round 2 integration version**, which additionally has validator steps (V01–V23 + limits drift check pinned to `5979b7cb`), the M29 pixel-count step (added by WS6), the L05 import-deploy-limit step, and `tools/shdo-validator/**` trigger paths. At integration use the Round 2 version + #102 wiring, not the manual file |
| 2 | `new_showduino/.github/workflows/p4-stage-engine-build.yml` — 77 lines. **This file IS the AUD-H20 fix:** replaces the dead ESP-IDF build (paths `stage-engine/esp32-p4/**` that never existed) with an arduino-cli build of `firmware/stage-engine-p4/` (pinned core 3.3.12, same FQBN/flags as the known-green job in `active-arduino-builds.yml`) | **No.** Main still has the dead 48-line ESP-IDF version (blob `58aeee1c`) — wrong paths, `idf.py build` of an Arduino sketch that has no `CMakeLists.txt` | **No** — #102 is website-only | **STILL MISSING.** Manual install still required (or a coordinator decision on the alternative: PR #92 proposes *deleting* the dead workflow and relying on `active-arduino-builds.yml`, which already compiles the P4 — that is a different resolution of H20, not the same file). Until one of these lands, there is **no dedicated P4 Stage Engine compile proof** in CI |
| 3 | `new_showduino/.github/workflows/embed-s3-studio.yml` — 112 lines. Adds the AUD-C07 overlay drift check (`check_overlay_drift.py` against canonical website Studio) and moves the canonical checkout pin from the stale pre-merge `f8f9b925` to `main` | **No.** Main still has the old 110-line version (blob `3b3a7fc0`): conditional pin `f8f9b925`-or-`main`, **no drift-check step** | **No** | **STILL MISSING.** Manual install still required. Note the manual version's drift check must be run against the Round 3 overlay state (now 1 file, `js/audio_browser.js`) and the Round 2 validator pin `5979b7cb` moves to `main` at integration |
| 4 | `new_showduino/.github/workflows/shdo-host-tests.yml` — 51 lines. Widens trigger paths from the single `web/studio-v4-overlay/js/studio-deploy.js` to `web/studio-v4-overlay/**` and moves the canonical Studio checkout pin from `f8f9b925` to `main` | **No.** Main still has the old 50-line version (blob `5f2884a5`): single-file trigger path, pin `f8f9b925` | **No** | **STILL MISSING.** Manual install still required. Note the Round 2 version additionally carries validator steps pinned to `1bd4c12` — move to `main` at integration |

**Workflow headline: 3 of 4 manual files still missing** (all three firmware files:
`p4-stage-engine-build.yml`, `embed-s3-studio.yml`, `shdo-host-tests.yml`). The website
file is functionally covered by PR #102 but the file itself is absent and stale — do not
apply it as-is. The GitHub App still lacks the `workflows` permission (403, known since
2026-12-02; one feature request already filed — do not re-file). The manual pack +
`INSTRUCTIONS.md` remain the only route for the three firmware files.

---

## 4. Proposed integration sequence (with conflict flags)

**Do not merge anything yet.** Order matters; each step re-runs the affected suites
before the next begins. No force-push anywhere; no merge into main without Toby.

| Step | Action | Why / conflict flags |
|---|---|---|
| 0 | **Snapshot the bench baseline first.** Record board profiles, firmware checksums, rollback images and SD backups for all 8 targets (Director, P4, S3 Comms, Audio, Pixel, MOSFET, Lamp, Emergency). Decide explicitly on the dirty `round2/integration-firmware` worktree (it deletes the M08 files) — committed branch `ef1cbf2` is the reference; do not assume the worktree state | Protects the known-working bench firmware; the worktree state is a live trap |
| 1 | **Install the 3 manual firmware workflow files** on branch `muse/audit-highs-firmware` via github.com (pack + `INSTRUCTIONS.md`), or take an explicit coordinator decision on the PR #92 alternative for the P4 build file. Verify the three checks appear and run on PR #97 | ⚠️ **BLOCKER for compile proof.** Without these, no CI build of the P4 Stage Engine and no drift check exist on any integration branch. Do not repeat the #97 H20 overstatement |
| 2 | **Merge ChatGPT #98 into #97's branch** (`chatgpt/muse-director-retry-tests-20261207` → `muse/audit-highs-firmware`). Test-only, 1 file, `host-checks` green. Re-run #97 CI to full green (17/17) | Fixes #97's single failing check. No firmware change; no conflict with WS1/WS2/WS3 (different files) |
| 3 | **Merge ChatGPT #102 + #103 into #101's branch** (`chatgpt/*` → `muse/audit-highs-website`). Both green. **Do NOT apply manual `studio-validate.yml`** — #102 already covers its 3 steps; applying both would run the suites twice | ⚠️ #103's `ok === false` assertion is HIGHs-base behaviour — flag it now, fix at step 5. #102's wired suites change meaning on rebase (3-of-4 → 4-of-4, item 14) — expect the test file to change, not to fail silently |
| 4 | **Merge the HIGHs PRs: #97 (firmware), then #101 (website), into main** — only after steps 1–3 are green. Both are drafts: mark ready for review first. Order between them does not matter (different repos) | #97's body correction (H20/C07 NOT in PR until workflows land) is already in place — verify it is still accurate after step 1 |
| 5 | **Rebase the Round 2 integration branches onto the new mains** (`dd53caa` → firmware main, `e132350` → website main). Resolve: validator CI pins `5979b7cb` / `1bd4c12` → `main`; M29 manual wording; **regenerate the S3 bundle from the approved website SHA — do not merge `WebAssets.generated.h`**; **update #103's `ok === false` assertion** to Round 2 ambience behaviour (ambience compiles for RAM deploy) and confirm the round-trip assertions still hold; confirm #102's wired RAM-deploy test now asserts 4-of-4 | ⚠️ **Highest false-conflict risk.** The bundle regen and the #103 assertion are the two places a naive rebase silently does the wrong thing |
| 6 | **Integrate Round 3 firmware branches one at a time, suites after each, in this order:** WS1 emergency (`cdd4c1a`) → WS2 H24 (`299d007`) → WS3 M08 (`ef1cbf2`) → WS6 firmware (`39186eb`) | ⚠️ **WS1 first and preserved verbatim:** `protocol/showduino_emergency_latch.h`, `src/EmergencyLatchStore.{h,cpp}`, `BoardConfig.h` NC level, `ShowRuntimeOwner.h` invalidation flag, `EmergencyInput` loop wording. **Shared files needing manual merge care:** `docs/pause-resume-protocol.md` + `run_tests.sh` (WS1+WS2), `ShowduinoStageEngineP4.ino` + `run_tests.sh` (WS1+WS3), `run_tests.sh` (all three). WS2's duplicate-`pixelEngineEmergency()` fix must be kept. WS6's `WebAssets.generated.h` must be **regenerated, not merged** (item 13). Bench-gate WS1 before flashing: B-EMG-NC-2 (no momentary NO button on GPIO25) — wrong wiring + new firmware = permanent emergency |
| 7 | **Integrate Round 3 website branch WS6** (`0e707b4`) onto the Round 2 website integration. Combine `studio-validate.yml` as: Round 2 version + M29 step (already in WS6) + #102 wiring (already in from step 3). Do not re-add the manual file's 3 steps | Duplicate-execution trap (item 11) |
| 8 | **Finish WS4 and WS5** (or take an explicit founder/coordinator decision to defer them). WS4: start from uncommitted `js/showduino-cue-policy.js` (+104/−8); WS5: start from uncommitted `round3/ws-validator/` work (19 modified + 7 new files). Both need test runs as a set before they count | Incomplete scope (items 15, 16). The candidate is not complete without them or a recorded deferral |
| 9 | **Reconcile the two registers into ONE `INTEGRATION_REGISTER.md`** (WS7 local draft + ChatGPT #99), apply the docs-audit findings (D-01/D-12 done in WS6; D-07/D-13 in WS1 — verify wording line-by-line; D-16 GAP-004 still open; the rest unfixed), and record the base-difference resolutions (items 12, 14) so the next reader does not re-litigate them | Duplicate registers (item 18); stale #99 claims otherwise persist |
| 10 | **Assemble the release candidate** (manifest for all 8 targets, restructured 12-phase bench checklist, final audio inventory), then **bench in phase order — emergency verification before any live-output performance**. M21 stays blocked until Toby supplies the 11 real Time Machine audio files (or measured durations). No flashing without bench review; no merge to main without Toby | Nothing is bench-verified anywhere yet; verdict remains NOT READY for live show |

**Must NOT be merged (yet / individually):** #93, #94, #95, #87, #88, #90 (already in
main via #96 — merging them individually risks conflicts for zero gain); website #99
(46 behind main per #99, unverified here) and #96 (215 behind) — reconcile remaining
deltas against #101 only, never overwrite main with old branch contents; #83 STOMP
(stale prototype, FastLED review + pin verification first); #77 Director V1.1 (keep off
the critical path); WS4/WS5 until finished and tested; the dirty
`round2/integration-firmware` worktree state; any branch containing a merged (not
regenerated) `WebAssets.generated.h`.

**Must be PRESERVED during integration:** WS1's emergency pixel line
(`emergencyPixelsSetWhite()` GPIO24 RMT + `showPixelsOnEmergency(true)` GPIO23,
unconditional, before any audio attempt); the NC-loop polarity (`BoardConfig.h`
asserted level HIGH = loop open = emergency); the NVS latch store; the working bench
firmware snapshot from step 0; Toby's branches (incl. `feature/director-v1.1-evolution`).

---

## 5. Top 3 integration risks

1. **Emergency authority is local-only and unbench-tested.** WS1's persistent latch +
   NC-loop change exists only on a local branch ChatGPT never saw; it shares
   `ShowRuntimeOwner.h` / `.ino` / `pause-resume-protocol.md` / `run_tests.sh` with
   #97, WS2 and WS3. A careless rebase or auto-resolved merge could silently drop
   the latch, flip the GPIO25 polarity back, or restore the old "clear-then-resume"
   rule. Worse, if the installed GPIO25 wiring is still a momentary NO button, the
   new firmware sits in permanent emergency. Mitigation: WS1 first, files preserved
   verbatim, bench B-EMG-NC-1/2/3 before any flash.
2. **Generated-bundle + missing-workflow trap.** Main has moved 6 bundle-regen commits
   past #97's base; WS6's bundle conflicts on rebase; the 3 firmware workflow files
   are still missing, so there is currently **no CI proof that the P4 sketch compiles**
   on any integration branch. Merging without steps 1 and 5 repeats the exact H20
   overstatement PR #97's body was corrected for.
3. **Base-drift false conflicts (HIGHs vs Round 2).** #102/#103 were built on the
   pre-Round-2 HIGHs branches. #103's `ok === false` test assertion and #99's
   "fourth production refused / do not claim RAM support for ambience" both contradict
   Round 2 behaviour, where ambience RAM-deploy is intentional and all four
   productions deploy. A naive merge would either fail tests or silently re-impose
   the old refusal. Both must be resolved explicitly at the step-5 rebase.

---

## 6. What I could NOT verify (explicit gaps)

- **"49 commits ahead"** (PR #99): unverifiable with the reviewed read tools —
  `list_commits` and PR commit/file lists cap at 30 results and never reach the base.
  **"6 behind" is verified** (count + all six messages "Regenerate S3 Studio WebUI
  bundle" + the embed workflow only ever commits `WebAssets.generated.h` and
  `last-build.json`). Per-commit file lists for the 6 main commits were not exposed
  by any reviewed read tool — the "only generated files" half rests on the workflow
  mechanism + messages, not on per-commit file inspection.
- **PR #97 totals:** API first pages return 30 files / 30 commits; WS7 recorded
  48 files / 48 commits (2026-12-04). The difference is consistent with the 30-result
  pagination cap, but the true totals were not established here.
- **PR #102 "log confirms all three actually executed":** check-run success verified;
  the CI log lines themselves were not re-read (no log-read tool in the reviewed set).
- **PR #99's "Website #99 is 46 commits behind main; #96 is 215 behind":** not checked.
- **PR #99's "seven original workflows passed" on #97:** does not match the current
  17 check runs (16 success + `host-checks` failure); the counting basis is unknown.
- **Workstream claims are worker-reported, not independently re-run here:** WS1 682
  PASS, WS2 600 PASS, WS3 600 PASS (incl. 167-check suite), WS6 48/48 website +
  599 firmware PASS. I verified the *files and diffs* exist as described (branch
  heads, file lists, line counts) but did **not** re-run any test suite. No bench
  test has passed anywhere; no Arduino compile was available.
- **WS1 doc fixes (D-07/D-13 wording):** the files were touched per the diff, but the
  corrected wording was not line-verified in this task.
- **The "336-vs-346" bench figures:** no bench log exists in the workspace, so which
  counters produced 336/346 cannot be established (audit SUS-01, still open).
- **Local clone staleness:** `~/workspace/showduino-review/repo` is main `94af311`
  (2026-11-30). All "current main" statements above come from live GitHub reads, not
  that clone. The manual-workflow-file comparisons were done against both (local
  clone + live main) and agree except for the two files noted in §3.
- **No live-browser work was done** (subagent limitation): nothing here required it;
  the manual workflow install still needs Toby (or an agent with browser access) on
  github.com, and the saved GitHub login must not be retried.

---

## 7. Sources

- Local: `~/workspace/showduino-review/HANDOVER.md`,
  `~/workspace/showduino-review/round3/reports/{ws-emergency,ws-h24,ws-m08,ws-studio,docs-audit,github-integration-status,audio-inventory}.md`,
  `~/workspace/showduino-review/round3/manual-workflow-files/INSTRUCTIONS.md` + 4 files,
  `~/workspace/showduino-review/SHDO_AUDIT.md` (§4.2 B1, §6 SUS-01),
  local clones `round3/ws-{emergency,h24,m08,studio,policy,validator}/` (`git diff --stat`,
  `git log`, `git status`), `~/workspace/showduino-review/repo/.github/workflows/`.
- GitHub (connector, read-only, 2026-12-07 ~23:00 GMT): `list_pull_requests` (both
  repos, open), `pull_request_read` get/get_files/get_commits/get_diff/get_check_runs
  for firmware #97/#98/#99 and website #101/#102/#103, `list_commits` (main, both
  repos; `muse/audit-highs-firmware`), `get_file_contents` for the 4 workflow files
  on main (both repos), `EspNowTransport.h` at `muse/audit-highs-firmware`,
  `tests/studio-ram-deploy-supplied-productions.test.cjs` at `muse/audit-highs-website`,
  `docs/handover/PRE_MUSE_INTEGRATION_REGISTER_2026-12-07.md` at its branch,
  `js/studio-package.js` at `muse/audit-highs-website`.
