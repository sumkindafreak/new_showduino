# Showduino Website — Fix Tracker W01–W83

- **Repo:** `sumkindafreak/showduino.com` (website only), `main` @ `850dea084320a45fb89b584507eda1514662b8dd`
- **Source review:** `~/workspace/showduino-website-review/BUG_REVIEW.md` (2026-12-02, 83 findings: 4 Critical, 17 High, 32 Medium, 30 Low)
- **Work date:** 2026-12-02. Patches authored only — nothing applied to a live repo, run, built, tested, pushed, merged, or PR'd.
- **Status vocabulary:** Fixed = patch authored in full · Partial = patch authored but a named step still needs a decision or live verification · Needs decision = blocked on Toby's explicit choice · Needs live verification = complete on paper, provable only against the live service · Deferred = deliberately not done, with reason (0 in this run) · Dropped = finding invalid as written, patch withdrawn (1 in this run: W50).
- **Test evidence: NO tests were run.** A local clone/copy step failed an execution-risk check, so no git, npm, node, python, build, or test command was run on repo content by any worker. Every row states the test that *should* be run. Do not mark any finding verified until its named test has actually run and passed.
- **Branch status: NO local branch was created.** The `muse/website-fixes-w01-w83` branch does **not** exist locally — `cp -a` of the review clone plus `git checkout -b` failed an execution-risk check (git hooks in the copied tree can run code). The partial copy at `fixes/repo/` is untrusted and must not be used. Patches live as authored files under `fixes/patches/<group>/PATCHES.md` (exact old_text → new_text edits + full new-file contents). To apply: use the GitHub API (`push_files` on a new branch `muse/website-fixes-w01-w83`) from a trusted checkout, or a fresh local clone after explicit user go-ahead. Do NOT push or create a PR until Toby approves.
- **W04 decision (Toby, 2026-12-02):** GitHub Pages serves the site; Cloudflare provides the address/DNS for `show-duino.com` — not Cloudflare Pages, not Firebase Hosting. Assumption recorded: whether Cloudflare is DNS-only vs proxied (orange-cloud) is not determinable from the repo. All W04/W05/W06/W28/W30 patches proceed on the GitHub-Pages-serves + Cloudflare-address basis.

## Counts

| Status (primary) | Count | Findings |
|---|---|---|
| Fixed (patch authored) | 38 | W02, W03, W08, W09, W12, W13, W14, W15, W16, W20, W22, W23, W24, W25, W27, W29, W31, W32, W33, W34, W35, W36, W39, W40, W43, W46, W49, W51, W52, W53, W54, W56, W57, W61, W68, W69, W81, W42* |
| Partial | 29 | W01, W04, W05, W06, W10, W11, W17, W18, W26, W37, W38, W47, W48, W55, W58, W62, W63, W64, W65, W66, W67, W71, W72, W73, W75, W79, W80, W82, W83 |
| Needs decision | 9 | W07, W19, W21, W28, W30, W44, W70, W76, W78 |
| Needs live verification | 6 | W41, W45, W59, W60, W74, W77 |
| Dropped (invalid as written) | 1 | W50 |
| Deferred | 0 | — |
| **Total** | **83** | |

\* W42 is counted as Fixed but ships a `[RETENTION PERIOD]` placeholder that must be filled before publishing. Secondary flags overlap the primary counts: W26 also needs a decision; W37/W38 also need firmware verification; W06/W07/W11/W17 also need live verification; W59 needs a decision (confirm all subdomains HTTPS) as well as live verification.

Per-group counts: Criticals W01–W04: Fixed 2, Partial 2. Highs W05–W21: Fixed 8, Partial 6, Needs decision 3. Mediums W22–W53: Fixed 20 (+W42), Partial 5, Needs decision 3, Needs live verification 2, Dropped 1 (W50). Lows W54–W83: Fixed 7, Partial 16, Needs decision 3, Needs live verification 4.

## Patch files (per group)

