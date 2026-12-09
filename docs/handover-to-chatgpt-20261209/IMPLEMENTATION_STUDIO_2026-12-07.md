# Studio implementation — Showduino development continuation, Phase D (Studio side)

**Date:** 2026-12-07 (evening) · **Agent:** Studio/website implementation subagent, coordinator session `bff84f5f`
**Scope:** website repo `sumkindafreak/showduino.com` only. Local work only — no pushes, no merges to main, no force-pushes, no deletes, no GitHub writes of any kind.
**Status: BLOCKED part-way — read §0 first. No commits were made. No tests were run. No code was changed.**

---

## 0. Blocker — execution-risk check on the cloned repo (read first)

The fresh clone was created and verified (see §1). While waiting on the clone, a runtime
system security notice was raised against the clone's tool result: the cloned content
failed an execution-risk check, on the grounds that the result and any files it delivered
can run code during ordinary processing (git hooks, node test scripts, etc.).

The notice prohibits, without user approval: running, cloning, checking out, extracting,
unpacking, applying, installing, building, testing, importing, loading or sourcing the
content; opening it in an editor; running git or package-manager commands inside it
(even status/diff/log); copying or moving its files into home, config directories, a
repository, PATH or tools; pointing settings or environment variables at it. Plain file
viewing that runs nothing is explicitly permitted, and is all that was done after the
notice (every finding in §3–§6 below comes from `muse.read` directory listings and
file reads of the fresh clone, plus the already-delivered Round 3 workstream material).

**Consequence for the deliverables:**

- (a) **No local commits exist.** Branch `muse/dev-studio-integration-2026-12-07` was
  **not created**; the #101 / #102 / #103 branches were **not fetched**; no merge was
  performed. There are no SHAs to list.
- (b) **No tests were run.** §7 records the exact blocker instead of results.
- (c) **No code was fixed.** §5 specifies the Time Machine fix/guard precisely
  (file:line + proposed behaviour) so it can be applied once approval lands; it is
  **not** applied.

**Approval needed (for the parent to put to Toby in plain words):** confirm whether to
go ahead with running git and node-test actions on the cloned `showduino.com` content
in `~/workspace/showduino-dev/showduino.com`, understanding that such processing can
run code from the repository (git hooks, test scripts). Until that approval is given,
this report is a read-only verification + merge plan, not an implementation.

What *was* completed despite the block: fresh clone + HEAD verification (§1); read-only
verification of the Studio architecture on main (§3); merge-order determination and the
#103 conflict analysis (§2); the Time Machine 69,403 B root-cause analysis with a
corrected byte accounting (§5); WS4/WS5 salvage verdicts grounded in the main tree
(§6); the website-hygiene checks (§8). The clone is left in place, untouched apart
from the clone itself, for the approved run to use.

---

## 1. Fresh clone — verified

- Command (run before the §0 notice): `git clone https://github.com/sumkindafreak/showduino.com ~/workspace/showduino-dev/showduino.com`
- HEAD verified: `06820c8fffb48cf96aacbdb8554bfefb3f3b595f` — matches the pinned fact
  (`06820c8f`, merge PR #100, 3 Dec 2026). `git log` head: `06820c8 Merge pull request
  #100 from sumkindafreak/fix/audit-studio-validation-pixels`, then `d663431 Keep
  Studio undo and redo on the current save revision`, `6f42b7b Fix late age checks and
  align Studio browser fixtures`.
- Working tree clean at clone time (no `git status` output lines beyond the clone
  itself; status was not re-run after the notice).
- Node available: `v24.22.1`.
- Intended branch `muse/dev-studio-integration-2026-12-07`: **not created** (§0).

---

## 2. Merge order for #101 → #102 → #103 (determined, not executed)

Sources: `~/workspace/showduino-review/INTEGRATION_REGISTER_WORKING.md` §1.2–§1.3, §2
items 11–14, §4 steps 3/5 (verified live via the GitHub connector 2026-12-07 ~23:00
GMT by the reconciliation subagent), cross-checked against the main tree read in §3.
The PR branch contents themselves were **not** fetched or re-read here (§0); the
register's verified claims are cited, not re-proven.

### 2.1 Order

1. **`#101` first** — `muse/audit-highs-website @03c060de` → main. It is the base
   branch for both #102 and #103, carries the HIGHs Studio fixes, 15 files
   (incl. 3 new test files + 4 new `.shdo` fixtures), 8/8 CI success. Everything
   else stacks on it.
2. **`#102` second** — `chatgpt/muse-studio-regression-suite-20261207 @7c561149` →
   `muse/audit-highs-website`. Test-only, 1 file, 1 commit:
   `tests/studio-firmware-upload-policy.test.cjs` (+16 lines): an `execFileSync`
   loop running `studio-lamp-authoring.test.cjs`, `studio-pixel-line.test.cjs`,
   `studio-ram-deploy-supplied-productions.test.cjs` in separate processes.
   4/4 CI success incl. `validate-studio`. It needs no workflow change because
   main's `studio-validate.yml` already runs that test file (verified on main,
   §3.5). Expected to apply cleanly: it touches one test file on its own base.
