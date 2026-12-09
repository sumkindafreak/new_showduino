# S3 Studio overlay — deliberate divergences (AUD-C07)

The website (`sumkindafreak/showduino.com`, `studio.html` + `js/` + `css/`) is
the canonical source for Studio. The embed script
(`tools/embed-webui/embed_webui.py`) fetches every file the website
`studio.html` references from the website repo at the recorded commit, and
only files in this directory override that. **Do not reintroduce an override
of a canonical module** — the drift check
(`tools/embed-webui/check_overlay_drift.py`, run by `embed-s3-studio.yml`)
fails the build if any file in this directory is byte-identical to the
website copy (delete it instead) or differs without being listed below.

Verified converged (2026-12-04, website main `06820c8f`): the website now
carries the S3 time-aware pixel allocator
(`js/showduino-pixel-authoring.js:allocatePixelSegments` — slot reuse after
`startMs + durationMs`, shared by `studio-firmware-limits.js`), the
`p4-ambience` audio routing (`js/studio-package.js:59,83`), and ESTOP-pixel
handling (`js/studio-package.js:68-69,190-199`,
`js/studio-deploy.js:279,455-492`). The S3 copies of those modules are
canonical, not overlays, and nothing in this directory overrides them.

## Converged — deleted 2026-12-04 (website copy is ahead, no S3-only need)

| File | Why the website copy wins |
|---|---|
| `studio.html` | Website is ahead (W01–W83: skip link/a11y, first-show, preview/reset, CSP-safe `studio-actions.js`, LAN card, `studio-sounds`/`studio-lan-connection`/`timeline-undo`/`timeline-touch`/`studio-hardware-status`). The embed script now pulls those scripts in automatically. S3 loses its old "CREATOR MODE" header chip and inline transport controls — cosmetic only. |
| `js/timeline.js` | Website is ahead (W002 untrusted-value escaping, W003 re-init guards, W005 24px touch targets, aria labels). |
| `js/studio-v4.js` | Website is ahead (W38 speed default 50 / range 1–100, LAN card, first-show, data-sd-click delegation instead of inline handlers). |
| `js/studio-mobile.js` | Website is ahead (first-show integration, audio-file status, speed 1–100/50, pixel "line" field removed, live-layer track binding). |
| `js/timeline-professional-inspector.js` | Website is ahead (W004 audio-file status via `studio-audio-check`, fade/pan/rate clearing, W37/W38 speed + pixel-count fixes, DMX channel write fix). |
| `js/showduino-mosfet-authoring.js` | Website is ahead (AUD-H11: `firmwareU32` fallback semantics, `safeOff=false` rejected, `state:false` → OFF, end-OFF only when `durationMs > 0`). The overlay was still clamping and emitting end-OFF unconditionally. |
| `css/studio-v4.css` | Website is ahead (top bar / context strip layout, touch sizes, build-show workspace). |
| `css/studio-mobile-simple.css` | Website is ahead (same layout fixes; the website mobile theme is now green `#78ff43` "stage-green" where the overlay kept teal `#00ffc8` — the S3 mobile Studio changes colour with this convergence; see flag for Toby below). |

## Deliberate divergences — kept (drift-check allow-list)

<!-- DRIFT-ALLOW-LIST: one `path` per line; the drift check reads this block. -->
<!-- BEGIN DRIFT-ALLOW-LIST
js/api.js
js/audio_browser.js
js/studio-live-layers.js
js/studio-responsive-editor.js
END DRIFT-ALLOW-LIST -->

| File | Reason | Owner | Review by |
|---|---|---|---|
| `js/api.js` | S3-only transport: Audio Node inventory via `/api/system` + `/api/command` (`INVENTORY:` pages, 48-file cap). The website talks to `/audio/list`, `/audio/play` etc., which do not exist on the S3. **Exact difference (re-diffed 2026-12-04 against website branch `muse/round2-s3-timemachine-website` @ `0006bb4`): one hunk only, overlay lines 95–142 vs website lines 95–100 — the audio methods `listAudioFiles()` (paged `/api/system` inventory read + `INVENTORY:<page>` via `/api/command`), `_nodeCommand()`, `playAudio`/`stopAudio`/`pauseAudio`/`resumeAudio`/`setAudioVolume` (all via `AUDIO:NODE:<verb>` over `/api/command`). Every other line is byte-identical to the website copy. Cannot converge: the S3 exposes no `/audio/*` endpoints, and the website cannot adopt the S3 transport without changing the live site. | Firmware team | 2027-02-01 |
| `js/audio_browser.js` | S3 truth: upload disabled ("Copy files to the Audio Node SD card; upload through Comms is not implemented"), inventory wording, preview confirmation. The website offers an upload that cannot work on the S3. **Exact difference (re-diffed 2026-12-04, same website commit): 8 small hunks only — overlay lines 47–48 (upload button disabled with S3 wording, no `_triggerUpload` listener), 105–106 (`_loading` guard), 109 ("Reading Audio Node SD inventory…"), 115 ("N file(s) on Audio Node SD"), 118 ("Could not read Audio Node files: …"), 121 (`finally { this._loading = false; }`), 137 ("No audio files reported by Audio Node. Copy supported files to its SD card, then Refresh."), 195–199 (`_preview` awaits `playAudio` and reports "Preview not confirmed: …"). Everything else is byte-identical. Cannot converge: the differences are the S3's real capabilities (no upload endpoint, inventory from the node). | Firmware team | 2027-02-01 |
| `js/studio-live-layers.js` | S3-only file (no website equivalent): binds clips to device tracks (`trackForClip`/`bindClip`). Used by the website `studio-mobile.js` via guarded `window.ShowduinoLiveLayers?.` calls. **Exact status (re-checked 2026-12-04): there is no website equivalent to converge to, and no caller left — the converged website `studio-mobile.js` contains no `LiveLayers` reference at all, and the converged website `studio.html` does not load this file. The file self-installs on `DOMContentLoaded` *if* loaded (exposes `window.ShowduinoLiveLayers`, polls `/api/system` every 8 s, builds live layers for P4 pixels, `p4-ambience`, Audio Node, lamp, pixel and MOSFET nodes), but on the S3 it is embedded and never loaded, so it is currently dormant. Deleting it is safe today and is a one-line decision for Toby; it is kept so the live-layer binding can be re-enabled with two `<script>` tags instead of being rewritten.** | Firmware team | 2027-02-01 |
| `js/studio-responsive-editor.js` | S3-only file (no website equivalent): responsive-editor CSS/behaviour for the S3-hosted Studio. **Exact status (re-checked 2026-12-04): no website equivalent, no caller, not loaded by the converged website `studio.html`. It self-installs on `DOMContentLoaded` *if* loaded (injects the responsive stylesheet, exposes `window.ShowduinoResponsiveEditor`), but on the S3 it is embedded and never loaded, so it is currently dormant. Same delete-vs-keep decision as `studio-live-layers.js`.** | Firmware team | 2027-02-01 |