| Group | PATCHES.md | TRACKER.md |
|---|---|---|
| Criticals W01–W04 | `fixes/patches/criticals/PATCHES.md` | `fixes/patches/criticals/TRACKER.md` |
| Highs W05–W21 | `fixes/patches/highs/PATCHES.md` | `fixes/patches/highs/TRACKER.md` |
| Mediums W22–W53 | `fixes/patches/mediums/PATCHES.md` | `fixes/patches/mediums/TRACKER.md` |
| Lows W54–W83 | `fixes/patches/lows/PATCHES.md` | `fixes/patches/lows/TRACKER.md` |

## Full table — W01–W83

### Criticals

| Finding | Status | Files changed (patch) | Needs decision / live verification |
|---|---|---|---|
| W01 — No age gate at all | Partial | `account.html`; `js/account-page.js`; `js/cloud/supabase-service.js`; `terms.html`; `privacy.html`; new `supabase/migrations/20261202120000_w01_age_gate_14plus.sql`; new `tests/w01-age-gate.test.cjs` | LIVE: migration apply (backup + branch first); live Google-OAuth return test; confirm `creator_publications`/`shared_shows` table names |
| W02 — Panel `<script>` blocks never execute | Fixed | `js/panels.js` (16 `window._*` to module scope, 6 `<script>` deleted, `PanelManager.bindPanel()`); `app.js`; `tests/studio-panels.test.cjs` | None (manual Studio check recommended) |
| W03 — Timeline reopen stacks handlers/timers | Fixed | `js/timeline.js` (guards, single dispatcher, interval store/clear); `js/timeline-fx-daw.js`; `js/timeline-mixer.js`; new `tests/w03-timeline-reopen.test.cjs` | None (manual multi-open check recommended) |
| W04 — Deployment host claimed three ways | Partial | `_headers` + `_redirects` deleted (loss documented); `firebase.json`/`functions/`/`firestore.rules`/`FIREBASE_SETUP.md` → `archive/firebase-hosting-retired-2026-12-02/`; `preview/` + `HauntSyncForum_Configured/` removed from published tree; `DEPLOY.md` rewritten; W002 §1 superseded; new `docs/GITHUB_PAGES_SECURITY_HEADERS.md`; `CNAME` kept | LIVE: confirm Cloudflare DNS-only vs proxied; live header probe; smoke expectations updated to GitHub Pages reality. DECIDED by Toby: GitHub Pages serves |

### Highs