3. **`#103` third** — `chatgpt/explicit-p4-ambience-binding-20261207 @b76c9624` →
   `muse/audit-highs-website`. Production fix + tests, 2 files, 2 commits:
   `js/studio-package.js` (+4/−1), `tests/studio-shdo-v2.test.cjs` (+16). 8/8 CI
   success. Its production-code change is complementary to Round 2 (fixes a
   binding gap Round 2 did not cover — see §2.2); its test carries the one
   conflict, resolved in §2.3.

No other website PRs are in this sequence. Website #99 (46 behind main) and #96
(215 behind) must not be merged; reconcile remaining deltas against #101 only.

### 2.2 The #103 production fix — needed, and the gap is real on main

Verified by reading main's `js/studio-package.js`:

- `deriveDevices()` (`js/studio-package.js`, in the clip loop after the
  `routeMap` build): `const nodeId = String(clip?.routing?.nodeId || '').trim();`
  followed by `if (!nodeId) return;` — a clip with a blank `routing.nodeId` gets
  **no device at all**, even when `clip.routing.route === 'p4-ambience'`.
- `deviceTypeForClip()` / `bindingRouteForClip()` (`js/studio-package.js:59–83`
  region) already derive route `p4-ambience` for an audio clip whose
  `routing.route` is `p4-ambience` (or nodeId `p4` / `p4-ambience`) — but that
  derivation is never reached for a blank nodeId, because `deriveDevices`
  returns first.
- `fromShdo()` (`js/studio-package.js`, clip mapping) rebuilds
  `routing: { nodeId: String(binding.nodeId || ''), …, route: String(binding.route
  || '') }` from the device binding — so a clip that lost its device in `toShdo`
  also loses its `p4-ambience` route on import. The round-trip is broken for
  exactly this case.
- Ordinary unbound Audio Node clips must still get no guessed destination —
  #103's fix (derive binding `nodeId: 'p4-ambience'` only for an explicit
  `p4-ambience` route + blank nodeId) preserves that rule.

**Verdict:** merge #103's production-code change as-is. It is a genuine fix on
this base, not just a test change.

### 2.3 The #103 `ok === false` assertion — conflict, with a sequencing correction

The assertion (per the register, `tests/studio-shdo-v2.test.cjs`, anchor lines
129–136 on both the HIGHs and Round 2 bases):

```js
compileShdoForStage(implicitNodeDoc).ok === false   // "Do not widen the RAM deployment policy"
```

The task brief instructs: update this assertion to match Round 2 RAM-deploy
behaviour, with a code comment citing the reason. **That end state is correct —
but it must NOT be applied on this branch.** Evidence from main's
`js/studio-deploy.js`, read in full (490 lines):

- `compileShdoForStage()` dispatches on clip type: `audio` → `compileAudio`
  (which errors unless `device?.binding?.route === 'audio-node'`), `pixel`,
  `mosfet`, `trigger`/`relay`/`dmx` (explicit errors), else error. **There is no
  `compileAmbience` branch and no `lamp`/`lighting`/`fx` branch on main.**
- An ambience clip (type `audio`, route `p4-ambience`) therefore fails
  `compileShdoForStage` on main — `ok === false` is **true on this base**.