Note: `js/studio-live-layers.js` and `js/studio-responsive-editor.js` are
embedded by the build (the embed script includes every overlay file) but are
**not loaded by the converged website `studio.html`** — they are dormant
until the website adopts them or the S3 page loads them again. If the
live-layer track binding matters on the S3, that is a reason to re-add two
`<script>` tags to a (new, minimal) overlay `studio.html`, not to fork the
whole page again. Flagged for Toby — see the AUD-C07 commit message.

## Round-2 convergence check — 2026-12-04

Re-diffed all 4 overlay files against the website branch
`muse/round2-s3-timemachine-website` @ `0006bb4` (the branch carrying
the AUD-H10 deploy half / AUD-H21 Time Machine fix). **None of the 4 can
be deleted:** `api.js` / `audio_browser.js` differ only in the S3-only
audio transport/capability hunks detailed above, and the other two have
no website equivalent. The overlay is therefore converged as far as it
can be — 4 files, 4 allow-listed divergences, drift check green — and
the remaining work is regeneration + reflash, not further convergence.
The drift check was re-run against the same website commit and passes.
Bundle regenerated from that website commit in this pass — see
`tools/embed-webui/last-build.json` (authoring commit `0006bb4`).
## Which Studio build is this? (validator §5)

Three builds can differ, and only one runs on the hardware: the public
website Studio, the embedded `/studio/` snapshot in the S3 flash image,
and the S3 system console. The website is canonical for *authoring*; the
S3 snapshot is what the hardware actually *runs*. If they disagree, trust
the S3's on-device identity, not the website.

**Source commit (repo side).** Every generated bundle records the website
commit it was built from: `tools/embed-webui/last-build.json`
(`authoringStudio.commit`) and the generated header
(`SHOWDUINO_AUTHORING_SOURCE_COMMIT`). The bundle in this tree was
regenerated in the Round-2 S3 pass from website branch
`muse/round2-s3-timemachine-website` @ `0006bb4` — build hash
`caf96e6b4016`, 54 assets — superseding the 2026-12-03 bundle
(website main `06820c8f`, build hash `1f712faafdda`).

**Check it on-device.** `GET /api/comms` on the S3 returns `webuiBuild`
(the build hash), `webuiBuildUtc`, `assetCount`, `assetBytes` and
`rawAssetBytes`. Match `webuiBuild` against `buildHash` in
`last-build.json` — that row names the source commit. The S3 does not
itself serve the authoring commit, so the match goes through
`last-build.json`.

**The overlay may intentionally differ.** Only the four allow-listed files
above are S3-only by design (`js/api.js`, `js/audio_browser.js`,
`js/studio-live-layers.js`, `js/studio-responsive-editor.js`). Every other
`/studio/` file must be byte-identical to the website at the recorded
commit; the drift check (`tools/embed-webui/check_overlay_drift.py`)
enforces that. A difference outside the allow-list is drift, not a
feature — regenerate or delete the override.

**Stale-bundle warning.** The C07 overlay convergence (12 files → 4) and
the regeneration from it have landed in this tree (build
`caf96e6b4016`, 54 assets), but the on-device bundle is still whatever
was last flashed — until the S3 is reflashed, the on-device `webuiBuild`
will not match the committed build. Do not treat a generated bundle as
evidence of a successful flash — check `/api/comms` after flashing.

## Regeneration

Regenerate from current website main after this lands (the embed workflow
does it on merge and every 6 hours) and verify the reported source commit in
`tools/embed-webui/last-build.json`, then bench-test the reflashed S3. Do not
treat a generated bundle as evidence of a successful flash.