| Finding | Status | Files changed (patch) | Needs decision / live verification |
|---|---|---|---|
| W05 — Extensionless URLs depend on host clean-URL behaviour | Partial | 9 pages canonical + `og:url` → `.html`; `sitemap.xml` 15 URLs → `.html`; `_headers`/`_redirects` labelled inert; new `docs/DEPLOYMENT_HOST_GITHUB_PAGES.md` | GAP: no server 301/pretty URLs on GitHub Pages — needs Cloudflare Bulk Redirects (live dashboard) or stub pages |
| W06 — `_headers` security headers may not be live | Partial | `_headers` comments (inert on GH Pages; "enforced" → intended/unverified); `website-production-smoke.yml` scheduled probe now strict; new `docs/DEPLOYMENT_HOST_GITHUB_PAGES.md` | LIVE: Cloudflare Transform Rules reproducing `_headers` set; record owning config + probe in W002 §2; reconcile §5 "report-only" |
| W07 — Preview + legacy Firebase forum only hidden by `_redirects` | Needs decision | Patch prepared only: `preview` + `HauntSyncForum_Configured` → `archive/retired-*` (or `git rm -r`); `archive/README.md`; `robots.txt`; smoke workflow probe swap | DECISION: (A) delete from branch (recommended) vs (B) private repo vs (C) auth gate. LIVE: `hauntsync-forum-4b992` Firestore rules or disable/delete project. Moving to `archive/` alone does NOT unpublish on GitHub Pages |
| W08 — CSP inline-hash check runs nowhere | Fixed | New `js/support-form.js`; `support.html` inline handler → external deferred script; `website-static-smoke.yml` adds `node tools/csp-inline-hashes.mjs --check` | Follow-up: regenerate `_headers` hash list after move (one hash goes stale) |
| W09 — Timeline reopen restores stale snapshot | Fixed | `js/timeline.js` (restore deleted; canonical `showduino_project_<id>` path); new `tests/studio-timeline-show-swap.test.cjs` | None; W15 depends on this |
| W10 — No cross-tab revision/conflict handling | Partial | `js/studio-projects.js` (revision + bump, stored-revision check, conflict prompt, `storage` listener, pause/resume exports); new `tests/studio-cross-tab-conflict.test.cjs` | DECISION/FOLLOW-UP: cloud guard needs server RPC `save_project_if_newer` + migration — not authored |
| W11 — Pixel segment-slot rule not shared | Partial | `js/showduino-pixel-authoring.js` (`allocatePixelSegments()`); `js/studio-deploy.js` (single allocation pass); `js/studio-firmware-limits.js` (counts distinct segments) | LIVE/VERIFY: firmware truth 1–16 vs 1–32 — check `protocol/showduino_shdo.h` / `showduino_deploy.h` in `new_showduino` before choosing |
| W12 — Timeline Export/Import bypass canonical SHDO | Fixed | `js/timeline.js` (`_exportJSON`/`_importJSON` → `ShowduinoProjects.exportCurrentProject()`/`importProject()`) | Follow-up: clear stale Timeline undo stack after import |
| W13 — No quota handling; failed autosaves silent | Fixed | `js/studio-projects.js` (quota-aware helper, prune-before-write, save-state error, event, 30s backoff); `app.js` | Assumption: `#studio-save-state` in `studio.html` per review, not re-verified — code guards for missing element |
| W14 — Deleting open show / Clear All Data undone by autosave | Fixed | `js/studio-projects.js` (`deleteLocalProject()`, wipe flag); `js/timeline.js` (Project Browser delete); `js/panels.js` (`_clearAutosave` all 3 key families, `_clearAllData` pauses autosave + wipe flag) | Note: `_clearAutosave` now destructive by design — confirm dialog + renamed button make it explicit |
| W15 — Autosave recovery snapshots unreachable | Fixed | `js/panels.js` (Recovery section in Settings → `show-recovery`); `js/studio-actions.js` | Depends on W09 |
| W16 — Member post-image lifecycle broken | Fixed | `js/cloud/hauntsync-community.js` (`createPost`/`updatePost`/`deletePost` mirror avatar pattern; `removePostImage()` helper) | Follow-up: orphan sweep (periodic admin reconciliation) needs decision on where it runs |
| W17 — Hidden/deleted images stay public | Partial | `js/cloud/hauntsync-community.js` (`admin.moderate` deletes file on hide/remove); `js/hauntsync-feed.js` copy; `profile.html` copy; `privacy.html` paragraph; draft migration `20261202000000_w017_private_community_images.sql` | LIVE: (a) private bucket + signed URLs needs live Supabase change — designed, not claimed fixed. Confirm `admin.moderate` action strings at apply time |
| W18 — `createCheckoutSession` accepts any priceId/planKey | Partial | `functions/index.js` (server `PLANS` allowlist via `STRIPE_PRICE_*`, client priceId ignored, unknown plan → 400, webhook price check); `js/payments/stripe-service.js` (sends only `planKey`) | DECISION/GATE: real Stripe price IDs must be supplied from Stripe dashboard; do not enable payments without patch + IDs + live test checkout |
| W19 — Orphaned legacy timeline `script.js` + `gorefxtimeline` | Needs decision | Patch prepared only: `git rm script.js gorefxtimeline`; `_redirects` line `/gorefxtimeline → /retired` (record only — inert on GH Pages) | DECISION: Toby must approve deletion (recoverable via git history). Alternative rebuild as `gorefx-timeline.html` needs its own decision |
| W20 — `studio-validate.yml` no Node pin | Fixed | `.github/workflows/studio-validate.yml` (`setup-node@v4` Node 22; `setup-python@v5` Python 3.12) | Align Python 3.12 with other workflows if they pin differently |
| W21 — No backup tool / parity regenerator / docstring check | Needs decision | No code invented. New `docs/BACKUPS_AND_COVERAGE.md` (manual-only backups recorded; docstring claim put to decision) | DECISION: accept manual-only backups or commission automated tested backup (+ restore drill); adopt docstring standard + CI check or drop claim |

