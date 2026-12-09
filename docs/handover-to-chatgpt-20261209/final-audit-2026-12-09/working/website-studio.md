# Showduino — Final audit 2026-12-09: Website / Studio half

**Date:** 2026-12-09 · **Auditor:** Studio/website auditor (parent session `01a25a76`)
**Scope:** website/Studio repo `sumkindafreak/showduino.com` + website audit material ONLY.
**Repos/trees examined (read-only):** `~/workspace/showduino-dev/showduino.com`
(checkout `muse/dev-studio-integration-2026-12-07` @ `618971d`),
`~/workspace/showduino-review/round3/` (WS4/WS5/WS6 trees, read-only),
`~/workspace/showduino-dev/new_showduino/tools/embed-webui/` + `web/studio-v4-overlay/`
(bundle + WS6 evidence only), `~/workspace/showduino-dev/handover-docs/AUDIT_TRACKER.md`,
`~/workspace/showduino-dev/AUDIT_REFRESH_2026-12-09.md`,
`~/workspace/showduino-dev/SESSION_2_IMPLEMENTATION_REPORT_2026-12-08.md`,
`~/workspace/showduino-dev/IMPLEMENTATION_STUDIO_2026-12-07.md`,
`~/workspace/showduino-website-review/fixes/APPLY_REPORT.md`.
**Verdict: NOT READY.** Nothing fixed is on `main`; the integration branch is
local-only, unpushed, with no CI run; host tests were **not** re-run in this
audit (see §0). WS4/WS5 have no code on any GitHub branch.

## 0. Method and limits — read first

1. **Execution-risk notices stopped git/test execution.** The runtime raised
   execution-risk notices on the briefing material and on cloned-repo reads
   (git hooks / node test scripts can run code during ordinary processing).
   Per the task's binding rules I stopped that step immediately and continued
   with **plain file viewing only** (`muse.read` directory listings and file
   reads) plus two remote checks run from `~` (not inside any clone):
   `git ls-remote --heads` (one call, exit 0) and public GitHub PR pages via
   `browser.open` / `browser.search`.
2. **No `git log`, `git diff`, `git status`, checkout, or test run was executed
   inside either clone in this audit.** Branch bases, ahead/behind counts and
   diff stats that need `git log/diff` are therefore marked
   **not derivable in this pass**; where a figure is given it is cited from
   the Session 2 report / refresh report / `.git/logs/HEAD` (plain-text reflog
   file, read directly) or from `ls-remote` + PR pages.
3. **`gh` is not authenticated in this VM.** PR merge state, mergeability and
   CI check rollups could **not** be confirmed via `gh`. PR status below rests
   on public PR page text (crawled 2026-12-09 11:03 UTC) and `ls-remote`.
4. **Host tests were NOT re-run.** The brief authorises re-runs on the clones
   in `~/workspace/showduino-dev/`, but the runtime notice requires a
   plain-words go-ahead from the user, and as a subagent I cannot ask Toby
   directly. The Session 2 results are **carried, not re-established** (§6).
   The parent should confirm the standing 23:48 GMT 7 Dec approval still
   covers re-runs (refresh decision D-7) or get a fresh plain-words approval.
5. **Nothing was merged, pushed, force-pushed, deleted, or changed on GitHub.**
   No firmware compiled; no bench test run; no file in `round3/` executed.
6. **Tree unchanged since Session 2.** Website local branch HEAD verified
   today via `.git/refs/heads/muse/dev-studio-integration-2026-12-07`:
   `618971dc9549a96ef008f979befc40064ab15ac8`. Main verified via
   `.git/refs/heads/main`: `06820c8fffb48cf96aacbdb8554bfefb3f3b595f`.
   `ls-remote` 2026-12-09: `main` still `06820c8`, all three PR branches still
   present at unchanged SHAs.

## 1. Branch inventory

### 1.1 Remote branches — `git ls-remote --heads`, 2026-12-09 (run from `~`)

**128 remote branches** on `sumkindafreak/showduino.com`. Full SHA list is the
`ls-remote` output; the table below covers every branch relevant to the audit.
**No `round2/*` and no `round3/*` branch exists on the GitHub remote.** The
Round 2 integration base (`round2/integration-website @ e132350`, cited in the
tracker) and the Round 3 workstream trees exist **only** as local directory
copies under `~/workspace/showduino-review/round3/` — they were never pushed
to GitHub (or have been deleted); their SHAs do not appear in `ls-remote`.

