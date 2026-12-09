# Studio overlay convergence

Audit C07: the website is the canonical source for the SHDO model, package, deploy compiler, pixel authoring, firmware limits, audio checks and pixel constants. Do not reintroduce overrides of these modules. The embedded build must include all seven. The embedding script records the exact website commit and remaining overlay paths.

**Merge dependency (from the original convergence note, still open):** website PR [#100](https://github.com/sumkindafreak/showduino.com/pull/100) must land and pass CI before this branch merges. It brings the embedded ambience routing, time-aware allocation and strict hostname validation into the canonical website, retaining website audio and ESTOP pixel support. Otherwise removing the overlays would regress those capabilities.

Remaining UI, API, offline and authoring overlays require individual diff and offline browser verification. Their retention is temporary, not a claim of parity. The firmware team owns review before the February 2027 release. Regenerate from current website main after both merges and verify the reported source commit, then bench-test the reflashed S3. Do not treat a generated bundle as evidence of a successful flash.

## Deleted 2026-12-07 (Round 3 WS6, dormant files)

| File | Why it was deleted |
|---|---|
| `js/studio-live-layers.js` | **Dormant, no active dependencies.** Dependency check re-run 2026-12-07 against the website clone in this workspace (`muse/dev-studio-integration-2026-12-07` @ `618971d`) and this firmware tree: no reference in the website repo (`studio.html`, `js/`, `docs/`, `tests/`), no reference in the firmware repo outside this directory and the regenerated `last-build.json`, no reference in CI or in the other overlay file, and no loader — the website `studio.html` does not load it. It self-installed on `DOMContentLoaded` *if* loaded; embedded but never loaded, so deleting it changes no running behaviour. Live-layer binding can be re-added later with two `<script>` tags if Toby wants it. |
| `js/studio-responsive-editor.js` | **Dormant, no active dependencies.** Same dependency check 2026-12-07: no reference anywhere outside this directory and the regenerated `last-build.json`; no caller; not loaded by the website `studio.html`. It self-installed on `DOMContentLoaded` *if* loaded; embedded but never loaded, so deleting it changes no running behaviour. |

Also removed in this pass (not an overlay file, but the same dead-asset class):
`css/studio-mobile-v4.css` was force-included in every bundle by
`AUTHORING_DYNAMIC_FILES` in `tools/embed-webui/embed_webui.py`, but nothing
loads it — `js/studio-mobile.js` loads `css/studio-mobile-simple.css`
(stage-green) instead, and the v4 sheet is referenced nowhere else in either
repo. The tuple and its consuming loop were removed from the embed script, so
the bundle no longer ships a dead teal stylesheet. The S3 mobile accent stays
green (`#78ff43` stage-green via `studio-mobile-simple.css`; the desktop
accent is green `#76ff43`/`#74ff42` via `css/showduino-studio-theme.css`,
which loads after the teal fallback default in `css/studio-v4.css`).

## Deliberate divergences — kept

| File | Reason |
|---|---|
| `js/api.js` | **KEPT — WS6's convergence does NOT apply on this tree.** Round 3 (ws-studio) deleted this file because the Round 3 website branch `muse/round3-studio-website` @ `041d20f` carried the AUD-M03 S3 audio transport (`GET /api/system` + `POST /api/command` with `AUDIO:NODE:<verb>`) and was strictly ahead. That branch is **not in this workspace**: the website clone here (`muse/dev-studio-integration-2026-12-07` @ `618971d`, and website `main` @ `06820c8f`) still ships the old client, which POSTs to `/audio/play`, `/audio/stop`, etc. — routes no firmware serves — and has no `/api/system`, no `AUDIO:NODE:` transport and no `resetPixelGlobalBrightness()`. The overlay copy (185 lines) is the S3's only working Studio audio transport (Audio Node inventory paging via `/api/system`, `_nodeCommand` via `POST /api/command`). Deleting it here would remove that transport from the bundle. **Re-check before deleting:** re-diff against the website once AUD-M03 (or its equivalent) has landed on a website branch available here, and only delete when the website copy is verified ahead hunk by hunk. |
| `js/audio_browser.js` | S3 truth: upload disabled ("Copy files to the Audio Node SD card; upload through Comms is not implemented"), inventory wording, preview confirmation. The website offers an upload that cannot work on the S3. **Exact difference (re-diffed 2026-12-07 against the website clone @ `618971d`): the same 8 small hunks as Round 3 — overlay lines 47–48 (upload button disabled with S3 wording, no `_triggerUpload` listener), 105–106 (`_loading` guard), 109 ("Reading Audio Node SD inventory…"), 115 ("N file(s) on Audio Node SD"), 118 ("Could not read Audio Node files: …"), 121 (`finally { this._loading = false; }`), 137 ("No audio files reported by Audio Node. Copy supported files to its SD card, then Refresh."), 195–199 (`_preview` awaits `playAudio` and reports "Preview not confirmed: …"). Everything else is byte-identical. Cannot converge: the differences are the S3's real capabilities (no upload endpoint, inventory from the node).** |

## Not converged on this tree

The Round 3 ws-studio tree recorded earlier convergences (deletions of
`studio.html`, `js/timeline.js`, `js/studio-v4.js`, `js/studio-mobile.js`,
`js/timeline-professional-inspector.js`, `js/showduino-mosfet-authoring.js`,
`css/studio-v4.css`, `css/studio-mobile-simple.css`) against its Round 2
base. Those files are **still present as overlays on this tree** — main
(`c0c2ddff`) never took the Round 2 overlay deletions, and the Round 3
website branch they were diffed against is not available here to re-verify
them. They are out of scope for this pass: each needs its own re-diff
against the current website before it can be deleted. Do not treat the
ws-studio convergence table as the state of this tree.

## Which Studio build is this?

Three builds can differ, and only one runs on the hardware: the public
website Studio, the embedded `/studio/` snapshot in the S3 flash image,
and the S3 system console. The website is canonical for *authoring*; the
S3 snapshot is what the hardware actually *runs*. If they disagree, trust
the S3's on-device identity, not the website.

**Source commit (repo side).** Every generated bundle records the website
commit it was built from: `tools/embed-webui/last-build.json`
(`authoringStudio.commit`) and the generated header
(`SHOWDUINO_AUTHORING_SOURCE_COMMIT`). See `last-build.json` for the
build hash and asset inventory of the bundle in this tree.

**Check it on-device.** `GET /api/comms` on the S3 returns `webuiBuild`
(the build hash), `webuiBuildUtc`, `assetCount`, `assetBytes` and
`rawAssetBytes`. Match `webuiBuild` against `buildHash` in
`last-build.json` — that row names the source commit. The S3 does not
itself serve the authoring commit, so the match goes through
`last-build.json`.

**Stale-bundle warning.** The overlay changes and the regeneration in this
pass have landed in this tree, but the on-device bundle is still whatever
was last flashed — until the S3 is reflashed, the on-device `webuiBuild`
will not match the committed build. Do not treat a generated bundle as
evidence of a successful flash — check `/api/comms` after flashing.

## Regeneration

Regenerate from the current website clone (`SHOWDUINO_AUTHORING_ROOT=<website clone> python3 tools/embed-webui/embed_webui.py`, as the embed workflow does) and verify the reported source commit in `tools/embed-webui/last-build.json`, then bench-test the reflashed S3. Do not treat a generated bundle as evidence of a successful flash. Never merge `WebAssets.generated.h` from another branch — regenerate it; main has newer bundle regens than any workstream tree.
