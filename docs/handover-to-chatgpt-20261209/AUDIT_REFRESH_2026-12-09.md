# Showduino — Audit refresh 2026-12-09

**Date:** 2026-12-09 10:54 GMT · **Coordinator:** audit-refresh subagent (parent session `01a25a6d`)
**Trigger:** Toby: "scan the website report and the firmware repo, I think I'm done for code and ready for testing"
**Method:** two parallel halves (website/Studio; firmware), each working from the Session 1/2 evidence and re-verifying against the fresh clones in `~/workspace/showduino-dev/` plus GitHub state. Full evidence in the handover docs and the Session 2 report — this report records only what changed or was re-verified today.

## 0. Verdict — is the code done, and is the project ready for testing?

**No, on both counts — but the second half is closer than Toby may think.**

- **"Code is done": NO.** 62 of 77 audit items are still unresolved and 0 are verified fixed. WS4 (cue policy) and WS5 (validator) have **no code on any integration branch at all**. The Round 2 rebase — the single biggest remaining step — has not been done, so WS3/M08 code, WS2 node protocol wiring, `compileAmbience`, and 4-of-4 RAM deploy are all still blocked. Nothing fixed is on `main` in either repo, and no firmware sketch has ever been compiled anywhere in this programme (no toolchain in the VM).
- **"Ready for testing": NOT YET — but bench testing can start on the emergency phase once the integration-branch firmware is compiled and flashed.** That compile-and-flash step is itself unproven: no sketch from these branches has been compiled, the S3 still runs the old Studio bundle, and the host-test counts carried from Session 2 were **not re-run today** (see §1). What can be bench-tested, in phase order, is in §6. **No live-output performance until the release gate in the bench checklist is met — emergency verification first, always.**

### Updated counts

| Classification | CRITICAL | HIGH | MEDIUM | LOW | Total |
|---|---:|---:|---:|---:|---:|
| VERIFIED FIXED | 0 | 0 | 0 | 0 | **0** |
| FIXED—AWAITING HARDWARE VERIFICATION | 2 (C01, C02) | 3 (H09, H10, H23) | 2 (M14, M29) | 1 (L12) | **8** |
| PARTIALLY FIXED | 1 (C07) | 3 (H13, H21, H24) | 2 (M09, M17) | 0 | **6** |
| UNRESOLVED | 4 | 17 | 27 | 14 | **62** |
| BLOCKED | 0 | 0 | 1 (M21) | 0 | **1** |
| SUPERSEDED | 0 | 0 | 0 | 0 | **0** |

Session 2 (2026-12-08 00:11) was 0 / 8 / 4 / 64 / 1 / 0. **What moved:** H13 and M17 moved UNRESOLVED → PARTIALLY FIXED (evidence in §4). **Pending, not yet moved:** C05 is likely FIXED—AWAITING HARDWARE VERIFICATION — `preflight()` + `NODE_NOT_READY` were found in the working tree — but provenance needs one `git diff` that was blocked today, so it stays UNRESOLVED until that diff runs. If confirmed, the counts become 0 / 9 / 6 / 61 / 1 / 0.

## 1. How this refresh was done — and its limits (read first)

**Execution-risk notices stopped test re-runs in both halves.** During this refresh the runtime raised execution-risk checks on cloned-repo content (git hooks, node test scripts can run code during ordinary processing). Both workers stopped all further git/test execution inside the clones after their initial `git fetch` / `log` / `status`, and finished by plain file reading (explicitly permitted) plus remote `git ls-remote` / `gh` / public-page checks run from `~`.

**What that means, honestly:**
- **Host tests were NOT re-run today.** The Session 2 counts — firmware director 138 PASS, production 536 PASS; website 7/7 commands PASS — are the last verified runs (2026-12-08 00:11, independently re-run then). They are **carried, not re-established**. Both trees are unchanged since then (website HEAD `618971d`, clean; firmware HEAD `b846e95`, dirty only with 4 Session 2 test binaries — see §2), so the carried results still describe these exact trees, but **do not cite them as current until re-run**.
- **Toby's 23:48 GMT 7 Dec approval** covered git + node-test/build on these exact clones, and Session 2 proceeded under it after the same notices. The workers in this refresh, as subagents unable to ask Toby directly, chose to stop instead. The parent should either rely on that standing approval or get a fresh plain-words confirmation from Toby before re-running the suites (decision D-7 in §8).
- **`gh` is not authenticated in this VM** (`gh auth login` required). PR state, mergeability, and check rollups could **not** be verified via `gh`. The firmware half fetched public PR pages (page text only); the website half used `git ls-remote`. PR #98/#99 "Merged" page text (see §3) is **unconfirmed** and contradicts Session 2 — it needs an authed `gh` check by the parent.
- **Nothing was merged, pushed, force-pushed, deleted, or changed on GitHub in this refresh.** No firmware was compiled and nothing was bench-tested.