### Mediums

| Finding | Status | Files changed (patch) | Needs decision / live verification |
|---|---|---|---|
| W22 — Legacy pages are meta-refresh stubs | Fixed | `_redirects` (+10× 301 lines); delete 5 stub HTML files | Curl each URL, expect 301 |
| W23 — `creator.html` no canonical, dup title | Fixed | `creator.html` head; `js/hauntsync-public-creators.js` (dynamic title/meta) | — |
| W24 — Skip links point at missing `#main` | Fixed | `terms.html:37`, `privacy.html:37`, `guidelines.html:22` (+ skip link added) | A11y test may not cover these pages |
| W25 — `404.html` relative asset paths | Fixed | `404.html` root-relative; `retired.html` defence in depth | Visit `/foo/bar` on preview |
| W26 — Nav/footer inconsistent | Partial | `js/site-nav.js` (canonical nav/footer + normaliser); creator/creators/guidelines footers; `retired.html` chrome | DECISION: Account in main nav? JS injection vs build-time include? Patch implements injection + Account=yes |
| W27 — `sitemap.xml` omits `creator.html` | Fixed | `sitemap.xml` (+1 `<url>` for `/creator`) | — |
| W28 — Deploy docs stale/contradictory | Needs decision | Delete 4 deploy docs + 2 scripts (FLAGGED, do not apply unapproved); new `docs/DEPLOY.md`; correct W002 per W04 | DECISION: delete vs one-page pointers |
| W29 — `_redirects` 302 for retired routes | Fixed | `_redirects` (28 rules 302→301; add `/gorefxtimeline`, `/Showduino_Manual.docx` → `/retired` 301; served-routes comment) | Minor: move manual to `archive/` instead of redirecting, if Toby prefers |
| W30 — `firebase.json` would serve whole repo | Needs decision | Move `firebase.json`, `firestore.rules`, `functions/` → dated `archive/` + README (FLAGGED); fallback hardening if retained | DECISION: archive vs delete. Aligned with W04 (Firebase retired) |
| W31 — `runtime-config.example.js` drifted | Fixed | `config/runtime-config.example.js` (full rewrite, values blanked, `supabase` block added); new `tests/runtime-config-shape.test.cjs` | Live publishable key NOT reproduced (blanked by design) |
| W32 — Settings values never applied | Fixed | `js/panels.js` (`_saveSettings`/`_loadSettings`); `js/studio-projects.js` (`ShowduinoSettings`, single autosave timer); `js/timeline.js:52` (snap from settings) | Depends on W02 |
| W33 — Reset Preview can reach PANIC path | Fixed | `app.js` (remove `panic()` listener); new `tests/studio-reset-preview.test.cjs` | Ordering bug reported, not observed live |
| W34 — Ctrl+S triggers two saves | Fixed | `js/studio-projects.js` (ONE handler); remove Ctrl+S from `timeline.js:1373`, `timeline-fx-daw.js:290–310`; `app.js` `window.saveProject` → delegating shim | — |
| W35 — `play()`/`pause()`/`stop()` throw, panel closed | Fixed | `js/timeline.js:1185–1215` (cancel first, null-check button); `js/studio-actions.js` (preview-play/pause guard + log) | Fuller fix (transport state in `state.transport`) noted as follow-up |
| W36 — Three divergent save key families | Fixed | `js/studio-projects.js` (`ShowduinoPersistence` + orphan migration); `js/timeline.js:1384,1404`; `app.js` save/load delegate | — |
| W37 — Pixel inspector count edits ignored field; line limits disagree | Partial | New `js/showduino-pixel-constants.js`; inspector, `studio-v4.js:320`, authoring `734–775` | VERIFY: real P4 line limit (1–16 vs 1–32) unverified against firmware/bench |
| W38 — Effect case + speed defaults disagree | Partial | `js/showduino-pixel-constants.js` (enum + normaliser); deploy, authoring, projects, fx-daw, v4, timeline, inspector | VERIFY: firmware effect-name case unverified |
| W39 — Google sign-in disabled; hard-coded return URL | Fixed | `js/cloud/supabase-service.js` (`googleRedirectTo()` + allowlist); `js/account-page.js` (hide dead button); example config "off by design" | — |
| W40 — `safeReturnUrl` throws on relative URLs | Fixed | `functions/index.js:35–40` (`new URL(value, appUrl)` + try/catch); error responses no longer return `err.message` | If checkout moves to Supabase, port this function |
| W41 — Account deletion strands "banned" account | Needs live verification | `functions/index.js:172–213` (reorder: data first, ban/delete Auth last; idempotent ban; retry-safe state); `js/account-page.js:143–151` | VERIFICATION GAP: `deleteMyAccount` NOT found in 850dea0 `functions/index.js` — apply only if it exists on patched branch, else already resolved by removal |
| W42 — Retained reports/moderation undisclosed | Fixed* | `privacy.html` (retention disclosure); `deleteMyAccount` avatar deletion (conditional on W41 gap) | DECISION: retention period value — patch ships `[RETENTION PERIOD]` placeholder, do not publish unfilled |
| W43 — Privacy.html stale on self-service deletion | Fixed | `privacy.html` ("Account and data requests" rewritten to in-app flow + email fallback + W42 items) | BUG_REVIEW quoted old text does not match snapshot; patch uses actual snapshot text |
| W44 — Legacy Firebase auth weaker, leaks existence | Needs decision | Delete `HauntSyncForum_Configured/` (FLAGGED); fallback: enable email enumeration protection + move forum to Supabase Auth; `deleteMyAccount` Supabase-only | DECISION: delete forum dir vs keep. Conditional on W41 gap |
| W45 — Firestore `create` denylist → arbitrary fields | Needs live verification | `functions/index.js:53–60` (per-collection allowlist, reject unknown); new allowlist test | VERIFICATION GAP: `create` export NOT found in 850dea0 snapshot — apply only if present; allowlist fields must be filled from live callers, not guessed |
| W46 — `style.css` duplicate selectors | Fixed | Delete `style.css` (with W19); fallback dedupe | — |
| W47 — `website-static-smoke.yml` triggers/paths | Partial | `.github/workflows/website-static-smoke.yml` (add `push` trigger + `schedule`; add W31/W33 tests) | Snapshot ALREADY has `pull_request` + broad paths — only `push`/`schedule` were missing |
| W48 — `check-website.mjs` omits root pages | Partial | `tools/check-website.mjs` (add `404.html`; drift guard vs `*.html` at root) | Snapshot ALREADY lists other 6 "missing" pages — only `404.html` was missing |
| W49 — Production-smoke wait/slug/AOS | Fixed | Production-smoke workflow (`timeout-minutes: 15`); `tools/production-smoke.mjs` (24×15s fail-fast; full-SHA slug); `site-responsive-a11y.cjs` (real-animation AOS + reduced-motion) | Line anchors for wait/slug not re-verified in snapshot |
| W50 — `db-test-local.sh` W005 rollback ignores `moderation_log` | Dropped — invalid as written | None — patch NOT applied (see `fixes/W50_RECOMMENDATION.md`) | Finding invalid: the rollback described does not exist (rollback is delegated to a separate file); `moderation_log` is append-only by trigger (42501) and has no `post_id` column; patch anchors absent; `$TEST_POST_ID` undefined |
| W51 — Firebase auth/sync dead paths in Studio | Fixed | `js/panels.js:566–580` (remove Firebase sign-in); `js/studio-projects.js:400–430` (remove `syncToFirebase`); `app.js:1100–1200` (remove Firebase sync) | Gated alternative documented if Toby refuses deletion; panel also gated on W02 |
| W52 — `site-motion.js` loops / reduced-motion / pixel cap | Fixed | `js/site-motion.js` (cap 120 via `MAX_PIXELS`; pause on `visibilitychange` + off-screen; `matchMedia` change listener) | No broad `will-change` added (deliberate) |
| W53 — CSS custom-property conflicts | Fixed | New `css/site-tokens.css` (single definitions incl. `--site-ink`, canonical `--site-blue: #68d8ff`); remove `:root` dup in `site-pages.css`; remove `--site-blue` in stage theme; load tokens first | Stage theme palette otherwise untouched (full `[data-theme]` migration is follow-up) |