- On the HIGHs base (#101) the same holds: the register (§2 item 14) records
  that the RAM-deploy test there asserts 3-of-4 productions and Time Machine
  fails on its 5 ambience clips. Ambience RAM-deploy only becomes true on the
  Round 2 base, where `compileAmbience()` (`studio-deploy.js:280`, routed
  :315–316) exists and all four productions deploy.

**Determined resolution (supersedes the brief's timing, not its direction):**

- On this branch (main + #101 + #102 + #103): **keep `ok === false`**. It is
  the true assertion here, and flipping it now — without the Round 2 compiler
  change — would turn the suite red.
- At the Round 2 rebase (register step 5), **flip it to `ok === true`** (or
  restructure the doc to assert the explicit-binding case compiles and the
  implicit/unbound case still refuses), with a comment citing Round 2 H10/H21
  (`compileAmbience` routes explicit `p4-ambience` for RAM deploy; the HIGHs
  refusal was base behaviour, not policy). The #103 round-trip assertions
  (binding survives `fromShdo` → `toShdo`) should still hold unchanged.
- If the coordinator instead wants the flip applied now as a marker of intent,
  say so explicitly and accept a red `studio-shdo-v2` test on this branch until
  the Round 2 rebase lands. Do not flip it silently.

### 2.4 Duplicate wiring — do NOT apply the manual `studio-validate.yml`

Verified on main: `.github/workflows/studio-validate.yml` already contains the
step "Check deploy pre-flight matches the firmware upload policy (W001)" running
`node tests/studio-firmware-upload-policy.test.cjs`. PR #102 appends the three
suites to that test file, so they run under the existing `validate-studio` job
with **no workflow change**. The manual file in
`~/workspace/showduino-review/round3/manual-workflow-files/showduino.com/.github/workflows/studio-validate.yml`
(252 lines, HIGHs version + the same 3 steps) would make the suites run **twice**
if also applied, and it is stale vs the Round 2 version (which additionally has
validator steps V01–V23 + limits drift check pinned to `5979b7cb`, the M29
pixel-count step, the L05 import-deploy-limit step, and `tools/shdo-validator/**`
trigger paths). **Keep #102's wiring as the single mechanism. Do not apply the
manual file as-is.** At the Round 2 rebase, the workflow to use is the Round 2
version + #102 wiring (register §4 step 7).

---

## 3. Priority 4 — Studio verification on main 06820c8f (read-only)

Verified by reading the files in the fresh clone. "Verified" here means
confirmed present/absent in source as stated, with file:line. No test was run
(§0), so nothing below is a passing-test claim, and no bench claim is made.

### 3.1 Architecture — core modules present; overlay "four files" is firmware-repo work

- `js/studio-package.js` — canonical SHDO v2 package: `toShdo`, `fromShdo`,
  `validateShdo`, `describe`; `ARCHITECTURE` (runtime authority
  `esp32-p4-show-engine`, operator Director, transport Comms S3,
  `logical-device-id` addressing); `SAFETY` (emergency: stopTimeline, pixel
  override `all-white`, requiresManualClear, autoResume `false`,
  productionCannotDisable `true`).
- `js/studio-deploy.js` — `compileShdoForStage`, `uploadEnvelopeAllowed`,
  `uploadPolicyErrors`, `deployCurrentProject`, `findLocalShowduino`;
  `TIMELINE_MAX_CUES = 512` (line 18), `TIMELINE_COMMAND_MAX = 63` (line 17),
  `PIXEL_SEGMENT_SLOTS = 16`.
- `js/studio-projects.js` — import/export/save/autosave;
  `IMPORT_MAX_BYTES = 5 * 1048576` (line ~117).
- `js/studio-firmware-limits.js` — `LIMITS.fileBytes = 48 * 1024`
  (`SHOWDUINO_SHDO_MAX_BYTES`), clips/cues 512, devices 32, pixel slots 16,
  nesting 10; `inspect()`, `checks()`, `serialise()`, `utf8Bytes()`.
- Supporting: `js/shdo_model.js`, `js/showduino-pixel-authoring.js`,
  `js/showduino-mosfet-authoring.js`, `js/studio-audio-check.js`,
  `js/studio-sounds.js` (all present in `js/`).
- The "four-file" overlay (`web/studio-v4-overlay/` in the firmware repo) is
  **not in this repo** and cannot be verified from this clone. What this repo
  holds at top-level `js/` is `js/api.js` and `js/audio_browser.js` (both
  present on main). WS6's overlay convergence (4 → 1 file,
  `js/audio_browser.js` only) is firmware-repo + Round 2-base work; it is out
  of scope for this branch's lineage and is **not** re-verified here.
- **Not on main** (directory listings confirm absence): `js/showduino-cue-policy.js`,
  `js/studio-validator.js`, `tools/shdo-validator/` (see §6 — both WS4/WS5
  depend on Round 2-base files that are not on main). Also absent from
  `tests/`: `studio-lamp-authoring`, `studio-pixel-line`,
  `studio-ram-deploy-supplied-productions`, `studio-cue-policy`,
  `studio-mosfet-pulse`, `studio-overlap-conflicts`, `studio-pixel-effects`,
  `studio-pixel-global-brightness`, `studio-import-deploy-limit`,
  `studio-validator-integration` — those are #101 / Round 2 additions.

### 3.2 Compilation (`compileShdoForStage`, `js/studio-deploy.js`)

- Audio: `compileAudio` requires route `audio-node`; emits atomic
  `AUDIO:NODE:VOLUME:<n>` then `AUDIO:NODE:PLAY|LOOP:<file>`; end STOP only if
  `durationMs > 0` and not superseded by a later clip on the same route
  (superseded STOP omitted with a warning). Filename rules enforced via
  `ShowduinoAudioCheck.fileRule` (W004); unconfirmed-on-SD files warn.
  Fade/pan/rate refused; volume must be an integer 0–100 (H12/M01 behaviour
  present in the compiler).
- Pixel: `compilePixel` builds `PIXEL:SEGMENT:<slot>:RANGE/FX/COLOR/COLOR2/
  BRIGHTNESS/SPEED/INTENSITY/RANDOMNESS/REVERSE/DURATION/START` (+ `STOP` at
  end only if `blackoutAtEnd === true`); range checked against the device's
  declared `pixelCount` when `> 0` (undeclared region skips the check — M28
  still open on main); speed clamped 1–100; `line` ≠ 1 warns as legacy, not a
  separate output (H23/M15 behaviour). Segment slots capped at 16; allocation
  via `ShowduinoPixelAuthoring.allocatePixelSegments` (overlap: later clips
  get later slots; held clips get `resetDuration` — the timed/held/overlap
  behaviour is asserted in `tests/studio-shdo-v2.test.cjs`, M32 last-wins
  allocation, not a refusal).
- MOSFET: dispatched to `ShowduinoMosfetAuthoring.compileClip` (present in
  `js/showduino-mosfet-authoring.js`; that file itself was **not** line-read —
  compile parity with firmware is not verified here).
- `addCommand` enforces the 63-char command limit and rejects empty commands.
  Total commands capped at `TIMELINE_MAX_CUES` (512); empty compilations
  error ("no deployable P4 timeline commands").
- **Gaps on main (expected — they are #101 / Round 2 scope):** no lamp
  compiler (`lamp`/`lighting`/`fx` fall into the else-branch error "has no P4
  Stage compiler yet" — H09 unresolved on main); no ambience compiler
  (ambience audio fails `compileAudio`'s route check — H10 unresolved on
  main); `log`/`test` clips fail compilation the same way (H21).
- **Validate/deploy mismatch (finding, not fixed):** `validateShdo`
  (`js/studio-package.js`) accepts types `audio, pixel, mosfet, lamp,
  lighting, fx, test, log` — but `compileShdoForStage` rejects `lamp`,
  `lighting`, `fx`, `log`, `test`. A production can pass validation yet fail
  deploy compile. The deploy path does report the compile errors (see §3.6),
  so the user is told — but the two gates disagree. Fix direction: add the
  lamp/ambience compilers (#101/Round 2), not tightening `validateShdo` to
  reject show content the firmware side will support.

### 3.3 Export / import compatibility

- `toShdo` (`js/studio-package.js`): derives devices from routing
  (`deriveDevices`), canonicalises scenes (falls back to a Main Timeline
  scene + Unassigned Timeline cue for orphans), emits clip + action objects.
  **No `cueClass` is stamped on main** — the cue-policy enrichment is a
  Round 2 addition (relevant to §5).
- `fromShdo`: validates (`validateShdo`, `forRuntime: false`), rebuilds
  tracks/clips/markers, recovers routing from device bindings; notes
  `metadata.importedSchema`. Round-trip shape is asserted in
  `tests/studio-shdo-v2.test.cjs` (project name, track/clip counts, audio
  file, pixel effect, pixel `routing.nodeId === 'p4'`, compile `ok`, upload
  envelope BEGIN/END, PIXEL + AUDIO:NODE commands present).
- Import (`js/studio-projects.js`, `importProject`): 5 MB cap
  (`IMPORT_MAX_BYTES`, L05 — import accepts up to 5 MB vs the P4's 48 KiB
  persist limit; the Round 2/WS5 V01 warn-on-import gate is not on main);
  `assertImportableShape`, `assertSafeIdentifiers` (W001/W002), `validatePackage`,
  `fromShdo`, project-ID collision → renamed copy (W5-10), never overwrites a
  saved show. Import failures reject with a message.
- Export (`exportCurrentProject`, `js/studio-projects.js` ~line 557): `validateShdo`
  gate throws on the first error; `limits.serialise` writes spaced JSON when
  it fits, compact when that is what makes it fit; `limits.inspect` problems
  are notified as WARN (up to 3 + count) — **including the `fileBytes`
  oversize problem: the export still downloads** (see §5.3).

### 3.4 Timeline validation

- `validateShdo` (`js/studio-package.js`): schema, package format/version,
  runtime authority, `logical-device-id` addressing, safety authority/policy,
  emergency policy (all five fields must match the firmware-authoritative
  contract), array fields, clip-type allow-list (`audio, pixel, mosfet, lamp,
  lighting, fx, test, log`; anything else — incl. `relay`, `trigger`, `dmx`,
  `video`, `prop` — rejected for runtime, C04 behaviour present), audio
  fade/pan/rate + volume checks, lamp/lighting/fx require a `lamp-node`
  binding. Raw `clip.command` clips skip type validation ("validated by
  firmware", M13).
- `inspect` (`js/studio-firmware-limits.js`): field byte limits
  (`FIELD_BYTES`), U32/bool param types, node-ID length (12 for pixel/MOSFET
  routes), audio filename ≤ 47 chars with the PLAY command, clip/device/cue
  counts, nesting depth, over-long keys, pixel-slot allocation errors, and
  the `fileBytes` 48 KiB rule with the message "The exported file is X KB;
  Persist to SD accepts up to 48 KB. Split the show into shorter productions."
- Known stale numbers on main: `CUES_PER_CLIP` mosfet is 3; firmware max is
  2 (L12, still wrong on main). `tests/studio-shdo-v2.test.cjs` line ~91
  asserts `uploadCommands.every(cmd => cmd.length <= 100)`; the firmware
  limit is 63 (M14, still wrong on main — the compiler itself enforces 63 in
  `addCommand`, so this is a test-bound error, not a runtime hole).

### 3.5 Audio routing (incl. explicit P4 ambience binding)

- `deviceTypeForClip` / `bindingRouteForClip` (`js/studio-package.js`):
  audio → `p4-ambience` when `routing.route === 'p4-ambience'` or nodeId
  `p4`/`p4-ambience`, else `audio-node`. Environmental ambience via P4
  onboard audio unless explicitly specified otherwise; Audio Node for
  foreground SFX by default — the routing derivation matches the rule.
- Gap: explicit `p4-ambience` + blank nodeId → no device (§2.2); #103 fixes.
- `tests/studio-shdo-v2.test.cjs` on main already asserts the bound case: an
  ambience clip with `routing.nodeId = 'p4'` + `route = 'p4-ambience'` derives
  a device with binding route `p4-ambience`. It does **not** assert
  `compileShdoForStage` on that doc (it would fail on main — no ambience
  compiler, §2.3).
- WAV-only authoring: `js/studio-sounds.js` / `js/studio-audio-check.js`
  present; the sounds-panel WAV rule is CI-checked (`studio-sounds` test).
  MP3 playback on hardware remains unverified (SUS-03); WAV-only stands.

### 3.6 Pixel effects, MOSFET/Lamp authoring, emergency pixel cues, device identification, failure reporting

- **Pixel effects:** `compilePixel` canonicalises the effect token via
  `ShowduinoPixelAuthoring.canonicalizeEffect` (unknown → error "unsupported
  pixel effect"); defaults intensity 100 / randomness 0 in the compiler
  (firmware-side defaults; the Studio model defaults of 80/70 in
  `js/shdo_model.js` were not re-read here — M12 not re-verified).
- **MOSFET authoring:** dispatch exists (`compileShdoForStage` →
  `ShowduinoMosfetAuthoring.compileClip`); the authoring file itself was not
  line-read, so MOSFET compile parity (H11/M30) is **not verified here**.
- **Lamp authoring:** absent on main — no `lamp` case in `deviceTypeForClip`
  (`lighting` → `lantern-node` only), no lamp compiler branch (H09). This is
  #101's scope, not a new finding.
- **Emergency pixel cues:** `compilePixel` supports the `estop-node-pixels`
  route (`ESTOP:NODE:PIXEL:` prefix, `parseEstopLogicalId`, parent role
  `EMERGENCY`, pin 2 in `deriveDevices`); `uploadEnvelopeAllowed` **refuses**
  `ESTOP:NODE:PIXEL:*` in a browser RAM upload by design (H13 — ESTOP cues
  go via `.shdo` persist, not the RAM envelope), and the upload-policy test
  asserts that refusal. Emergency policy in the package SAFETY block cannot
  be weakened by a production (`validateShdo` rejects tampered emergency
  fields — asserted in `studio-shdo-v2.test.cjs` with `autoResume = true`).
- **Device identification:** logical device IDs (`device-<slug(nodeId)>-
  <slug(output)>` derivation with suffix de-duplication), `SAFE_ID`
  validation on import, node-ID ≤ 12 chars for pixel/MOSFET routes.
- **Failure reporting:** failed exports throw (validation) with the first
  error; failed deploys throw compile/policy errors and `initialise()` in
  `studio-deploy.js` shows `alert("Could not load this production onto the
  P4.\n\n<errors>\n\nThe P4 was not started and existing safety authority was
  not changed.")` plus `studioLog` ERR; failed imports reject with messages.
  Save/autosave failure paths (`saveCurrentProject`) were **not** read —
  not verified. The one reporting gap found is the oversized export (§5.3).

### 3.7 Small safe fixes — none applied

No code was changed (§0). The candidates identified by reading, for the
approved run, are small and safe (each is a one-line or few-line guard, no
behaviour redesign):

1. `tests/studio-shdo-v2.test.cjs` line ~91: `cmd.length <= 100` → `<= 63`
   (M14 — test bound must match the firmware 63-char command limit the
   compiler already enforces).
2. `js/studio-firmware-limits.js` `CUES_PER_CLIP`: `mosfet: 3` → `mosfet: 2`
   (L12 — firmware mosfet max is 2 commands).
3. §5.3 export oversize guard (needs the §5 decision first — warn vs refuse).

Items 1–2 are test/limit-constant corrections only; neither changes runtime
behaviour. They were **not** applied (§0) and must be re-verified by running
the suites after approval.

---

## 4. Regression tests — NOT RUN (§0)

**Exact status: no test suite was executed.** The §0 execution-risk notice
prohibits running, loading or sourcing the cloned content, which includes
every `node tests/*.test.cjs` invocation. No pass/fail numbers exist from
this task. Nothing below is a result.

Commands that were *intended* (for the approved run, from the clone root
`~/workspace/showduino-dev/showduino.com`):

```
node tests/studio-firmware-upload-policy.test.cjs   # + #102's 3-suite loop once merged
node tests/studio-shdo-v2.test.cjs
node tests/studio-firmware-limits.test.cjs
node tests/studio-lamp-authoring.test.cjs           # #101 branch only
node tests/studio-pixel-line.test.cjs               # #101 branch only
node tests/studio-ram-deploy-supplied-productions.test.cjs  # #101 branch only
```

Expected baselines from prior verified sources (not re-proven here): #101
8/8 CI success on its head; #102 4/4 CI success; #103 8/8 CI success; WS6
claimed 48/48 website tests on the Round 2 base (not this base). The
`37/37` figure sometimes quoted for #101 is a **local** run (the 3 new tests
are not wired into CI until #102 lands or the workflow file is updated —
which is exactly why #102's mechanism matters).

**Do not present any test result for this branch until the approved run
executes the commands above and records the output verbatim.**

---

## 5. Time Machine 69,403 B export vs the 48 KiB persist limit

### 5.1 The finding (WS6, verified as reported; byte figures from WS6)

- Persist limit: 48 KiB = 49,152 bytes (`SHOWDUINO_SHDO_MAX_BYTES`,
  `LIMITS.fileBytes`).
- Checked-in `time-machine-first-journey.shdo`: 73,809 B pretty-printed.
- Plain-compact export (same document without spacing, via
  `ShowduinoFirmwareLimits.serialise`): **45,920 B — fits.** Saved as
  `~/workspace/showduino-review/round3/reports/time-machine-first-journey.compact.shdo`.
- Canonical Studio Export-button file (`fromShdo` → `toShdo` → `serialise`,
  i.e. what Export .shdo actually writes): **69,403 B — does NOT fit.**
  Saved as `~/workspace/showduino-review/round3/reports/time-machine-first-journey.studio-export.shdo`.
  Studio itself flags it (`limits.inspect`: "The exported file is 67.8 KB;
  Persist to SD accepts up to 48 KB"). It still RAM-deploys and compiles to
  the same 392 cues.
- WS6's causal measurement: `toShdo` stamps every clip's action with
  enrichment — clips grow 34,000 → 58,006 compact bytes (+24 KB across 85
  clips). Delta export − compact = 23,483 B, consistent.

### 5.2 Root cause — corrected accounting (from reading main's `toShdo`)

WS6 attributes the growth to "cue-policy enrichment (`cueClass` on clip +
action, `label`, `value`, `notes`, `delayMs`, `durationMs`, device-name
`target`)". Reading main's `toShdo` (`js/studio-package.js`, clip mapping)
shows the accounting needs a correction:

- On **main**, `toShdo` **already** emits, for every clip: clip-level
  `target` (device name) and an `action` object with `type`, `label`,
  `targetDeviceId`, `target`, `delayMs: 0`, `durationMs`, `value`
  (audio filename or label), `notes`, and a cloned `params`. These fields
  are pre-Round-2 format, not Round 2 additions.
- The **only** Round 2 addition to the clip shape is `cueClass` (clip-level
  + action-level). At ~2 short strings per clip × 85 clips, `cueClass`
  accounts for only a few KB at most — it cannot explain a 23.5 KB gap.
- The bulk of the 23,483 B is therefore the **pre-existing `toShdo` action
  materialisation**: the checked-in file's clips carry compact params, and
  the `fromShdo` → `toShdo` round-trip materialises a full action object per
  clip (label, target name, value, notes, `delayMs: 0`, durationMs) plus
  clip-level `target`. ~276 B/clip × 85 clips ≈ 23.5 KB.

**Consequence for the fix:** slimming only `cueClass` will NOT bring the
export under 49,152 B. The effective lever is WS6 option (a) as written —
omit the display-only duplicated action fields (`label` / `value` / `notes` /
`target` / `delayMs` where they duplicate clip-level data) — while `cueClass`
must stay (it is the declaration). That is a format change to every Studio
export and needs the coordinator decision WS6 left open; it was not done
unilaterally here (and could not have been — §0).

### 5.3 The authoring guard — specified, not applied

Current behaviour on main (`exportCurrentProject`, `js/studio-projects.js`
~line 557): when the compact file still exceeds 48 KiB, `limits.inspect`
adds a `fileBytes` problem and export notifies WARN ("The P4 will refuse
this file: …") **but still downloads the file**. A user can therefore export
a 69,403 B file, attempt Persist to SD, and be refused at the console.

Specified guard (for the approved run, after the §5.2 decision):

- **Recommended (matches WS5's V01 export-error semantics):** in
  `exportCurrentProject`, after `limits.inspect`, if any problem has
  `field === 'fileBytes'`, throw an error naming the size and the limit
  (e.g. re-use `inspect`'s own detail: "The exported file is 67.8 KB;
  Persist to SD accepts up to 48 KB. Split the show into shorter
  productions.") instead of warning-and-downloading. RAM deploy is
  unaffected (it never persists the file). This makes the Export-button
  path refuse Time Machine until it is split or slimmed — which is the
  gate working as specified (WS5's integration test pins exactly this:
  Time Machine re-export refused V01, import warns + proceeds, deploy
  gate passes with a V01 warning).
- **Alternative (warn-only, no code change):** keep the current WARN
  behaviour. It is already accurate and names the limit; the failure then
  surfaces at Persist time, not at export time.
- **Do not** "fix" this by silently dropping fields at export time, and do
  not change `serialise`'s pretty/compact choice — the compact file is
  already the smallest faithful serialisation.

**Also note:** the plain-compact file (45,920 B) is a verified persistable
route for Time Machine today (WS6: validator PASS, firmware compiler OK
392 cues, Studio PASS 392 commands). The checked-in pretty source stays the
authoring source. M21 (11 real Time Machine audio files) is unchanged and
still blocks bench verification of the production.

---

## 6. WS4 / WS5 salvage verdicts (Studio side)

Both are based on the Round 2 integration base (`e132350`), **not** on main.
The decisive check was the main tree itself (directory listings, §3.1):
main has **no** `tools/shdo-validator/`, **no** `js/showduino-cue-policy.js`,
**no** `js/studio-validator.js`. Both workstreams' salvageable pieces depend
on those files. Neither can be dropped onto this branch as-is.

### 6.1 WS4 (cue policy) — sound idea, not salvageable onto this branch

Partial work: one uncommitted file, `round3/ws-policy/showduino.com/js/showduino-cue-policy.js`
(+104/−8 vs the Round 2 base). Read in full via `git diff` before the §0 notice.

What it does (coherent, well-commented): carried-class rule — the effective
class at dispatch is `max(derived-from-command, declared)`, so an author
upgrade survives and a downgrade attempt is ignored. New pure functions:
`classCode` / `classFromCode` (codes 0 none, 1 decorative, 2 production,
3 safety), `effectiveClass(derived, declaredCode)`,
`classMarker(cueClass)` → `'CLS:<code>:'` (6 bytes), `stripClassMarker`
(strict parse, malformed marker → whole text treated as command, so a
malformed marker can never smuggle a class change). Exported on
`window.ShowduinoCuePolicy`. The logic reads as correct on inspection
(marker indices check out: `CLS:2:` → digit at index 4, `:` at index 5).

Why not salvaged here:

1. **No firmware mirror.** The file header says it is the "JavaScript mirror
   of firmware `protocol/showduino_cue_policy.h` — keep the two in step."
   The WS4 diff touches only the JS file; the firmware clone in
   `round3/ws-policy/` is clean. Landing the JS side alone creates a
   documented divergence (Studio stamps/emits classes the P4 does not
   understand, incl. the `CLS:` wire marker the firmware never parses).
2. **No tests.** No test file was added or modified for the new functions;
   the existing `tests/studio-cue-policy.test.cjs` (Round 2 base) does not
   cover them. Per the brief, salvage only clearly correct, *tested* pieces.
3. **Wrong base.** `js/showduino-cue-policy.js` does not exist on main at all
   — the file itself is Round 2 work. Salvaging the +104 lines means porting
   the whole Round 2 cue-policy file plus this delta, plus the firmware
   mirror, plus tests. That is a workstream, not a salvage.

**Verdict: NOT salvaged. Outstanding:** port the Round 2 cue-policy file +
WS4 carried-class delta + firmware mirror + tests, as part of the Round 2
rebase / WS4 completion (register §4 step 8). The WS4 scope (emergency
signage never decorative; author upgrades preserved; M30 re-check; SUS-03;
SUS-12; Round 2 regressions) remains open.

### 6.2 WS5 (validator integration) — substantial, coherent, not salvageable onto this branch

Partial work: `round3/ws-validator/showduino.com`, 19 files modified + 7 new
(`git status` read before the §0 notice). Read in full: the new bridge
`js/studio-validator.js`, the new test
`tests/studio-validator-integration.test.cjs`, and the diffs to
`js/studio-deploy.js`, `js/studio-projects.js`, `studio.html`,
`docs/STUDIO_CREATOR_DEPLOYMENT.md`, `.github/workflows/website-browser-tests.yml`.

What it does (coherent, well-commented): a thin bridge
(`window.ShowduinoValidator`) over the canonical validator
(`tools/shdo-validator/shdo-validate.cjs`, UMD) with three gates —
`validateForExport` (size rule is an error: the file is persisted),
`validateForImport` (size rule is a warning: Studio re-exports compactly),
`validateForDeploy` (size rule is a warning: RAM deploy never persists).
Errors refuse the path with scene/cue/clip/track/device named in plain
language + P4 refusal code; warnings are shown and the path proceeds;
missing validator refuses rather than deploying unchecked. Wiring: deploy
gate in `studio-deploy.js` before `compileShdoForStage`; export/import
gates in `studio-projects.js`; `<script>` refs in `studio.html` (validator
before `studio-package.js`, so `validateShdo()` can delegate); 5 new
cue-class fixtures; integration test matrix (13 checks × import/deploy legs
+ export where authorable, round-trip stability, supplied productions incl.
Time Machine re-export refused V01 / deploy passes with warning, parity
fixture refused V07).

Why not salvaged here:

1. **Depends on the Round 2 validator, which is not on main.** The bridge
   calls `ShdoValidator.validateShdoText / validateShdoDocument` (V01–V23
   rules) from `tools/shdo-validator/shdo-validate.cjs`. That directory does
   not exist on main. The WS5 diff also modifies
   `tools/shdo-validator/shdo-validate.cjs` itself (+126 lines, incl. V04
   cue-class rules) — there is nothing on main to apply it to.
2. **Depends on Round 2 `studio-package.js` / `studio-deploy.js` /
   `studio-projects.js` shapes** (e.g. `validateShdo` delegation,
   `validateForDeploy` exposure). The diffs do not apply to main's versions
   (different base content, e.g. WS5's `studio-package.js` diff is 142 lines
   mostly replacing `validateShdo` with delegation).
3. **Untested as a set.** The integration test is thorough on paper, but it
   was never run against the modified tree (WS5 was cancelled before a test
   run), and it cannot run on main (missing validator + bridge + fixtures
   wiring). Per the brief, salvage only clearly correct, *tested* pieces.

**Verdict: NOT salvaged. Outstanding:** the whole WS5 scope — validator
integration into all six Studio paths (website import/export/deploy + S3
import/export/deploy) — as part of the Round 2 rebase / WS5 completion
(register §4 step 8). The bridge design and the integration test are the
right starting point; they should be re-based onto the Round 2 tree, run as
a set, and only then integrated. The S3 half depends on the bundle embedding
the validator file via the `studio.html` script reference (firmware-repo
embed work).

---

## 7. Website-side hygiene

- **No Studio dependency on the 4 blocked workflow files.** Verified by
  inspection: nothing in `js/`, `studio.html`, or `tests/` references
  `.github/workflows/`; the dependency runs the other way (workflows reference
  Studio files). The website `studio-validate.yml` is a CI file, not a
  runtime dependency, and it is present and current on main (it runs the
  upload-policy test #102 wires into). The 3 firmware workflow files live in
  the other repo (`new_showduino`) and are unaffected by any Studio change.
  The manual website workflow file must still not be applied (§2.4).
- **Merge-discipline finding (process, for the final report):** website PR #97
  was merged 2026-12-02 with 4 failing checks (`community-api`,
  `validate-studio`, `static-smoke`, `browser`). This was not re-verified
  from live GitHub state in this task (carried from the pinned facts /
  register); it stands as a process concern: a PR merged with failing checks
  is how the H20 overstatement and the un-wired #101 tests happened. The
  #101/#102/#103 sequence must not repeat it — each step re-runs the affected
  suites (locally, once §0 approval lands) and CI must be green before any
  branch is marked ready for review. No merge into main without Toby, in any
  case.

---

## 8. Outstanding Studio items (after this task)

1. **§0 approval**, then: create `muse/dev-studio-integration-2026-12-07`,
   fetch #101/#102/#103, merge in the §2.1 order, run the §4 commands,
   record verbatim results.
2. **#103 assertion flip** at the Round 2 rebase (register step 5), with the
   §2.3 comment — not on this branch.
3. **Time Machine export decision** (§5.2–§5.3): slim `toShdo` (omit
   display-only duplicated action fields; keep `cueClass`) vs accept
   persist-via-compact / RAM-only, plus the export-refuses-oversize guard.
   Coordinator/Toby decision; format change to every Studio export.
4. **M14 / L12 constants** (§3.7 items 1–2) — apply + verify by test run.
5. **Lamp + ambience compilers** on the Studio side (H09/H10) — #101 scope,
   then Round 2 `compileAmbience` at rebase; until then the validate/deploy
   mismatch (§3.2) stands.
6. **WS4 + WS5 completion** (§6) on the Round 2 base — cue-policy
   carried-class + firmware mirror + tests; validator into all six Studio
   paths + S3 bundle embedding.
7. **M21** — 11 real Time Machine audio files (or measured lengths) from Toby.
   Nothing fabricated. Blocks bench verification of Time Machine.
8. **M28** (range check skipped for undeclared/offline pixel regions),
   **M12** (pixel defaults Studio 80/70 vs firmware 100/0 — not re-verified
   here), **MOSFET compile parity** (H11/M30 — authoring file not line-read),
   **save/autosave failure paths** (not read) — all still open, none verified
   in this task.
9. **S3 bundle reflash** (WS6 bundle `7b7a9c1e5512`, Round 2 base) and all
   bench tests — out of scope here, no hardware, no bench claim made.

## 9. Files

- This report: `~/workspace/showduino-dev/IMPLEMENTATION_STUDIO_2026-12-07.md`
- Fresh clone (untouched apart from the clone): `~/workspace/showduino-dev/showduino.com`
  (main `06820c8f`, no branch created, no commits — §0)
- No other files were written by this task.