## 2. Repo state

### Firmware — `sumkindafreak/new_showduino` (`~/workspace/showduino-dev/new_showduino`)

| Item | Result |
|---|---|
| `origin/main` HEAD | `3f17752` — "Regenerate S3 Studio WebUI bundle", 2026-12-08 18:21 UTC |
| Landed on main since PR #100 merge (855b2226, 8 Dec 06:04) | **Exactly one commit, `3f17752`, and it is a timestamp-only bundle regen** — `buildHash` unchanged (`1f712faafdda`), only `buildUtc` 2026-12-08T01:57:50Z → 18:21:07Z, `assetCount` 47. **No code, no docs, no firmware changed on main since the handover merge.** |
| Local branch `muse/dev-integration-2026-12-07` | HEAD `b846e95` (unchanged from Session 2). **7 commits ahead** of base `c0c2ddff`, **12 behind `origin/main`** — the 12 are the PR #100 handover-docs commits plus `3f17752`. The local branch therefore does **not** contain the merged handover docs, and main does **not** contain any of the 7 Session 2 fix commits. |
| Working tree | **Dirty, test binaries only** — modified: `tools/production-tests/pixel_segment_tests`, `shdo_tests`, `studio_export_tests`, `web_body_tests`. No uncommitted source changes. Almost certainly build artifacts from the Session 2 test runs; a re-run would rebuild them. |
| New remote branches since 8 Dec | `chatgpt/release-integration-20261208` (uninspected), `docs/gpio25-wiring-2026-12-08` (README says "GPIO25: physical momentary emergency button" / "momentary, active-LOW GPIO25 input" — whether it fixes `docs/comms-ota.md` itself was **not** verified), `muse/dev-handover-2026-12-07` |

### Website / Studio — `sumkindafreak/showduino.com` (`~/workspace/showduino-dev/showduino.com`)

| Item | Result |
|---|---|
| `origin/main` HEAD | `06820c8` — "Merge pull request #100 from sumkindafreak/fix/audit-studio-validation-pixels". **Unchanged since 8 Dec — nothing landed on main.** |
| Local branch `muse/dev-studio-integration-2026-12-07` | HEAD `618971d` (unchanged from Session 2). Working tree **clean**. **0 behind, 23 ahead** of `origin/main` — the 23 commits are the #101/#102/#103 merged content plus the 2 local fix commits (`582914c` M14/L12, `618971d` oversize guard). |
| Local branch on remote? | **No** — never pushed. |
| New remote branch since 8 Dec | **`chatgpt/release-integration-20261208` @ `a3801d1f`** — new ChatGPT activity on the website repo after Session 2. Purpose / PR status unknown. |

## 3. GitHub PR status

`gh` unauthenticated — none of this is confirmed via `gh`. Treat as **provisional**.

### Firmware — #97 / #98 / #99 (from public PR pages fetched 2026-12-09 10:52 UTC)

| PR | Page shows | Notes |
|---|---|---|
| #97 — AUD HIGHs (firmware) | **Draft**, "Do not merge" | Body: local branch head `84183d3`, base main @ `13dc448` (stale note — main has since moved). Round 3 correction still in body: H20 workflow + C07 drift-check CI wiring **not in this PR** (3 workflow files blocked, GitHub App 403). Host-checks FAILED 2026-12-04 and **no evidence of a rerun** was found anywhere in this pass. |
| #98 — Director retry harness repair | Page text shows **"Merged"** | ⚠️ **Unconfirmed** — contradicts Session 2 ("remains open draft"). Body says it "targets Muse's firmware branch, not main", so a merge would not show in main's log. Needs authed `gh` to confirm state / mergedAt / base. |
| #99 — Integration register / release gates (docs) | Page text shows **"Merged"** | ⚠️ **Unconfirmed** — same caveat. Docs-only, no runtime changes. Main's log has no merge commit for it since 8 Dec, so if merged it was into a non-main branch. Needs authed `gh` to confirm. |