### Lows

| Finding | Status | Files changed (patch) | Needs decision / live verification |
|---|---|---|---|
| W54 — CSP allows unused origins incl. HTTP LAN | Fixed | `_headers` (strict `/*` CSP minus LAN origins; new `/studio.html` + `/hauntsync.html` CSP blocks) | LIVE: `_headers` only works if host honours it (W04: GitHub Pages serves — headers may be inert) |
| W55 — `js`-class snippet missing on 11 pages | Partial | 11 pages listed; verified missing on `404.html`, `creator.html`, `creators.html` only — `account.html` + `docs.html` already have it | Verify each head before applying; W26 shared-header alternative |
| W56 — Creator pages load scripts without `defer` | Fixed | `creator.html`, `creators.html` (6 script tags each) | — |
| W57 — README "relay node completion" | Fixed | `README.md` (scope list line) | — |
| W58 — `robots.txt` gaps | Partial | `robots.txt` (3 `Disallow:` lines; `Sitemap:` already present) | — |
| W59 — HSTS without `includeSubDomains`/preload | Needs live verification | `_headers` (`max-age=63072000; includeSubDomains; preload`) | DECISION+LIVE: confirm all `*.show-duino.com` HTTPS before merge; preload effectively irreversible |
| W60 — `docs.html` firmware links unverified | Needs live verification | New `tools/check-firmware-docs.mjs` (9 firmware links + repo root + deployment doc) | Live verification: no link claimed working. CI wiring via W47 owner |
| W61 — 404 account stack; retired no nav | Fixed | `404.html` (strip 3 account scripts), `retired.html` (header/footer + nav script) | — |
| W62 — Snap/undo-before-confirm | Partial | `js/panels.js` (`_saveSettings` pushes undo on snap change); `js/timeline.js` `_pushUndo` snap record — anchor unverified | Verify `_pushUndo` shape before applying 2nd half |
| W63 — Dead code `studio-panel-runtime.js` / `.save-icon` | Partial | Search-and-delete in `js/panels.js`, `js/studio-actions.js` — exact lines not re-located | Grep both strings before applying |
| W64 — No parity regenerator | Partial | New `tools/regenerate-shdo-parity.mjs`; new `tests/fixtures/shdo-parity-canonical.shdo`; CI step in `studio-validate.yml` | Confirm export entry points against `tests/studio-shdo-v2.test.cjs` first. No coverage claim |
| W65 — Playback 100 ms interval leak | Partial | `js/panels.js` (owned `window._playbackInterval` + clear helper); `loadPanel` clear call — call site unverified | Confirm panel mount path (W02) |
| W66 — Clip creation ignores overlap | Partial | `js/timeline.js` (new `_clipsOverlap` / `_resolveClipOverlap` helpers; 2 call sites to wire) | Locate `_addClip`/drop handlers first |
| W67 — DMX edits write wrong keys | Partial | `js/timeline-professional-inspector.js` (bind into `p.channels`); new `tests/studio-dmx-parity.test.cjs` | VERIFY: deploy keys unverified — read `studio-deploy.js` DMX path + `dmx_editor.js` before merge. Real bug: `bindNumber` writes numeric `p[1]..p[8]` while render reads `p.channels` |
| W68 — Recovery completion no captcha | Fixed | `js/cloud/supabase-service.js` (`updatePassword` takes token); `js/account-page.js` (`handleRecoverySubmit` via `withCaptcha`) | LIVE: needs W70 Turnstile enablement to be effective |
| W69 — Checkout error leak; no idempotency key | Fixed | `functions/index.js` (generic error; `idempotencyKey` as Stripe request option) | Client must send `idempotencyToken` per attempt (follow-up). Payments disabled |
| W70 — Captcha off; Google flow no token | Needs decision | `js/cloud/supabase-service.js` (`signInWithGoogle` takes token); `js/account-page.js` (Google via `withCaptcha`); example + live config enablement doc | DECISION: Toby must create Turnstile widget → SITE key in config → enable CAPTCHA in Supabase Auth with secret key. Do not enable in Supabase before site key deployed |
| W71 — Admin delete-image leaves `image_path`; reasons via `prompt()` | Partial | `js/cloud/supabase-service.js` `admin.removeImage` (clear `image_path` — anchor unverified); `prompt()` half already done (`askReason` dialog exists) | Verify `removeImage` bucket/table names first |
| W72 — Comment counts incl. hidden; no image replace | Partial | `js/cloud/supabase-service.js` count query (pattern — anchor unverified); `js/hauntsync-feed.js` `editPost` (Replace image UI + `replaceImageFile` param); `updatePost` service half not patched | Verify count query + `updatePost` signature; reuse W16 orphan cleanup |
| W73 — Cancel-subscription message overwritten | Partial | Pattern patch (persistent banner + delayed/explicit pending-cancellation state) — handler not located | Locate handler (`grep -rn cancel js/site-account.js js/account-page.js account.html`) first |
| W74 — Avatar upload trusts browser MIME | Needs live verification | `js/cloud/supabase-service.js` (magic-byte sniff `assertAvatarMagicBytes`) | LIVE: bucket allowed-MIME restriction + optional sniffing function must be set in dashboard and re-tested |
| W75 — Avatar URL pin vs UI regex mismatch | Partial | `js/cloud/supabase-service.js` (shared `isOwnedAvatarUrl` validator); UI regex replacement — UI side not located | Find UI regex (`js/hauntsync-profile.js` likely); confirm service export name |
| W76 — PAYPAL/FIREBASE setup docs wrong | Needs decision | `PAYPAL_SETUP.md` (full replacement stub); `FIREBASE_SETUP.md` (full replacement regenerated from `firestore.rules`) | DECISION: delete both files, or apply replacement stubs? Flagged explicitly — do not silently delete |
| W77 — Direct `profiles` update sets arbitrary `avatar_url` | Needs live verification | New `supabase/migrations/20261202000000_avatar_url_guard.sql` (trigger); client-side guard in service (anchor unverified) | LIVE: apply only after local test; confirm `profiles` generic-update call site |
| W78 — `studio-mobile-v4.css` dead | Needs decision | Delete `css/studio-mobile-v4.css` + remove from `studio-validate.yml` CI existence check | DECISION: delete, or wire into `studio.html` (and dedupe `studio-v4.css`)? Deleting without CI edit breaks CI |
| W79 — `site-nav.js` skip-link helper can throw | Partial | No change to `site-nav.js` (no throw found as read); `guidelines.html` skip link — unverified | W24 owns Guidelines skip link |
| W80 — `provider-redaction.js` whole-DOM rewrite | Partial | `js/provider-redaction.js` (debounced observer + skip script/style; still never touches `innerHTML`) | Review overstated current code — file already scoped to text nodes/attributes |
| W81 — `community-api-env.sh` test secrets as defaults | Fixed | `tools/community-api-env.sh` (required vars, no defaults; secret echo removed) | Toby: rotate old test values only if they ever left local test stack. Secret values NOT reproduced anywhere (variable names only) |
| W82 — Push-branch coverage uneven | Partial | `.github/workflows/website-production-smoke.yml` (add `pull_request`); static-smoke not touched (W47 owns it); functions workflow not found | `pull_request` preview steps are push-gated — confirm guards before relying on PR run |
| W83 — Misc (6 sub-items) | Partial | `tools/production-smoke.mjs` (`isHtml404` → status-only, verified); `database-rls-tests.yml` (explicit coverage echo); `getModeColor`, `aria-hidden`, nested `@media` — locations unverified, pattern patches; brand-guard exclusions already absent (no change) | Verify `getModeColor` / `aria-hidden` / nested `@media` locations before deleting/editing |