| Branch | Remote HEAD | Purpose / evidence | Merge readiness |
|---|---|---|---|
| `main` | `06820c8` | Merge PR #100 (`fix/audit-studio-validation-pixels`). Unchanged since 8 Dec. | — (live branch) |
| `muse/dev-studio-integration-2026-12-07` | **not on remote** (local only) | Session 2 integration branch. HEAD `618971d`. `.git/logs/HEAD` (read directly): cloned from main `06820c8`, merges `be16c9d` (#101), `cea668e` (#102), `e70ebd5` (#103), commits `582914c` (M14/L12), `618971d` (oversize guard). 23 ahead of main per refresh (not re-derived — no `git log` permitted). | **Closest to ready, not ready.** Local merges clean, Session 2 host tests 7/7 (carried, §6). Never pushed, no CI run on GitHub, tests not re-run today, needs Toby approval + a PR. Do not merge the local branch directly; the GitHub sequence is #101 → #102 → #103 → main, then re-apply the two local fix commits. |
| `muse/audit-highs-website` | `03c060de` | PR #101 head. HIGHs Studio fixes (H09/H13/H21/H23/H06/H19). | Draft, open (§2). Not mergeable as-is: new tests not wired into CI (see §2); needs the manual `studio-validate.yml` or #102's wiring + green CI + Toby approval. |
| `chatgpt/muse-studio-regression-suite-20261207` | `7c561149` | PR #102 head. Test-only: wires 3 regression suites into the upload-policy test. | Open draft (§2). Mergeable **into #101's branch only**, after #101. Test-only, no production code. |
| `chatgpt/explicit-p4-ambience-binding-20261207` | `b76c9624` | PR #103 head. Explicit `p4-ambience` binding + round-trip tests. | Open (inferred, §2). Production fix needed; `ok === false` assertion must NOT be flipped until the Round 2 rebase. |
| `chatgpt/release-integration-20261208` | `a3801d1f` | **New since Session 2.** Purpose / PR status **unknown**. No PR page surfaced in search; no local copy in this workspace; content unreviewed. | **Unknown — do not merge, do not ignore blindly.** Needs a fetch + diff (approved scope) or an authed `gh` check by the parent. Same branch name exists on the firmware repo (twin). |
| `muse/website-fixes-w01-w83` | `6c0cdd84` | PR #97 head. W01–W83 website fixes; **merged 2 Dec** (`ccac988d`). Tip unchanged since. | **Superseded.** Branch is stale history; do not re-merge. Its 4 workflow files are a separate story (§4.10). |
| `fix/audit-studio-validation-pixels` | `d663431` | PR #100 head. **Merged** — main HEAD `06820c8` is its merge commit. | Merged. Done. |
| `fix/audit-studio-compiler` | `2fc965db` | Website PR #99 per IMPLEMENTATION_STUDIO §2 (46 behind main at the time). Must not be merged; reconcile deltas against #101 only. | **Do not merge.** Stale. |
| `chatgpt/configurable-showduino-target` | `02814463` | Older ChatGPT branch; purpose not assessed in this pass. | Unknown / stale. Not part of any current PR sequence. |
| `chatgpt/fix-build-show-controls` | `37a2f1da` | Older ChatGPT branch; purpose not assessed in this pass. | Unknown / stale. |
| `develop` | `2be299a3` | Long-lived `develop` (= `feature/mobile-timeline-overhaul` SHA). Predates the audit; not the integration line. | Stale / superseded by main. |
| `release-v1` | `fbc77c7a` | Old release branch. | Stale. |
| All other branches (~110) | — | `agent/*`, `copilot/*` (15), `feature/*` (~25), `fix/*` (~20), `w001–w005/*`, `repair/*`, `docs/*`, `studio/*`, `hauntsync-*`, `launch/*`, `media/*`, `site/*`, `tmp-do-not-use`, `congenial-broccoli`, `sumkindafreak-patch-1`, etc. All pre-December work, none referenced by any current PR, audit item, or workstream report. | Not individually assessed (no `git log/diff` permitted). No evidence any of them carries audit-fix code; the tracker already records that the fix code lives on the #101/#102/#103 branches, the local integration branch, and the Round 2/3 local trees — not on these. Treat as stale unless a future pass diffs one specifically. |

**Local branches in the clone** (from `.git/refs/heads`, read directly): only
`main` (`06820c8`) and `muse/dev-studio-integration-2026-12-07` (`618971d`).
The #101/#102/#103 remote branches exist in the clone only as
`refs/remotes/origin/*` entries in `.git/packed-refs` (clone-time snapshot);
they were fetched for the Session 2 merges, whose SHAs are recorded in
`.git/logs/HEAD` (§1.1).

### 1.2 Duplicates, conflicts, superseded work

- **#101 vs `fix/audit-studio-compiler` (#99) vs `fix/audit-studio-validation-pixels` (#100, merged):** #100 is on main. #99 is stale and must not be merged (IMPLEMENTATION_STUDIO §2.4). #101 is the live HIGHs line; no duplicate HIGHs implementation exists elsewhere on GitHub.
- **#102 vs manual `studio-validate.yml`:** duplicate wiring — see §2 and §4.10. #102's mechanism is the single wiring; the manual file must not be applied.
- **`chatgpt/release-integration-20261208` vs the integration branch:** unknown
  overlap. It may duplicate, conflict with, or extend the Session 2 merges.
  It cannot be assessed without fetching it. Flagged as the top unknown.
- **Round 2 base vs integration branch:** the Round 2 website tree
  (`e132350`, with `tools/shdo-validator/`, `js/showduino-cue-policy.js`,
  `compileAmbience`, cue-class stamping) exists only locally in `round3/`.
  The integration branch is a **different base** (main + #101/#102/#103) and
  does **not** contain any Round 2 code. The Round 2 rebase is still the
  single biggest remaining step.
- **WS6 overlay convergence vs Round 3 `ws-studio` tree:** the ws-studio tree
  converged more overlay files against its Round 2 base, but those deletions
  were **not** ported to this tree — see the correction in §4.7.

## 2. PRs #101 / #102 / #103 — status with evidence

| PR | Status (evidence) | Head branch / SHA | CI (carried, not re-verified) |
|---|---|---|---|
| #101 — AUD HIGHs (website): lamp authoring, upload envelope, pixel line, RAM-deployable productions | **OPEN DRAFT, unmerged.** PR page fetched 2026-12-09 11:03 UTC: title page shows "Draft — audit HIGHs fixes, website half. Base main @ 06820c8". Body: "Do not merge." `ls-remote`: branch still present at `03c060de`; main unchanged at `06820c8`. | `muse/audit-highs-website` @ `03c060de` | Body claims 8/8 CI success and "37/37 PASS on the branch (34 pre-existing + 3 new)" as a **local** run. Body also states the 3 new tests are **NOT wired into CI on this PR** because the updated `studio-validate.yml` could not be pushed (403). Not re-verified (gh unauthenticated). |
| #102 — Test-only: run all Muse deployment regressions in Studio Validate | **OPEN, unmerged.** PR page fetched 2026-12-09 11:03 UTC: search index status "open"; body: "Parent #101 remains draft and unmerged. CI and firmware/bench parity are still required". Cloudflare Pages preview deploys succeeded 2026-12-07 (comments on the page, head `7c56114`). `ls-remote`: branch still present at `7c561149`; main unchanged. | `chatgpt/muse-studio-regression-suite-20261207` @ `7c561149` | Body/register claim 4/4 incl. `validate-studio` (carried). Not re-verified. |
| #103 — Explicit P4 ambience binding | **OPEN (inferred), unmerged — PR page not fetched.** No #103 page surfaced in search; `gh` unauthenticated so the page could not be pulled directly. Evidence against merge: `ls-remote` branch still present at `b76c9624` (unchanged since Session 2); main unchanged at `06820c8` (no merge commit for it in main's log as recorded in the refresh); #101 (its base) is still draft/unmerged, and #103 targets #101's branch, so it cannot be on main. **Merge state needs an authed `gh` check to confirm directly.** | `chatgpt/explicit-p4-ambience-binding-20261207` @ `b76c9624` | Register claim 8/8 CI (carried). Not re-verified. |

**Dependency that still bites:** #102's three new tests exist only on #101's
branch, so they run nowhere on main until #101 lands; on #101 itself they are
not wired into CI until either the manual `studio-validate.yml` lands (blocked
— see §4.10, and it would duplicate #102's wiring) or #102 merges into #101's
branch. The Session 2 local merge is the only place all three suites run
together, and only as a local `node` run (§6).

**#103 assertion:** `tests/studio-shdo-v2.test.cjs` on the integration branch
still asserts `ShowduinoDeploy.compileShdoForStage(implicitNodeDoc).ok === false`
("Do not widen the RAM deployment policy") — **re-verified in source today**.
Correctly NOT flipped: on this base there is no `compileAmbience`, so the
assertion is true. Flip only at the Round 2 rebase, with the H10/H21 comment.

**Stale-body note:** PR #101's body says "local branch head 84c7251", but
`ls-remote` gives `03c060de`. The same `84c7251` appears in
`round3/manual-workflow-files/INSTRUCTIONS.md` (2026-12-04). The branch was
re-pushed after the body was written; the body is stale on the head SHA. The
current remote head is `03c060de`.

## 3. Studio/website-side reconciliation of the 77-item audit

Classifications (per the final-audit brief):
**VERIFIED FIXED** (hardware confirmed) · **IMPLEMENTED — firmware compilation
confirmed** · **IMPLEMENTED — host tests passed** · **IMPLEMENTED — awaiting
compilation** · **PARTIALLY IMPLEMENTED** · **UNRESOLVED — coding required** ·
**BLOCKED — external dependency** · **SUPERSEDED** · **DUPLICATE** ·
**OPTIONAL — not required for initial release**.

Notes on counting: the tally below covers the **48 items with a
Studio/website component**. The other 29 items are firmware/Director-side
(C01, C02, C03, C05, H01–H07, H20, H24, M02, M04–M09, M29, L02, L03, L06–L08,
L14, L15) and are not counted here; the firmware half of this audit covers
them. Where an item is split across Studio and firmware, the classification
is for the **Studio side only** and the firmware half is stated. No item is
VERIFIED FIXED (no bench test has ever passed). "Host tests passed" means the
Session 2 run at `618971d` (carried, §6), not a re-run.

### 3.1 Counts (Studio/website-side items only)

| Classification | Items | Total |
|---|---:|---:|
| VERIFIED FIXED | — | **0** |
| IMPLEMENTED — firmware compilation confirmed | — (no firmware compilation exists anywhere in this programme) | **0** |
| IMPLEMENTED — host tests passed | H09, H10, H15, H19, H23, L12, M14 | **7** |
| IMPLEMENTED — awaiting compilation | — | **0** |
| PARTIALLY IMPLEMENTED | C06, C07, H12, H13, H21, L04, M01, M11, M12, M15, M17, M18, M27 | **13** |
| UNRESOLVED — coding required | C04, H08, H11, H14, H16, H17, H18, M03, M10, M13, M16, M19, M20, M22, M23, M24, M28, M30, M32, M33, M34, L01, L05, L09, L10, L11, L13 | **27** |
| BLOCKED — external dependency | M21 (11 real Time Machine audio files from Toby) | **1** |
| SUPERSEDED / DUPLICATE / OPTIONAL | — | **0** |

Total Studio-side: 7 + 13 + 27 + 1 = **48**. (H14 is counted under
UNRESOLVED: the Studio-side cap of 512 is implemented, but the item as a
whole is unresolved because the 512-vs-2048 mismatch needs Toby's decision
C-1 — see the H14 row.)

### 3.2 Per-item reconciliation (Studio/website side)

**CRITICAL**

| ID | Classification (Studio side) | Evidence |
|---|---|---|
| C04 — Studio validator (`validateShdo`) | **UNRESOLVED — coding required** | `js/studio-package.js` `validateShdo()` (read today): schema/package/authority/safety/array checks + clip-type allow-list (`audio, pixel, mosfet, lamp, lighting, fx, test, log`; `relay/trigger/dmx/video/prop` rejected — the clip-type half is present) — but **no** V01–V23 rules, no size/file/cue-class checks, no delegation. No `js/studio-validator.js`, no `tools/shdo-validator/` on the integration branch (directory listings, §5.2). WS5 exists only in `round3/ws-validator/`, never run as a set. |
| C06 — Pixel segment allocation (website vs firmware) + limits test | **PARTIALLY IMPLEMENTED** | Limits-test half: `node tests/studio-firmware-limits.test.cjs` passed in Session 2 ("matches the firmware compiler on 24 exported shows", log re-read today). Allocation half still divergent: firmware `shdoAllocatePixelSlot()` is time-aware; Studio `allocatePixelSegments()` is static per-device (tracker; `js/showduino-pixel-authoring.js` not re-read line-by-line in this pass). |
| C07 — S3 Studio stale/diverged | **PARTIALLY IMPLEMENTED** | Bundle regenerated from this branch: `last-build.json` build `2b4c04cc9e3c`, 2026-12-08T00:09:41Z, source website commit `618971d`, 44 assets (re-read today, §4.7). **Unmerged** (firmware branch only) and **device reflash outstanding** (B-S3-1) — the S3 still runs an older bundle. |

**HIGH**

| ID | Classification (Studio side) | Evidence |
|---|---|---|
| H08 — MP3: Studio refuses, firmware accepts; picker accepts unplayable formats | **UNRESOLVED — coding required** | WAV-only authoring stands (tracker; `js/studio-sounds.js` WAV rule CI-checked per IMPLEMENTATION_STUDIO §3.5). Picker/format acceptance not re-verified in this pass; MP3 playback unverified on hardware (SUS-03). No code change on any branch. |
| H09 — Lamp authoring in Studio | **IMPLEMENTED — host tests passed** | `compileLamp` present at `js/studio-deploy.js:186` (read today): 29-token FX table mirroring firmware `showduino_lamp_node.h`, dispatched at the `lamp/lighting/fx` branch; `node tests/studio-lamp-authoring.test.cjs` passed in Session 2. Absent from main `06820c8`. Bench proof outstanding. |
| H10 — Ambience routing (website Studio) | **IMPLEMENTED — host tests passed** | #103 binding present in `js/studio-package.js` `deriveDevices()` (read today): explicit `p4-ambience` route + blank nodeId derives `nodeId: 'p4-ambience'`; round-trip assertions pass in `tests/studio-shdo-v2.test.cjs` (Session 2 log). Deploy half is H21: ambience clips still fail RAM deploy (no `compileAmbience`). Bench proof outstanding. |
| H11 — MOSFET compile divergence (Studio vs firmware) | **UNRESOLVED — coding required** | Studio `js/showduino-mosfet-authoring.js` dispatch exists; compile parity not verified in this pass (file not line-read). Firmware `shdoClampU32` fallback-vs-cap divergence stands per tracker; H11(a) sub-claim did not reproduce (tracker §7). |
| H12 — Audio fades/pan/rate silently dropped | **PARTIALLY IMPLEMENTED** | Studio side refuses loudly: `compileShdoForStage` errors on `fadeIn/fadeOut/pan/rate` (`js/studio-deploy.js`, read today) and `validateShdo` rejects them (`js/studio-package.js`, read today). Firmware `ShdoParams` still has no fade/pan/rate fields (firmware half). No dedicated Studio test assertion cited. |
| H13 — Upload policy blocks MOSFET + ESTOP-pixel RAM deploy | **PARTIALLY IMPLEMENTED** | Studio half done: `UPLOAD_PAYLOAD_FAMILIES` widened to `PIXEL:`, `AUDIO:NODE:`, `MOSFET:NODE:`, `ESTOP:NODE:PIXEL:`, `LAMP:NODE:`, `INTERNAL:LOG:`, `INTERNAL:TEST:` (`js/studio-deploy.js`, read today) with an in-code comment stating the firmware half is still open. **Firmware half open — re-verified today:** `protocol/showduino_web_timeline_upload_policy.h` `payloadFamilyAllowed()` accepts only `PIXEL:` and `AUDIO:NODE:`. A real RAM deploy of a MOSFET/ESTOP/lamp/log show will still be refused by the S3/P4. |
| H14 — Cue cap 2048 (Studio) vs 512 (firmware) | **UNRESOLVED — coding required** (decision C-1 open) | Studio cap 512 implemented and consistent with firmware: `TIMELINE_MAX_CUES = 512` (`js/studio-deploy.js:18`), `LIMITS.clips/cues 512` (`js/studio-firmware-limits.js`), both read today. Mismatch is against the **Director transfer cap 2048** (`protocol/showduino_timeline_transfer.h:12`, refresh §4). A 513–2048-cue production passes the Director and is refused by the P4/Studio. Needs Toby's decision on the authoritative cap. Time Machine (392) is under both. |
| H15 — `all-nodes-bench-test.shdo` has no `action` blocks | **IMPLEMENTED — host tests passed** (Studio side) | Studio now compiles it: `compileShdoForStage` builds `action.params` from `clip.params` when no `action` exists (`js/studio-deploy.js`, read today); `tests/studio-ram-deploy-supplied-productions.test.cjs` asserts all-nodes compiles to 45 commands and passes the envelope (Session 2 log). The upstream `.shdo` file itself still has no `action` blocks (fixture copy, unchanged). |
| H16 — All-nodes lamp sequence mistimed | **UNRESOLVED — coding required** | File-content issue (IGNITE @15000, UNSTABLE @16000 lost). Studio compiles it as authored; no retiming on any branch. |
| H17 — Time Machine "scene recovery" does not exist | **UNRESOLVED — coding required** | Recovery claim still in the file; `log` clips compile to `INTERNAL:LOG:` only (`compileLog` in `js/studio-deploy.js`, read today). No recovery metadata implementation. |
| H18 — Timeline upload failures (no retry/timeouts) | **UNRESOLVED — coding required** | `deployCurrentProject` posts upload commands sequentially with no retry (`js/studio-deploy.js` `postTimelineCommand` throws on failure, read today). No Studio retry; Director 2 s ACK wait unchanged (firmware half). |
| H19 — Audio manual vs timeline divergence | **IMPLEMENTED — host tests passed** (Studio side) | Atomic `AUDIO:NODE:PLAY|LOOP:<file>:VOL=<n>` with VOLUME+PLAY fallback when the atomic form exceeds 63 chars, plus per-clip `STOP:<file>` (`compileAudio`, read today); asserted in `tests/studio-shdo-v2.test.cjs` (H19 long-filename case, H06 per-clip STOP). Firmware two-send fragility / pre-emption gate is the firmware half. |
| H21 — No supplied production is RAM-deployable | **PARTIALLY IMPLEMENTED** | 3-of-4 on the branch: `tests/studio-ram-deploy-supplied-productions.test.cjs` asserts first-audio-test (3 commands), all-nodes (45), audio-dual-pixel-bench deployable; Time Machine fails **only** on its 5 ambience clips (`errors.length === 5`, 377 commands produced) — read in the test file today; Session 2 log confirms. 4-of-4 awaits `compileAmbience` (Round 2 rebase). Real-hardware deploy additionally needs the firmware upload-policy widening (H13). |
| H23 — Pixel "line" 1–32 is a Studio-only fiction | **IMPLEMENTED — host tests passed** | `PIXEL_LINE_MIN/MAX = 1`; imported lines 2–32 normalise to 1; legacy clips warn (`tests/studio-pixel-line.test.cjs`, read today; Session 2 log confirms pass). `compileShdoForStage` warns on `line !== 1` (`js/studio-deploy.js`, read today). Bench proof outstanding. |

**MEDIUM**

| ID | Classification (Studio side) | Evidence |
|---|---|---|
| M01 — Volume >100 silently becomes 100 | **PARTIALLY IMPLEMENTED** | Studio refuses: `validateShdo` requires integer volume 0–100; `compileAudio` clamps 0–100 (`js/studio-deploy.js`, `js/studio-package.js`, read today). Firmware `shdoClampU32` fallback semantics unchanged (firmware half). No dedicated Studio test assertion cited. |
| M03 — `/audio/play` existence on S3 UNVERIFIED | **UNRESOLVED — coding required** | `js/api.js` on the branch is still the old client (read today): `POST /audio/play`, `/audio/list`, `/status`, `/devices` — **no** `/api/system`, **no** `AUDIO:NODE:` transport, **no** `/api/studio-timeline`. WS6 kept it deliberately (overlay `js/api.js` is the S3's only working Studio audio transport — `overlay-differences.md`). The Round 3 website branch @ `041d20f` carrying the AUD-M03 fix is not in this workspace and not on the GitHub remote. `/audio/play` on the S3 still unverified. |
| M10 — Firmware more lenient than Studio in both directions | **UNRESOLVED — coding required** | Studio side verified today: `validateShdo` still never checks `project.id` charset (no `shdoIdOk` in `js/studio-package.js` as read). Firmware ignores `nodeAddressing`/`compatibility`/`tracks`/etc. (firmware half). |
| M11 — Pixel effects: firmware accepts any token, Studio rejects unknown | **PARTIALLY IMPLEMENTED** | Studio refuses unknown effects (`compilePixel`: `canonicalizeEffect` empty → error, `js/studio-deploy.js`, read today). Firmware `shdoEffectToken()` still passes unknown tokens through (firmware half). Node-side behaviour for unknown tokens unverified (SUS-07). |
| M12 — Pixel parameter defaults differ (firmware vs Studio) | **PARTIALLY IMPLEMENTED** | Compiler defaults now match firmware: `compilePixel` intensity 100 / randomness 0 (`js/studio-deploy.js`, read today). Studio model defaults (`js/shdo_model.js:139-140`, 80/70 per tracker) **not re-read** in this pass — not confirmed fixed. |
| M13 — `clip.command` raw-command path is firmware-only | **UNRESOLVED — coding required** | Studio never emits `clip.command`; a raw-command clip falls to the `compileShdoForStage` else-branch error (`js/studio-deploy.js`, read today). `validateShdo` skips type validation for `clip.command` ("validated by firmware"). |
| M14 — Studio test bound wrong (`<=100` vs real 63) | **IMPLEMENTED — host tests passed** | `tests/studio-shdo-v2.test.cjs:92` now `cmd.length <= 63` with the M14 comment (read today); Session 2 log confirms the suite passes. |
| M15 — `line`/`groupSize`/`markerOffset`/`segmentMode` have no runtime effect | **PARTIALLY IMPLEMENTED** | `line` half done via H23 (normalise to 1 + warn). `groupSize`/`markerOffset`/`segmentMode` still authored with no runtime effect; no handling in `compilePixel` (read today). |
| M16 — `project.version "2.0.0"` becomes firmware revision 2 | **UNRESOLVED — coding required** | Studio still emits `version: '2.0.0'` (`js/studio-package.js` `toShdo`, read today); firmware `strtoul` parses 2 (firmware half). |
| M17 — S3 Studio lacks P4 limits and audio checks | **PARTIALLY IMPLEMENTED** | Regenerated bundle `last-build.json` (build `2b4c04cc9e3c`, re-read today) lists `/studio/js/studio-firmware-limits.js`, `/studio/js/studio-audio-check.js`, `/studio/js/showduino-pixel-constants.js` as embedded assets. Bundle unmerged; **device reflash outstanding** — the S3 still runs the old bundle. |
| M18 — No track numbers; filename ≤47 chars | **PARTIALLY IMPLEMENTED** | Filename cap enforced Studio-side: `AUDIO_FILE_MAX = 63 - 'AUDIO:NODE:PLAY:'.length` (47) in `js/studio-firmware-limits.js`, checked in `inspect()` (read today). No track-number concept anywhere. |
| M19 — Audio-dual estop clip names contradict colours | **UNRESOLVED — coding required** | File-content issue in the fixture/production; no rename on any branch. |
| M20 — Audio-dual `.txt` deploy instruction misleading | **UNRESOLVED — coding required** | Instruction file unchanged; RAM deploy of ESTOP cues was refused at the time (H13/H21 now partially addressed Studio-side, but the `.txt` was not re-read or corrected). |
| M21 — Time Machine audio `durationMs` unverified vs real file lengths | **BLOCKED — external dependency** | 11 real files still missing from Toby; nothing fabricated (`round3/reports/audio-inventory.md` per tracker). Studio side: the export oversize guard now refuses Time Machine export (55,816 B vs 49,152 B — test, §4.6) and plain-compact 45,920 B remains the persistable route. The item itself cannot move without the files. |
| M22 — Parity fixture undeployable as a production | **UNRESOLVED — coding required** | Fixture `tests/fixtures/shdo-parity-canonical.shdo` present on the branch (listing read today); `devices: []` / missing `targetDeviceId` not re-verified in this pass; no fix on any branch. Do not "fix" without updating the parity regenerator/test. |
| M23 — Time Machine has no scenes / no `sceneId`/`cueId` | **UNRESOLVED — coding required** | File-content issue; `toShdo` canonicalises orphans into a Main Timeline scene (verified in `js/studio-package.js`), but the source file still has `"scenes": []` and no `sceneId`/`cueId` per tracker. |
| M24 — Studio e-stop test covers routing only | **UNRESOLVED — coding required** | `tests/studio-estop-node-pixels.test.cjs` exists on the branch (listing read today); test contents not re-read; recorded as routing-only, not safety behaviour. |
| M27 — Speed range mismatch (inspectors 1–1000, firmware 1–100) | **PARTIALLY IMPLEMENTED** | Compiler clamps speed 1–100 (`compilePixel`, `js/studio-deploy.js`, read today). Inspector range (`js/studio-v4.js:87`, 1–1000 per tracker) **not re-read** in this pass — not confirmed fixed. |
| M28 — Range validation gap when binding region undeclared/offline | **UNRESOLVED — coding required** | `compilePixel` range check skipped when `declaredCount === 0` (`if (declaredCount > 0 && ...)` in `js/studio-deploy.js`, read today) — same gap as firmware. |
| M30 — MOSFET `pulseMs` longer than clip duration silently truncated | **UNRESOLVED — coding required** | Firmware-side (`shdoCompileMosfet`). Studio authoring clamps `pulseMs` to 500 in its own test (`tests/studio-shdo-v2.test.cjs` `checkMosfet`, read today) — a different rule, not the firmware fix. Recorded Round-2 fix not on this branch. |
| M32 — Concurrent effects on same target resolve silently, last-wins | **UNRESOLVED — coding required** | Studio allocator is last-wins by design: overlapping clips get later slots, no refusal (`tests/studio-shdo-v2.test.cjs` overlap assertions, read today). No conflict detection on any branch. |
| M33 — Pixel global brightness persistent, invisible in Studio | **UNRESOLVED — coding required** | Studio authors only per-segment brightness (`compilePixel` `BRIGHTNESS:` per segment, read today). No global-brightness surface; no `resetPixelGlobalBrightness()` in website `js/api.js` (read today). |
| M34 — Lamp `SPD=`/`INT=`/`RAND=` never emitted by `.shdo` compiler | **UNRESOLVED — coding required** | Studio deliberately mirrors the firmware compiler: `compileLamp` comment states "SPD=/INT=/RAND= are NOT emitted … so Studio deploy keeps parity with the .shdo path" (`js/studio-deploy.js`, read today). The gap is in the firmware compiler; Studio parity is intentional, not a fix. |

**LOW**

| ID | Classification (Studio side) | Evidence |
|---|---|---|
| L01 — TL/LOAD success replies certify cue *count*, never content | **UNRESOLVED — coding required** | Director count-only ACK (firmware half). Studio deploy frames BEGIN/C/END with no content hash and verifies nothing on receipt (`js/studio-deploy.js`, read today). Round-2 FNV-1a fingerprint not on this branch. |
| L04 — Lamp invalid `nodeId` silently degrades to broadcast | **PARTIALLY IMPLEMENTED** | Studio mirrors the firmware fallback **with a warning** (`compileLamp`: invalid nodeId → bare `LAMP:NODE:` prefix + warning "cue broadcasts to all lamps", `js/studio-deploy.js`, read today). Firmware still degrades silently (firmware half). |
| L05 — Studio import accepts up to 5 MB vs P4 limit 48 KB | **UNRESOLVED — coding required** | `IMPORT_MAX_BYTES = 5 * 1048576` still in `js/studio-projects.js` (read today). No V01 import warning (WS5 not done). Export side is now guarded (§4.6); import side is not. |
| L09 — Stale metadata notes | **UNRESOLVED — coding required** | Time Machine / all-nodes notes still carry the stale claims per tracker; not corrected on any branch. |
| L10 — Time Machine `recovery-lamp-fx` clips silently change brightness | **UNRESOLVED — coding required** | File-content issue; brightness values not re-verified in this pass. |
| L11 — All Time Machine pixel clips carry both `count: 10` and `length: 10` | **UNRESOLVED — coding required** | Latent divergence: Studio prefers `length` (`params.length ?? params.count`, `js/studio-deploy.js`, read today); firmware prefers `count`. Equal today, breaks silently on the first edit. |
| L12 — `CUES_PER_CLIP` says mosfet 3; real max is 2 | **IMPLEMENTED — host tests passed** | `js/studio-firmware-limits.js:44` `CUES_PER_CLIP` mosfet 3 → 2 (read today); `node tests/studio-firmware-limits.test.cjs` passed in Session 2. |
| L13 — Invalid `secondary` colour silently falls back to `#101820` | **UNRESOLVED — coding required** | `hexRgb(value, fallback = [16, 24, 32])` silent fallback still in `js/studio-deploy.js` (read today). |

**Suspected defects (Studio-relevant, not part of the 77):** SUS-01
(336-vs-346) — **UNRESOLVED**, needs bench log B-CUE-1; Studio side has no
counting role beyond the 512 cap. SUS-03 (MP3 loop gap) — **UNRESOLVED**,
WAV-only stands. SUS-12 (C3 pixel frame cost at 512 px) — **UNRESOLVED**,
firmware/bench. SUS-04 (48 KB limit) — confirmed fact, not a defect
(`LIMITS.fileBytes = 48 * 1024`, read today).

## 4. Mandatory Studio investigations

### 4.1 WS4 — cue policy: state

- **On the integration branch / GitHub: nothing.** No
  `js/showduino-cue-policy.js`, no `tests/studio-cue-policy.test.cjs`, no
  `cueClass` stamping in `toShdo` (`js/studio-package.js` clip mapping, read
  today — no `cueClass` field), no `CLS:` marker anywhere in Studio, no
  `retryPolicyForCommand` / `shouldRetryCue` in `js/studio-deploy.js`.
- **In `round3/ws-policy/` only (Round 2 base, local, uncommitted):**
  `showduino.com/js/showduino-cue-policy.js` exists with the full Round 2
  policy (classifyCommand/classifyClipType/maxRetries/failureAction/
  declarationAllowed) **plus** the Round 3 carried-class delta:
  `classCode` / `classFromCode` (0 none, 1 decorative, 2 production,
  3 safety), `effectiveClass(derived, declaredCode)` = numeric max,
  `classMarker(cueClass)` → `'CLS:<code>:'` (6 bytes),
  `stripClassMarker` (malformed marker → whole text treated as command).
  The file header states it mirrors firmware
  `protocol/showduino_cue_policy.h`; that firmware file **does** exist in
  `round3/ws-policy/new_showduino/protocol/` (listing read today), alongside
  the Round 2 headers `showduino_cue_dedup.h` and `showduino_show_clock.h`.
  **Carried-class path untraced:** no evidence in the tree of the end-to-end
  path (ShdoCue → compiler stamp → Director `CLS:` emit/refuse → P4
  `handleTlCue` strip + `effectiveClass` dispatch). The test file
  `tests/studio-cue-policy.test.cjs` (read in full today) covers the Round 2
  functions thoroughly (classification, retries, no-downgrade, model
  defaults, export/validation, deploy retry policy) but contains **no
  assertions for the new functions** (`classCode`, `classFromCode`,
  `effectiveClass`, `classMarker`, `stripClassMarker`). M30, SUS-03, SUS-12
  and Round 2 regressions untouched.
- **Classification: PARTIALLY IMPLEMENTED** (Round 3 tree only; new functions
  untested; end-to-end path untraced; nothing portable to the integration
  branch without the Round 2 rebase).

### 4.2 WS5 — SHDO validation: state

- **On the integration branch / GitHub: nothing.** No
  `js/studio-validator.js`, no `tools/shdo-validator/`, no
  `tests/studio-validator-integration.test.cjs`, no `tests/shdo-validator.test.cjs`
  (branch `tests/` listing read today). `studio.html` has no validator script
  refs (read today). `studio-validate.yml` has no V01–V23 steps (§4.10).
- **In `round3/ws-validator/` only (Round 2 base, local):** the canonical
  validator `tools/shdo-validator/shdo-validate.cjs` exists (with
  `cli.cjs`, `README.md`, `limits.json`, `corpus-expectations.json`,
  fixtures); the bridge `js/studio-validator.js` exists (read today:
  `validateForExport` / `validateForImport` / `validateForDeploy` with
  size-rule error/warning/error semantics, operator-context formatting);
  the integration test `tests/studio-validator-integration.test.cjs` exists
  (589 lines; header read today: 13-row matrix × import/deploy legs +
  export where authorable, round-trip stability, supplied productions incl.
  Time Machine re-export refused V01 / deploy passes with warning, parity
  fixture refused V07). **It was never run as a set** (WS5 was cancelled
  before a test run; no run in this audit — execution-risk notice, §0).
- **S3 half NOT built (two concrete gaps, both re-verified today):**
  1. `tools/embed-webui/embed_webui.py` `MIME` map has **no `.cjs` entry**
     (`.html/.css/.js/.json/.svg/.png/.jpg/.jpeg/.webp/.ico/.woff/.woff2`
     only) — a validator `.cjs` would embed as `application/octet-stream`
     (the `MIME.get(ext, "application/octet-stream")` fallback in
     `build_authoring_records`). This **contradicts** the bridge file's own
     comment ("`.cjs` is served as JavaScript").
  2. `last-build.json` (build `2b4c04cc9e3c`, re-read today) lists **no
     validator files and no `.cjs` files**. The brief's "still references
     Round 2 bundle `caf96e6b4016`" line is stale — see §4.7.
- **Classification: PARTIALLY IMPLEMENTED** (website half designed/written,
  never run as a set; S3 half not built). Validator integration into all six
  Studio paths (website import/export/deploy + S3 import/export/deploy)
  remains open and needs the Round 2 rebase.

### 4.3 WS6 — firmware + Studio integration: state

- Overlay convergence: **2 files deleted** (`js/studio-live-layers.js`,
  `js/studio-responsive-editor.js` — dormant, dependency-checked
  2026-12-07) plus the `css/studio-mobile-v4.css` force-include removed
  from `embed_webui.py` (`overlay-differences.md`, read today). Overlay
  still contains **10 files** (`last-build.json` `overlayFiles`, re-read
  today): `css/studio-mobile-simple.css`, `css/studio-v4.css`, `js/api.js`,
  `js/audio_browser.js`, `js/showduino-mosfet-authoring.js`,
  `js/studio-mobile.js`, `js/studio-v4.js`,
  `js/timeline-professional-inspector.js`, `js/timeline.js`, `studio.html`.
  The 8 non-`api.js`/`audio_browser.js` overlays were **not** converged on
  this tree (they need individual re-diffs against the current website).
- **Correction to the Session 2 report:** "Overlay convergence (4 files →
  1 `js/audio_browser.js`)" is overstated. The tree went from 13 overlay
  files to 10, not 4 to 1. The `overlay-differences.md` record (2 deletions
  + 1 CSS force-include removal) is the accurate account.
- `js/api.js` **KEPT deliberately**: the website copy still ships the old
  client (no `/api/system`, no `AUDIO:NODE:` transport — re-verified today),
  so the overlay copy is the S3's only working Studio audio transport
  (M03, §3.2). Deleting it here would remove that transport from the bundle.
- `overlay-differences.md` merge dependency ("website PR #100 must land
  before this branch merges") is now **satisfied**: PR #100 is merged
  (main `06820c8`).
- M29 pixel counts: fixed on the firmware integration branch (8 host checks,
  Session 2); Studio side needs nothing further. Bundle regenerated (§4.7);
  reflash outstanding.

### 4.4 `compileAmbience` — implementation status

**Missing on every branch in scope.** `compileShdoForStage`
(`js/studio-deploy.js`, read today) dispatches `audio` → `compileAudio`
(which errors unless `device?.binding?.route === 'audio-node'`), `pixel`,
`mosfet`, `lamp`/`lighting`/`fx`, `test`/`log` — **no ambience branch**.
An ambience clip (type `audio`, route `p4-ambience`) therefore fails
compilation on this base, which is exactly why Time Machine fails RAM deploy
on its 5 ambience clips and why the `ok === false` assertion must stay until
the Round 2 rebase (where `compileAmbience()` exists at
`studio-deploy.js:280`, routed :315–316, per IMPLEMENTATION_STUDIO §2.3).
No `compileAmbience` in the `round3/ws-studio/` or `ws-validator/` website
trees' deploy files either (not re-read line-by-line; the Round 2 base is
where it lives).

### 4.5 P4 ambience vs Audio Node foreground SFX routing

Routing derivation is correct and consistent on this branch:
- `deviceTypeForClip` / `bindingRouteForClip` (`js/studio-package.js`, read
  today): audio → `p4-ambience` when `routing.route === 'p4-ambience'` or
  nodeId `p4`/`p4-ambience`, else `audio-node`. Environmental ambience via
  P4 onboard audio unless explicitly specified otherwise; Audio Node for
  foreground SFX by default.
- #103 fixed the one gap: explicit `p4-ambience` + blank nodeId now derives
  a `p4-ambience` device instead of no device (verified in `deriveDevices`
  and in the round-trip assertions).
- **Split that remains:** the *authoring/export* path handles ambience
  (binding survives `fromShdo` → `toShdo`; the `.shdo` persist path works),
  but the *RAM-deploy* path refuses ambience clips (no `compileAmbience`,
  §4.4). The firmware `.shdo` compiler handles ambience via `AMBIENCE:`
  commands (tracker). So a Time Machine author can export/persist but cannot
  RAM-deploy — consistent with the 3-of-4 result.

### 4.6 SHDO storage and export size limits

- Persist limit 48 KiB = 49,152 B (`SHOWDUINO_SHDO_MAX_BYTES`,
  `LIMITS.fileBytes = 48 * 1024`, read today). Import cap 5 MB
  (`IMPORT_MAX_BYTES`, read today) — L05 mismatch stands.
- Time Machine canonical export on this base: **55,816 B** (Session 2 test
  log, re-read today) — refused by the new guard; plain-compact file
  45,920 B remains the verified persistable route. The 69,403 B figure was
  the Round 2 base. **Stale-comment note:** the oversize-guard test file's
  header comment still cites 69,403 B while the test itself measures
  55,816 B — the test is correct, its comment is stale.
- Export guard present in `exportCurrentProject` (`js/studio-projects.js`,
  read today): a `fileBytes` problem throws `sizeProblem.detail` instead of
  warning-and-downloading. RAM deploy unaffected (never persists).
- Root cause (IMPLEMENTATION_STUDIO §5.2, not re-derived): the bulk of the
  oversize is pre-existing `toShdo` action materialisation (~276 B/clip ×
  85 clips), not `cueClass` (~2 short strings/clip). Slimming only
  `cueClass` will NOT bring the export under 49,152 B. Decision D-2 still
  open (slim `toShdo` vs persist-via-compact / RAM-only).
- Cue/command caps consistent Studio-side: 512 cues, 63-char commands,
  32 devices, 16 pixel slots (`js/studio-firmware-limits.js`, read today).

### 4.7 Studio bundle consistency — re-verified

`~/workspace/showduino-dev/new_showduino/tools/embed-webui/last-build.json`
(re-read in full today):

| Field | Value |
|---|---|
| `buildHash` | `2b4c04cc9e3c` |
| `buildUtc` | `2026-12-08T00:09:41Z` |
| `authoringStudio.commit` | `618971dc9549a96ef008f979befc40064ab15ac8` (the integration branch) |
| `authoringStudio.ref` | `"main"` — **misleading**: the commit is the integration branch, not main |
| `assetCount` | **44** (41 authoring Studio assets + 3 commissioning: `/index.html`, `/css/studio.css`, `/js/app.js`) |
| `rawBytes` / `embeddedBytes` | 922,177 / 239,497 |
| `overlayFiles` | 10 (see §4.3) |
| `/studio/js/studio-firmware-limits.js` | present (raw 13,232 B) |
| `/studio/js/studio-audio-check.js` | present (raw 10,125 B) |
| `/studio/js/showduino-pixel-constants.js` | present (raw 1,547 B) |
| Validator files / `.cjs` files | **none** |
| `caf96e6b4016` (Round 2 bundle) | **not referenced anywhere** — the brief's line is stale |

Session 2's gunzip verification (byte-identical `/studio/js/api.js`,
`AUDIO:NODE:` present; `/studio/js/audio_browser.js`) was **not** repeated
in this audit (would require running the bundle/gunzip tooling on clone
content — blocked by the execution-risk notice, §0). The `last-build.json`
contents above are re-verified by plain reading; the gunzip claim remains
Session 2 evidence only. **The bundle is unmerged and the S3 reflash is
outstanding** — the device still runs an older bundle; confirm after reflash
via `GET /api/comms` (`webuiBuild = 2b4c04cc9e3c`). Main's bundle is
`1f712faafdda`, 47 assets (regen `3f17752`, 8 Dec 18:21, timestamp-only).

### 4.8 Embedded Studio WebUI state

- The S3 serves `/` (commissioning WebUI, `web/showduino-studio`) and
  `/studio/` (authoring Studio snapshot from `showduino.com` @ `618971d`).
- The embedded Studio is the **same** `studio.html` + `js/` bundle as the
  website, with external CDN scripts stripped by `embed_webui.py`
  (`strip_external_authoring_dependencies`) and an offline runtime config
  (Supabase/Firebase/Stripe off). Supabase + animejs CDN scripts present in
  website `studio.html` (read today) are therefore **not** in the S3 bundle.
- The embedded Studio still loads the **old** `js/api.js` (overlay copy is
  the S3's only working audio transport, §4.3) and the S3-divergent
  `js/audio_browser.js` (8 small hunks: upload disabled, inventory wording,
  preview confirmation — `overlay-differences.md`).
- The embedded Studio has **no** validator, **no** cue policy, **no**
  `compileAmbience` — same gaps as the website half, plus the `.cjs` MIME
  gap (§4.2). The S3 half of WS5 cannot land until `embed_webui.py` gains a
  `.cjs` → `text/javascript` entry and the bundle is regenerated from the
  integrated tree.

### 4.9 Public website state — W01–W83

Branch `muse/website-fixes-w01-w83` @ `6c0cdd84` (unchanged); PR #97 merged
2 Dec (`ccac988d`). Main is now `06820c8` (PR #100 merged after). **Nothing
in W01–W83 changed since 2026-12-02** (refresh §5). Markers re-verified in
the working-tree listing today: `_headers` present (commented record);
`css/studio-mobile-v4.css` present (W78 **not** applied); no `preview/`
directory (W07 delete applied); no `functions/` at root (W18/W40 archived);
`robots.txt`, `sitemap.xml` present.

| Group | On the branch | On main (`06820c8`, via this branch's base) | Still open / held |
|---|---|---|---|
| Criticals W01–W04 | W01, W02, W03, W04 applied | Merged via PR #97 | W01 migration apply + Google-OAuth test still needs live Supabase access |
| Highs W05–W21 | W05, W07–W16, W17(b)(c), W18, W19, W21 applied; W06 partial; W20 blocked | Merged via PR #97 (except workflow parts, §4.10) | W06 (headers record only; live mechanism unverified — Cloudflare Transform Rules presumed, not confirmed in any dashboard); W20 workflow parts; W70 Turnstile **held** (W68 ineffective); W78 blocked |
| Mediums W22–W53 | Applied except W28/W29/W41/W44/W45 skipped, W50 dropped invalid, W47/W49 workflow parts | Merged via PR #97 | W59 HSTS preload **held** (subdomain-HTTPS inventory first; effectively irreversible); W50 dropped as invalid (correct — see APPLY_REPORT) |
| Lows W54–W83 | Applied except W59/W70 held, W78/W82/W83f workflow parts | Merged via PR #97 | W78 (delete + CI edit together-or-neither; CSS still present, CI edit absent); W82/W83f workflow parts (see §4.10) |

**Live-verification gaps — unchanged, none re-probed in this audit:**
W01 (migration + OAuth), W06 (Cloudflare dashboard confirmation + strict
smoke run; **one stale CSP hash** `sha256-/MilyytOjDl3jis0+uYBJQJjIPg+4lwW5bv5de0ilyw=`
still in the repo `_headers` record AND the live Cloudflare rule — harmless,
allowlisting a script that no longer exists, but no "hashes are current"
claim can be made until both are updated), W07 (Firestore project
`hauntsync-forum-4b992` rules/disable), W11 (firmware pixel slots 16 vs 32),
W17a (private bucket + signed URLs), W18 (real Stripe price IDs + test
checkout), W37/W38 (firmware line-limit/effect case), W59 (subdomain-HTTPS
inventory), W60 (firmware doc links — checker authored, never run live),
W74 (bucket MIME restriction), W77 (migration local-DB test then live apply).
Last live evidence remains the 2026-12-02 probe (APPLY_REPORT): homepage 200,
Cloudflare **proxied** (CF-RAY present), headers served live (HSTS
`max-age=31536000`, no preload; CSP; X-Frame-Options DENY; nosniff), retired
routes 404, `check-website` PASS (20 pages, 248 asset references, 56 scripts).
**No live re-probe was done in this audit.**

### 4.10 GitHub CI / workflow files

**Workflow files on the branch (= main's versions — Session 2 verified the
`main...HEAD -- .github/workflows/` diff empty):**
`.github/workflows/` contains `database-rls-tests.yml`,
`studio-validate.yml`, `website-browser-tests.yml`,
`website-production-smoke.yml`, `website-static-smoke.yml` (listing read
today).

**What actually runs (read in full today):**
- `studio-validate.yml` — `validate-studio` job: `node --check` on ~30 JS
  files, then the Studio test suites incl. the W001 upload-policy step
  (`node tests/studio-firmware-upload-policy.test.cjs` — the step #102 wires
  into). **Missing:** the 3 new HIGHs tests are NOT wired (the file on the
  branch is still main's version — PR #101 body confirms); no V01–V23
  validator steps; no Node 22 / Python 3.12 pins (W20); no W64 parity CI
  step; no M29 pixel-count step; no L05 import-deploy-limit step; no
  `tools/shdo-validator/**` trigger paths; no W78 CI edit (it still
  asserts `css/studio-mobile-v4.css` exists).
- `website-production-smoke.yml` — read-only production probe (strict mode,
  branch-preview strict probe, CSP report scan via Playwright, legacy
  Firestore exposure check, CDN supply-chain check), `timeout-minutes: 10`,
  Node 22. This is the W06/W07/W49 content — **it is present on main**, so
  those workflow edits did land after PR #97 (arrival route unverified — no
  `git log` permitted). **Missing:** no `pull_request` trigger (W82 not in
  it — triggers are `w002/**` push, schedule, dispatch only).
- `website-static-smoke.yml` — PR-triggered static smoke (`check-website`,
  account/security tests), Node 22. **Missing:** no `csp-inline-hashes.mjs
  --check` step (W08 not in it).
- `database-rls-tests.yml` — RLS owner-isolation + `community-api` jobs
  (PostgREST 12.2.3, checksum-pinned), Node 22, timeout 10. **No coverage
  echo step visible** (W83f part not confirmed present).

**The 4 blocked files — corrected picture.** The APPLY_REPORT's "4 files
403-blocked" were the *website* workflow edits (production-smoke,
static-smoke, studio-validate, database-rls-tests). Three of those files
**do** now exist on main with most of their edited content (see above) —
the 403 block was evidently resolved for them by a later merge, though the
arrival route is unverified. What is **still** missing from main is the
*content*: the HIGHs-version `studio-validate.yml` (252-line manual file in
`round3/manual-workflow-files/showduino.com/.github/workflows/`,
**still not applied** — branch file matches main, no V01–V23 steps) and the
W08/W82/W83f/W20/W64/W78 step-level gaps above. Separately, the Round 3
manual pack's *other* three files are the **firmware** workflows
(`p4-stage-engine-build.yml` = H20, `embed-s3-studio.yml` = C07 drift check,
`shdo-host-tests.yml`) for `new_showduino` PR #97 — firmware half's scope;
note the pack's `new_showduino/` folder reads **empty** in this workspace
copy, so the ready copies' location should be re-confirmed before anyone
relies on the pack (APPLY_REPORT cites
`~/workspace/showduino-website-review/fixes/work-highs/.github/workflows/`
for the website set — not re-verified here).

**CI truth, stated plainly:** no CI run has ever executed against the
integration branch (local-only, never pushed). PR #97 was merged 2 Dec with
4 failing checks (`community-api`, `validate-studio`, `static-smoke`,
`browser`) — carried from the register, not re-verified. #101's claimed 8/8,
#102's 4/4 and #103's 8/8 are **carried claims on their heads**, not
re-verified (gh unauthenticated, §0). The #101/#102/#103 sequence must not
repeat the merge-with-failing-checks pattern.

## 5. Interoperability — Studio ↔ Director ↔ P4 ↔ nodes (as implemented in this repo)

Verified against the Studio source read today, with firmware-side values from
the refresh report (firmware half to confirm its side):

| Interface | Studio side (this repo) | Firmware / Director side (per refresh) | Verdict |
|---|---|---|---|
| Cue cap | 512 (`TIMELINE_MAX_CUES`, `LIMITS.clips/cues`) | P4 `SHOWDUINO_SHDO_MAX_CUES` 512; Director transfer `MaxCues` **2048** | **MISMATCH (C-1, open).** Studio = P4, Director differs. Needs Toby's decision. |
| Command cap | 63 chars (`TIMELINE_COMMAND_MAX`); enforced in `addCommand` | P4 63-char cap | Consistent. |
| Upload envelope | `SHOW:TL:BEGIN` / `SHOW:TL:C:<uint32 time>:<payload ≤63, no CR/LF>` / `SHOW:TL:END`; 7 families accepted | `cueEnvelopeAllowed`: same shape; **only `PIXEL:` and `AUDIO:NODE:` families** | **MISMATCH (H13 firmware half).** Studio will send MOSFET/ESTOP/lamp/log cues the firmware refuses. Real RAM deploy of those shows fails at the S3/P4. |
| Audio commands | Atomic `AUDIO:NODE:PLAY\|LOOP:<file>:VOL=<n>`; VOLUME+PLAY fallback >63 chars; per-clip `STOP:<file>` | Firmware compiler emits the same atomic form + fallback; per-clip STOP | Consistent (H06/H19). |
| Ambience | Binding `p4-ambience` derived; **no `compileAmbience`** — RAM deploy refuses ambience clips | Firmware `.shdo` compiler handles `AMBIENCE:` commands | Split: export/persist works, RAM deploy doesn't (H21). |
| Lamp | `compileLamp` mirrors `shdoCompileLamp` (FX table, IGNITE/EXTINGUISH, BRI rescale, L04 broadcast fallback **with warning**); no SPD/INT/RAND | `shdoCompileLamp` emits only `FX:<token>:BRI=<n>`; no SPD/INT/RAND; L04 silent broadcast | Consistent by design (M34 gap is in the firmware compiler). |
| Pixel | Single line (line → 1 + warn); 16 segment slots; range check skipped when region undeclared; speed clamped 1–100; intensity 100 / randomness 0 defaults | Single P4 line GPIO23; 16 slots; time-aware allocation; range check also skipped when `pixelCount` 0 | Mostly consistent; **allocation divergence** (static vs time-aware, C06) and shared M28 gap. |
| MOSFET | `compileClip` via authoring helper; pulse clamped to 500 ms in Studio test | `shdoCompileMosfet` truncates over-long pulses to clip duration, silently (M30) | **Divergent rules** — Studio clamps, firmware truncates; neither warns in the firmware path. |
| SHDO format | `toShdo` emits v2, no `cueClass`; `version: '2.0.0'`; `validateShdo` clip-type allow-list only | Round 2 compiler stamps `cueClass`; `strtoul("2.0.0")` → revision 2 (M16) | Format gap until Round 2 rebase (WS4/WS5). |
| Import/export size | Import 5 MB; export refuses >48 KiB (guard) | Persist limit 48 KiB | **Mismatch on import** (L05); export side now guarded. |
| Emergency | `SAFETY` block: stopTimeline, pixel override all-white, requiresManualClear, autoResume false, productionCannotDisable true; `validateShdo` rejects tampered emergency fields | P4 emergency latch (F-02/F-03, firmware branch) | Consistent in intent; Studio never authors emergency behaviour (by design). |
| Transport | Studio → Comms S3 `/api/studio-timeline` (POST per command, 7 s timeout, no retry) → P4 RAM timeline | S3 `/api/studio-timeline` endpoint; P4 `ProductionDeploy` session timeout, no client retry | Consistent shape; **no retry either side** (H18). |

## 6. Test status — NOT re-run in this audit

**Blocker (precise):** the runtime raised execution-risk notices on the
briefing/cloned-repo material. The task brief authorises host-test re-runs on
the clones in `~/workspace/showduino-dev/`, but the runtime notice requires a
plain-words go-ahead from the user, and as a subagent I cannot ask Toby
directly. **No test command was executed in this audit.** The parent should
confirm the standing 23:48 GMT 7 Dec approval still covers re-runs (refresh
decision D-7) or obtain a fresh plain-words approval, then re-run the 7
commands below. Do not cite the figures below as current until that re-run
happens.

**Carried results (Session 2, independently re-run then; log re-read today):
`~/workspace/showduino-dev/studio-integration-test-log-2026-12-07.txt`,
branch `muse/dev-studio-integration-2026-12-07` @ `618971d`,
2026-12-07 23:54:38Z, node v24.22.1 — 7/7 commands exit 0:**

| # | Command (from the clone root) | Carried result |
|---|---|---|
| 1 | `node tests/studio-firmware-upload-policy.test.cjs` | PASS + runs the 3 regression suites inline (lamp, pixel-line, supplied-productions) |
| 2 | `node tests/studio-shdo-v2.test.cjs` | PASS — "SHDO v2 round trip passed: 2 devices, 2 clips, 13 P4 commands." |
| 3 | `node tests/studio-firmware-limits.test.cjs` | PASS — "matches the firmware compiler on 24 exported shows." |
| 4 | `node tests/studio-lamp-authoring.test.cjs` | PASS |
| 5 | `node tests/studio-pixel-line.test.cjs` | PASS |
| 6 | `node tests/studio-ram-deploy-supplied-productions.test.cjs` | PASS — 3-of-4 deployable; Time Machine fails only on its 5 ambience clips |
| 7 | `node tests/studio-export-oversize-guard.test.cjs` | PASS — "Time Machine canonical export: 55816 B (limit 49152 B)" refused, no download; "first-audio-test canonical export: 3757 B" downloads, valid JSON, fits |

The tree is unchanged since that run (HEAD `618971d` verified via the ref
file today), so the carried results still describe this exact tree — but they
are **carried, not re-established**. Prior claimed CI results (#101 8/8,
#102 4/4, #103 8/8 on their heads) are likewise carried, not re-verified.
No firmware sketch has ever been compiled anywhere in this programme; no
bench test has ever passed.

## 7. Top Studio blockers

1. **Round 2 rebase not done.** Unlocks WS3/M08 code, WS2 node protocol
   wiring, WS4/WS5 completion, `compileAmbience`, 4-of-4 RAM deploy, and the
   #103 assertion flip. WS4/WS5 exist only as unrun local trees on a base
   that is not on GitHub. Until the rebase happens, the largest group of
   open Studio items cannot move.
2. **Nothing on main; nothing pushed; no CI.** The integration branch is
   local-only with 23 commits ahead of main. #101/#102/#103 are open drafts.
   No CI has ever run on the integrated tree. The merge sequence needs Toby's
   approval and green checks at each step.
3. **Firmware upload policy still refuses what Studio now sends (H13).**
   Studio accepts 7 families; the firmware accepts 2. A real RAM deploy of
   a MOSFET/ESTOP/lamp/log show will be refused by the S3/P4 even though
   Studio's pre-flight passes it. This is the most likely "it worked in
   Studio but failed on hardware" trap in the current tree.
4. **WS4/WS5 have zero code on any GitHub branch.** Cue policy (carried
   class, emergency-signage-never-decorative) and the validator (all six
   Studio paths) are design + unrun code in `round3/` only, plus a `.cjs`
   MIME gap in the embed script. C04 is fully open.
5. **`chatgpt/release-integration-20261208` unreviewed** (both repos).
   Purpose, PR status and overlap with the Session 2 merges are unknown.
   It must be reviewed before any merge sequence proceeds, or it may
   collide with it.
6. **M21 blocked + Time Machine export decision open.** 11 real audio files
   still missing from Toby; canonical export 55,816 B vs 49,152 B persist
   limit; slim-`toShdo` vs persist-via-compact decision (D-2) unmade.
7. **S3 reflash outstanding (B-S3-1).** Bundle `2b4c04cc9e3c` is generated
   and unmerged; the device still runs the old bundle. No bench test can
   use the new Studio until it is reflashed and confirmed via
   `GET /api/comms`.

## 8. Decisions still needed from Toby (Studio side)

Carried from the refresh report (§8), Studio-relevant subset: **D-1** cue cap
512 vs 2048 · **D-2** Time Machine export route (slim `toShdo` vs
persist-via-compact / RAM-only) · **D-3** supply the 11 real Time Machine
audio files (M21) · **D-4** extend git/test approval to the Round 3 trees so
WS4/WS5 suites can run there (or direct a rebase into approved scope first) ·
**D-5** GitHub merge sequence #101 → #102 → #103 → main, only after green
checks and his approval (first confirm #103's merge state with authed `gh`) ·
**D-7** confirm the standing 23:48 git/test approval still covers re-running
the host suites, or give a fresh plain-words approval · **D-9** review
`chatgpt/release-integration-20261208` (both repos) — merge, ignore, or fold
into the Round 2 rebase? · **D-10** S3 reflash with bundle `2b4c04cc9e3c`
and bench in phase order (emergency first).

## 9. Corrections to prior records (found in this audit)

1. **WS6 overlay convergence overstated (Session 2 report §1, §5).** "4 files
   → 1 `js/audio_browser.js`" is wrong: `last-build.json` lists **10**
   overlay files and `overlay-differences.md` records 2 deletions + 1 CSS
   force-include removal (13 → 10). 8 overlays remain unconverged.
2. **`last-build.json` `authoringStudio.ref` says `"main"`** while
   `authoringStudio.commit` is `618971d` (the integration branch, not main).
   The ref field is misleading; trust the commit.
3. **PR #101 body is stale on its head SHA** ("local branch head 84c7251"
   vs remote head `03c060de`); the branch was re-pushed after the body was
   written.
4. **Oversize-guard test header comment is stale** (cites 69,403 B, the
   Round 2-base figure; the test measures 55,816 B on this base). The test
   itself is correct.
5. **Manual workflow pack is partly stale / incomplete.** Its
   `INSTRUCTIONS.md` still cites the Round 2 bundle `caf96e6b4016` for the
   S3 reflash (current: `2b4c04cc9e3c`), and its `new_showduino/` folder
   reads empty in this workspace copy — re-confirm the firmware files'
   location before relying on the pack.
6. **"4 workflow files 403-blocked" needs updating for the website repo.**
   Three of the four files now exist on main with most of their edited
   content (production-smoke, static-smoke, database-rls-tests — content
   gaps remain: W08, W82, W83f, W20, W64, W78 steps). Only the HIGHs
   `studio-validate.yml` content is still wholly unapplied. Arrival route
   unverified (no `git log` permitted in this pass).

## 10. Sources

- Clone `~/workspace/showduino-dev/showduino.com` (main `06820c8`, branch
  `618971d`): `js/studio-deploy.js`, `js/studio-package.js`,
  `js/studio-projects.js`, `js/studio-firmware-limits.js`, `js/api.js`,
  `studio.html`, `_headers`, `.github/workflows/*.yml`,
  `tests/studio-shdo-v2.test.cjs`, `tests/studio-firmware-upload-policy.test.cjs`,
  `tests/studio-ram-deploy-supplied-productions.test.cjs`,
  `tests/studio-pixel-line.test.cjs`, `tests/studio-export-oversize-guard.test.cjs`,
  `.git/refs/heads/*`, `.git/packed-refs`, `.git/logs/HEAD` (all read directly).
- `git ls-remote --heads https://github.com/sumkindafreak/showduino.com`
  (run from `~`, 2026-12-09): 128 remote branches.
- Public PR pages (fetched 2026-12-09 11:03 UTC): #101, #102. #103 not
  fetched (page did not surface; status inferred from `ls-remote` + #102 body).
- Bundle: `~/workspace/showduino-dev/new_showduino/tools/embed-webui/last-build.json`
  + `embed_webui.py` + `web/studio-v4-overlay/overlay-differences.md`
  (read directly); firmware upload policy
  `protocol/showduino_web_timeline_upload_policy.h` (read directly).
- Round 3 trees (read-only): `round3/ws-policy/showduino.com/`
  (`js/showduino-cue-policy.js`, `tests/studio-cue-policy.test.cjs`),
  `round3/ws-validator/showduino.com/` (`js/studio-validator.js`,
  `tools/shdo-validator/`, `tests/studio-validator-integration.test.cjs`),
  `round3/manual-workflow-files/INSTRUCTIONS.md`.
- Carried evidence: `~/workspace/showduino-dev/studio-integration-test-log-2026-12-07.txt`
  (Session 2, 7/7 exit 0 @ `618971d`); `SESSION_2_IMPLEMENTATION_REPORT_2026-12-08.md`;
  `AUDIT_REFRESH_2026-12-09.md`; `handover-docs/AUDIT_TRACKER.md`;
  `IMPLEMENTATION_STUDIO_2026-12-07.md`; `APPLY_REPORT.md`.