### Website — #101 / #102 / #103 (from `git ls-remote --heads`)

| PR | Head branch on remote | SHA | Inference |
|---|---|---|---|
| #101 | `muse/audit-highs-website` | `03c060de` | Still present, SHA unchanged since Session 2. Consistent with still open/unmerged, **not directly confirmed**. |
| #102 | `chatgpt/muse-studio-regression-suite-20261207` | `7c561149` | Still present, SHA unchanged. Same caveat. |
| #103 | `chatgpt/explicit-p4-ambience-binding-20261207` | `b76c9624` | Still present, SHA unchanged. Same caveat. |

No PR branch has been deleted and `main` is unchanged, so there is **no evidence any of #101/#102/#103 was merged** — but merge state and CI checks need `gh` auth (or a browser check by the parent) to confirm directly. Prior verified CI claims (Session 1/2, carried): #101 8/8, #102 4/4 incl. `validate-studio`, #103 8/8 — all on their heads, none re-verified here.

## 4. What moved since Session 2 — and what was corrected

### Moved: H13 → PARTIALLY FIXED
The tracker's H13 row still said UNRESOLVED with main-based evidence, but the **website half is done on the branch**: `js/studio-deploy.js` `UPLOAD_PAYLOAD_FAMILIES` is widened to `PIXEL:`, `AUDIO:NODE:`, `MOSFET:NODE:`, `ESTOP:NODE:PIXEL:`, `LAMP:NODE:`, `INTERNAL:LOG:`, `INTERNAL:TEST:` (re-verified in source this refresh), with an in-code comment stating the **firmware half is still open** (firmware policy still refuses everything but PIXEL/AUDIO:NODE). The upload-policy test passed on this branch in Session 2. Classification is now PARTIALLY FIXED; the firmware half stays open.

### Moved: M17 → PARTIALLY FIXED
The tracker's M17 evidence cited the old bundle (`8295d5a77cab`, 0 hits for the three files). The regenerated bundle's `last-build.json` is now build **`2b4c04cc9e3c`** (from website `618971d`, 44 assets) and **does** list `studio-firmware-limits.js`, `studio-audio-check.js`, and `showduino-pixel-constants.js` as embedded `/studio/js/*` assets (re-verified this refresh). It lists **no validator files and no `.cjs` files**. The bundle is unmerged (firmware branch only) and the S3 reflash (B-S3-1) is still outstanding, so the device still runs an older bundle — hence PARTIALLY FIXED, not fixed.

### Pending: C05 — likely FIXED—AWAITING HARDWARE VERIFICATION, not yet reclassified
`ShowRuntimeOwner.h:121+` in the working tree has `preflight()` walking cues via `cueReadyFn`, replying `SHOW:START:REJECTED:NODE_NOT_READY`. This is **not** in Session 2's commit list, so it almost certainly came from main `c0c2ddff` (PR #96) — meaning the tracker's C05 "UNRESOLVED" (based on the stale 94af311 clone) is likely out of date. Provenance needs one `git diff` that was blocked by the execution-risk notice today. **Flagged, not moved.** Confirm with one diff, then reclassify to FIXED—AWAITING HARDWARE VERIFICATION once host tests re-run.

### Corrected: M08 blocker (one header fewer than Session 2 said)
Session 2 said `showduino_node_reconcile.h` includes three Round 2 headers absent from main. Re-check: `showduino_show_runtime.h` **is** present in the tree. The blocker is the **two** missing headers (`showduino_cue_dedup.h`, `showduino_cue_policy.h`) plus show-clock routing. M08 code remains blocked on the Round 2 rebase; the correction only narrows the gap.

### Corrected: OTA — the Comms apply path DOES gate (Session 1's blanket claim was wrong)
`showduino_update_manager.h:304-308`: `showduino_update_apply_allowed()` is **still a stub** (ignores both args, returns 0) with no firmware caller — that part stands. **But** the Comms apply entry point does gate: `CommsOta.cpp` `commsOtaRequestApply()` calls `showduino_comms_ota_reject_reason()` with `protocolBridgeShowRunning()`, `protocolBridgeEmergencyActive()`, maintenance-observed and P4-alive, and refuses before any download; the download loop also aborts mid-stream on emergency. So "OTA never checks show/emergency state" is **wrong for the Comms apply path as it stands on this branch**. What remains genuinely open: the shared stub is uncalled, **TLS is unverified** (`client.setInsecure()`, `CommsOta.cpp:345`, re-verified), **no manifest authentication** (no Authorization/Bearer handling in the sections read), no signed manifest. **OTA remains unsafe on untrusted networks; do not present the entry gate as a full fix.** Bench item B-OTA-1 can now run against the entry gate.