## Review-staleness corrections found while grounding patches

Several BUG_REVIEW claims did not match the clone at 850dea0. Patches correct them rather than applying blindly:
- W41/W45: `deleteMyAccount` and the Firestore `create` export were NOT found in the 850dea0 `functions/index.js` snapshot (only checkout/portal/webhook exist) — both may already be resolved by removal; patches are conditional.
- W47: workflow already has `pull_request` + broad paths; only `push`/`schedule` were missing. W48: `check-website.mjs` already lists 6 of the 7 "missing" pages; only `404.html` was missing.
- W43: snapshot says the site "does not yet offer" self-service deletion and contacts `showduino38@gmail.com`, not `privacy@show-duino.com`.
- W55: `account.html`/`docs.html` already have the `js` snippet. W58: `robots.txt` already has the `Sitemap:` line. W63: `js/panels.js:1-20` has no `studio-panel-runtime` reference. W71: `askReason` is already an in-page dialog, not `prompt()`. W79: `site-nav.js` (65 lines) has no skip-link listener and no throw. W80: `provider-redaction.js` already redacts text nodes + 4 attributes only, never `innerHTML`. W83d: `tools/check-website.mjs` has no `media/`/`archive/` exclusions.
- W54: `_headers` has only `http://192.168.4.1` + `http://showduino.local` as HTTP origins — no `192.168.0.1` / `10.0.0.1`.
- W67: inspector file is 287 lines (review cites 300–330); real bug is `bindNumber` writing numeric `p[1]..p[8]` keys while render reads `p.channels`.
- W68/W70: there is no `features.captcha` flag; captcha is `captcha: { provider, siteKey }`, and most auth flows already carry tokens.
- W73: no cancel-subscription handler in `js/account-page.js` (231 lines). W75/W77: generic `profiles.update({ ...fields })` shape was not found in sections read.
- W81: defaults are local-test `POSTGREST_JWT_SECRET` / `AUTHENTICATOR_PASSWORD`, not Supabase keys.
- W82: `studio-validate.yml`, `database-rls-tests.yml`, `website-browser-tests.yml` already have `pull_request`; `website-static-smoke.yml` has `pull_request` but no `push`; no `functions/` deploy workflow file was found.

## Apply order

1. W09 before W15; W08 before the W06 hash regeneration; W10 + W13 + W14 together in `js/studio-projects.js`.
2. W02 before W32/W51/W65 (panel scripts must execute for those to have any user-visible effect).
3. W04 + W07 together — deleting `_redirects` without removing `preview/` + `HauntSyncForum_Configured/` would re-expose them on GitHub Pages. Do not split.
4. Studio JS patches (W32/W34/W36/W51) share `studio-projects.js` as single owner — apply as one cluster, in the order in `mediums/PATCHES.md`.
5. W64/W78 CI edits, W20 Node pin, and W47/W82 trigger edits all touch workflow files — apply together and check for conflicts.
6. Decisions first: resolve the 9 Needs-decision items (plus W42 retention period, W26, W59) before applying the patches that depend on them; the flagged deletions (W07, W19, W28, W30, W44, W76, W78) must not land unapproved.