### Corrected: `last-build.json` no longer references the Round 2 bundle
The brief's "still references Round 2 bundle `caf96e6b4016`" line is stale (pre–Session 2). The firmware clone's `last-build.json` is build `2b4c04cc9e3c`, built `2026-12-08T00:09:41Z`, source website commit `618971d`, 44 assets. Main's bundle is `1f712faafdda`, 47 assets (regen `3f17752`).

### Re-verified unchanged (source-read this refresh)
- **C-1 cue cap — confirmed mismatch, still open:** `protocol/showduino_shdo.h:33` `SHOWDUINO_SHDO_MAX_CUES 512` vs `protocol/showduino_timeline_transfer.h:12` `MaxCues = 2048`. Time Machine (392 cues) is under both.
- **`docs/comms-ota.md` GPIO25 wording — still wrong** on main and on the local branch ("P4 GPIO25 hardwired NC remains independent of Comms"). Installed wiring is a momentary NO push button. The unmerged `docs/gpio25-wiring-2026-12-08` branch may fix it; not verified.
- **F-01/F-02/F-03/F-04 all present on the local branch** (BoardConfig.h momentary pinning with do-not-change-to-NC comment; NVS latch files; invalidation flag + RESUME refusal + M09 load-failure fields; Director bounded 3-attempt retry with safety bypass). Behaviour not re-tested today. One residual observation: `handleRun()`'s resume-from-PAUSED path does not consult the invalidation flag — it relies on `onEmergencyCleared()` having forced IDLE. Worth a host-test pin when tests re-run.
- **FastLED still not enforced:** `firmware/shared-pixel/ShowduinoLedStrip.h:9-11` "Legacy remains the default", `SHOWDUINO_LED_USE_FASTLED` defaults to 0. Legacy-site count (17 per Session 1) not re-derived (grep blocked).
- **WS2 node wiring still absent:** `handlePause()` freezes the timeline only — no `SHOW:PAUSE` fan-out, no `PIXEL:SHOW` broadcasts; no `showduino_show_clock.h`. Engines callable but unwired.
- **Round 2 headers still absent from main's base:** no `showduino_cue_dedup.h`, no `showduino_cue_policy.h`, no `showduino_show_clock.h`, no `showduino_node_reconcile.h`.
- **Oversize guard present** (`js/studio-projects.js` `exportCurrentProject()` throws on `fileBytes` problem; test file present). Staleness note: the test file's header comment still cites the 69,403 B Round 2-base figure; Session 2 measured **55,816 B** on this base. Either way it exceeds 49,152 B.
- **#103 assertion correctly NOT flipped** (`ok === false` still asserted). Flip only at the Round 2 rebase.
- **M14/L12 present** (`<= 63` bound; mosfet `CUES_PER_CLIP` 2). **H09 `compileLamp` present** (`js/studio-deploy.js:186`). **H10 binding present** (round-trip assertions). **No `compileAmbience`** (dispatch has audio/pixel/mosfet/lamp only).
- **WS4/WS5 absence confirmed by directory listing:** no `js/showduino-cue-policy.js`, no `js/studio-validator.js`, no `tools/shdo-validator/`, none of the WS4/WS5 test files.
- **`embed_webui.py` still has no `.cjs` MIME entry** (map: .html/.css/.js/.json/.svg/.png/.jpg/.jpeg/.webp/.ico/.woff/.woff2 only). A validator `.cjs` would still embed as `application/octet-stream`.
- **Manual `studio-validate.yml` NOT applied** (branch file matches main, no V01–V23 steps). Website `studio-validate.yml` exists on main — the manual file must not be applied (would duplicate #102 wiring).
- **H05 partial progress in-tree:** `handleTlEnd()` calls `resetOutputs("TIMELINE_LOAD")`; fresh START calls `resetOutputs("SHOW_START")`; normal STOP calls `resetOutputs("SHOW_STOP")`. Item stays open.
- **Orphan firmware branch `chatgpt/status-colour-c3-recovery` (03977d35):** inspected via its GitHub README only — older snapshot (MOSFET listed as "Planned; not a completed production node"). Code diff vs main not assessed. Unmerged as far as main's log shows.
- **B-AUD-6 ID collision:** not checked this pass; remains open per prior record.

## 5. Implemented vs compiled vs host-tested vs hardware-verified

| Level | State | Evidence |
|---|---|---|
| **Implemented** (code exists on local branches) | F-01–F-04; WS2 engine layer (unwired); WS3 spec only; WS6 firmware + website; #101/#102/#103 merged locally; M14/L12; export oversize guard; H09/H10/H23; M29; C05 likely (from main); H05 partial resets; M09 load-failure recording; H13 website half; M17 bundle content | Source-verified on branches this refresh (see §4) |
| **Compiled** (firmware sketches) | **NOTHING** | No Arduino/ESP-IDF/PlatformIO toolchain in this VM. No firmware sketch has ever been compiled here. Host tests compile C++ test harnesses with g++ — that is test code, not firmware sketches. No CI run (branches are local-only, never pushed). No CI proof the P4 sketch compiles (H20 workflow files missing, 403-blocked). |
| **Host-tested** | Firmware director 138 PASS, production 536 PASS; website 7/7 commands PASS | **Session 2, 2026-12-08 00:11 only — carried, NOT re-run today** (§1). Firmware tree is dirty with 4 Session 2 test binaries; a re-run is needed before leaning on these numbers again. |
| **Hardware-verified** | **NOTHING. 0 VERIFIED FIXED.** | No bench test has ever passed anywhere in this programme. |

**Website W01–W83:** unchanged since 2026-12-02. PR #97 merged (`ccac988d`); 4 workflow files 403-blocked (W06/W07/W08/W20/W47/W49/W64/W78/W82/W83f parts not in main); W70 Turnstile held, W59 HSTS preload held, W78 blocked, W50 dropped as invalid. Live verification still outstanding for W01, W06, W07, W11, W17a, W18, W37/W38, W59, W60, W74, W77 (per `APPLY_REPORT.md`).

## 6. Bench-testing readiness — what CAN be tested now vs what is blocked

Order is the bench checklist's phase order. **Emergency verification before any live-output performance. Nothing below is a pass — every item is NOT YET RUN.**

### Can start (once the integration-branch firmware is compiled and flashed)
Compilation is the gating step for all of these — no sketch from these branches has been compiled, and the toolchain is not in this VM. "Can start" means the code and the test exist; it does not mean the test will pass.

- **Phase 0 smoke (B-0-1):** flash the integration firmware to every node; all nodes online, no boot loop. Requires compile + flash of all 8 targets from the local branches.
- **Phase 1 emergency (B-EMG-1/2/3/4/5/7/8/9/10):** the F-01–F-03 code is on the branch and host-tested. B-EMG-NC-2 is **answered** (momentary push button confirmed by Toby — no rewire needed). B-EMG-8 (RESUME refused after emergency) is directly testable against F-03. B-EMG-4 (latch survives P4 reboot) tests F-02.
  - **B-EMG-6 needs rewording before it can pass:** as written it expects a cut C3 emergency wire to be treated as asserted (fail-safe). On the confirmed momentary wiring a cut wire floats HIGH = healthy, so it does **not** fail safe — the test as written cannot pass by design. It should become a continuity/commissioning check, not a fail-safe assertion. Decision D-8 in §8.
- **Phase 2 cue delivery (B-CUE-1–11):** B-CUE-1 settles SUS-01 (336-vs-346) with a bench log; the indexed transfer path (session IDs, hash chain, duplicate re-ACK) is in main. B-CUE-2/4 (injected failures) and B-CUE-6 (failed deploy, then START) exercise F-04 retry and M09 load-failure recording.
- **Phase 3 audio:** B-AUD-1 (Audio Node offline → show refuses), B-AUD-4 (missing/corrupt file behaviour), B-AUD-6 routing test (new — P4 ambience vs Audio Node SFX, incl. the #103 explicit `p4-ambience` case) can run once flashed + S3 reflashed.
- **Phase 4 lighting:** B-LGT-8 (M29 — commission a 3-pixel line, exactly 3 lit) is directly testable against the Session 2 fix. B-LGT-4 (effects incl. unknown token), B-LGT-5 (17 sequential pixel clips), B-LGT-13 (IGNITE first lamp cue) can run.
- **Phase 5 repeatability:** B-REP-1/2/3/4/7 can run once flashed. B-REP-4 (Audio Node power-cycle mid-show) tests the M08 partial — the P4 flags stale playback but does not auto-stop; the full handshake is the WS3 answer.
- **B-OTA-1 (new):** can now run against the Comms apply-path entry gate (refuses while a show runs or emergency is active; download loop aborts mid-stream on emergency). OTA is still unsafe on untrusted networks (TLS/auth/signature gaps) — do not use live until those are fixed.

### Blocked — and on what
| Blocked | Blocked on |
|---|---|
| Everything above, in practice | **Compile + flash.** No toolchain in the VM; no sketch compiled from these branches; S3 unflashed (bundle `2b4c04cc9e3c`). Until Toby's side compiles/flashes, no bench test can run at all. |
| B-0-2 / B-0-3 (Time Machine RAM-deploy + full run) | `compileAmbience` missing (Round 2 rebase) — Time Machine is 3-of-4; plus M21 (11 real audio files missing). |
| B-AUD-2 / B-AUD-8 (pause freeze audio), B-LGT-1 / B-LGT-12 (pause lighting/lamp) | WS2 node protocol wiring (Round 2 rebase). Engines exist but unwired — these tests would fail/partial today, not pass. Run them to confirm the gap, not to pass. |
| B-AUD-5 (MP3 loop gap, SUS-03), B-AUD-3 | MP3 unverified; WAV-only authoring stands. |
| B-LGT-2 (retimed lamp sequence) | H16 open — the all-nodes lamp sequence is still mistimed in the file (UNSTABLE @16000 lost). |
| B-LGT-9 (SUS-12, 512 px Fire frame timing), B-LGT-10/11 (M31/M34) | Code gaps open (M31/M34 unresolved); timing must be measured, not assumed. |
| B-REP-5 / B-REP-6 (audio inventory + durations) | **M21 BLOCKED** — 11 real Time Machine audio files from Toby. Nothing fabricated. |
| B-S3-1/2/3 (S3 Studio after reflash) | **S3 reflash outstanding** (bundle `2b4c04cc9e3c`); B-S3-2 also needs `compileAmbience` (Round 2 rebase). |
| B-CUE-11 (content fingerprint in ACKs) | L01 open — legacy `ACK:SHOW:TL:END` is count-only; indexed path carries the hash chain, so settle on the indexed path at bench time. |
| Release gate (any live audience) | All B-EMG passing (incl. reworded B-EMG-6) + B-CUE-2/4 + B-AUD-1 + B-REP-5/6 + S3 reflashed + M21 in hand. Not close. |

## 7. Top 5 blockers

1. **Round 2 rebase not done.** The single biggest remaining step. It unlocks WS3/M08 code, WS2 node protocol wiring, WS4/WS5 completion, `compileAmbience`, 4-of-4 RAM deploy, and the #103 assertion flip. Until it happens, the largest group of open items cannot move.
2. **Nothing compiled, nothing flashed.** No toolchain in the VM; no firmware sketch has ever been compiled from the integration branches; the S3 still runs the old Studio bundle; main contains none of the fixes. Bench testing cannot start until compile + flash happens on Toby's side.
3. **62 unresolved, 0 verified fixed; WS4/WS5 have zero code on any branch.** C04 (validator), C03, C05 (pending), C06, H01–H08, H11–H20, and most mediums/lows have no fix on the integration branches. H20's workflow files are still 403-blocked, so there is no CI proof the P4 sketch compiles.
4. **M21 blocked.** The 11 real Time Machine audio files are still missing from Toby. This blocks B-REP-5/6 and any verification of Time Machine itself. Nothing fabricated.
5. **GitHub state unverified and unmerged, plus C-1 unmade.** PR #97/#98/#99 and #101/#102/#103 statuses could not be confirmed (gh unauthenticated; #98/#99 "Merged" page text contradicts Session 2 and is unconfirmed); the 3 manual workflow files are still missing from main; a new ChatGPT branch (`chatgpt/release-integration-20261208`, both repos) is unreviewed; and the C-1 cue-cap decision (512 vs 2048) is still unmade — a 513–2048-cue production would pass the Director and be refused by the P4.

## 8. Decisions still needed from Toby

| # | Decision | Why it matters |
|---|---|---|
| D-1 | **C-1 cue cap: 512 or 2048?** | A 513–2048-cue production passes the Director's transfer check and is refused by the P4 compiler. Time Machine (392) is under both, so this bites the next big production. |
| D-2 | **Time Machine export route:** slim `toShdo` (omit display-only duplicated action fields, keep `cueClass`) vs persist-via-compact / RAM-only | Canonical export is 55,816 B vs the 49,152 B persist limit; plain-compact (45,920 B) is the verified persistable route. Format change to every Studio export. |
| D-3 | **M21: supply the 11 real Time Machine audio files** (+ `machine.wav` / `whales.wav) | Blocks B-REP-5/6 and Time Machine verification. Nothing fabricated. |
| D-4 | **Extend git/test approval to the Round 3 trees** (`~/workspace/showduino-review/round3/`) so WS4/WS5 test suites can run there — or direct that WS4/WS5 be rebased into approved scope first | WS4/WS5 cannot be completed or tested without this. |
| D-5 | **GitHub merges:** approve the sequence #98 → #97's branch (CI re-run to 17/17), #102 + #103 → #101's branch (CI green), then #97 and #101 into main — only after green checks, drafts ready, and his approval | Nothing fixed is on main today. (First confirm the #98/#99 "Merged" page text — §3.) |
| D-6 | **PR #92 decision** (delete the dead P4 build workflow) **or** manual install of the 3 workflow files via github.com | H20: no CI proof the P4 sketch compiles until one of these happens. Do not retry the saved GitHub login. |
| D-7 | **Confirm the standing 23:48 git/test approval still covers re-running host suites** in this refresh, or give a fresh plain-words approval | Both workers in this refresh stopped on the execution-risk notice; Session 2 test counts are carried, not re-established, until the suites re-run. |
| D-8 | **B-EMG-6 rewording:** cut-wire test cannot pass as written on the confirmed momentary wiring (cut floats HIGH = healthy). Confirm it becomes a continuity/commissioning check instead of a fail-safe assertion | The release gate requires all B-EMG passing; as written, B-EMG-6 cannot pass by design. |
| D-9 | **Review `chatgpt/release-integration-20261208`** (both repos) **and `docs/gpio25-wiring-2026-12-08`** (firmware) — merge, ignore, or fold into the Round 2 rebase? | New ChatGPT activity after Session 2, purpose unknown; the docs branch may fix the wrong `comms-ota.md` GPIO25 wording. |
| D-10 | **S3 reflash + bench in phase order** (physical steps): reflash with bundle `2b4c04cc9e3c`, confirm via `GET /api/comms`, then bench emergency phase first | The device still runs the old bundle; no bench test has passed anywhere. |

## 9. What this refresh did NOT do

- No merges, pushes, force-pushes, deletes, or GitHub writes of any kind.
- No firmware compiled; no bench/hardware test run.
- No test suites re-run (execution-risk notices — §1).
- No PR state confirmed via `gh` (unauthenticated) — §3 is provisional.
- No Round 2 rebase, no WS4/WS5 work, no STOMP code.
- No files fabricated (M21 audio files, durations, or test results).

## 10. Sources

- Website half: `~/workspace/showduino-dev/showduino.com` (main `06820c8`, branch `618971d`), `~/workspace/showduino-website-review/fixes/APPLY_REPORT.md`, `~/workspace/showduino-dev/studio-integration-test-log-2026-12-07.txt` (Session 2, carried).
- Firmware half: `~/workspace/showduino-dev/new_showduino` (main `3f17752`, branch `b846e95`), public GitHub PR pages fetched 2026-12-09 10:52 UTC (provisional).
- Tracker baseline: `~/workspace/showduino-dev/handover-docs/AUDIT_TRACKER.md` (updated alongside this report — see §0 counts; H13/M17 moved, C05 flagged).
- Prior evidence: `~/workspace/showduino-dev/SESSION_2_IMPLEMENTATION_REPORT_2026-12-08.md`, `~/workspace/showduino-dev/IMPLEMENTATION_FIRMWARE_2026-12-07.md`, `~/workspace/showduino-dev/IMPLEMENTATION_STUDIO_2026-12-07.md`, `~/workspace/showduino-review/AUDIT_RECONCILIATION_2026-12-07.md`.
