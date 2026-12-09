# Showduino Website — Fix Report W01–W83

- **Repo:** `sumkindafreak/showduino.com`, `main` @ `850dea084320a45fb89b584507eda1514662b8dd`
- **Date:** 2026-12-02
- **Scope:** website only — no firmware, P4, Director, or nodes.
- **Status:** patches authored for all 83 findings. Nothing applied to a live repo, nothing pushed, nothing merged, no PR created, no tests run.

## What happened

The 83 findings from `BUG_REVIEW.md` were split across four workers (Criticals W01–W04, Highs W05–W21, Mediums W22–W53, Lows W54–W83). Each worker read the read-only clone at `~/workspace/showduino-website-review/repo` (main @ 850dea0) and authored exact `old_text` → `new_text` patches plus full new-file contents, as new files only, in `fixes/patches/<group>/PATCHES.md`, with a per-group `TRACKER.md`.

**Counts (primary status): Fixed 38 · Partial 29 · Needs decision 9 · Needs live verification 6 · Dropped 1 (W50, invalid as written) · Deferred 0 = 83.**

| Group | Fixed | Partial | Needs decision | Needs live verification |
|---|---|---|---|---|
| Criticals W01–W04 | 2 (W02, W03) | 2 (W01, W04) | 0 | 0 |
| Highs W05–W21 | 8 | 6 | 3 (W07, W19, W21) | 0 |
| Mediums W22–W53 | 21* | 5 | 3 (W28, W30, W44) | 2 (W41, W45) |
| Lows W54–W83 | 7 | 16 | 3 (W70, W76, W78) | 4 (W59, W60, W74, W77) |

\* Mediums "Fixed 21" includes W42, which ships a `[RETENTION PERIOD]` placeholder that must be filled before publishing. Secondary flags overlap the primary counts: W26 also needs a decision, W37/W38 also need firmware verification, W06/W07/W11/W17 also need live verification, and W59 also needs a decision.

## Criticals — where they stand

- **W02 — Panel scripts never execute — FIXED.** 16 `window._*` panel functions moved into `js/panels.js` module scope, 6 embedded `<script>` blocks deleted, `PanelManager.bindPanel()` added, test authored. This unblocks W32/W51/W65.
- **W03 — Timeline handler stacking — FIXED.** Guard flag, stored autosave interval, one `keydown` dispatcher in `js/timeline.js` (W09's stale-restore removal is a separate High, also fixed).
- **W01 — Age gate — PARTIAL.** Full patch authored: 14+ checkbox on email and Google sign-up (post-OAuth interstitial), `profiles.age_confirmed_at` via RPC `confirm_age()` + `can_participate()` guard, 14+ stated in `terms.html` + `privacy.html`, migration + test authored. Needs live verification: migration must be applied (backup + branch first), live Google-OAuth return tested, table names confirmed. No legal conclusion is claimed.
- **W04 — Deployment host — PARTIAL, decided by Toby.** See the next section.

## W04 decision — GitHub Pages serves, Cloudflare is the address (Toby, 2026-12-02)

Toby's words: *"im using github to serve but cloudflare address"*. Applied as: **GitHub Pages serves the site; Cloudflare provides the address/DNS for `show-duino.com` — not Cloudflare Pages, not Firebase Hosting.**

What that changes in the patches:
- `CNAME` kept; GitHub Pages deploy docs are the source of truth; W002's "Production is Cloudflare Pages" statement is superseded.
- `_headers` and `_redirects` (Cloudflare Pages format) are **deleted** — GitHub Pages ignores them. The loss is documented: CSP/HSTS/redirect protections they claimed do not apply, and no Cloudflare Pages protection may be claimed as live. W06's header protections are labelled intended/unverified, with the live step named (Cloudflare Transform Rules reproducing the `_headers` set).
- `firebase.json` + `functions/` hosting config + `firestore.rules` retired to `archive/firebase-hosting-retired-2026-12-02/` with a note (not deleted silently). `preview/` + `HauntSyncForum_Configured/` removed from the published tree — this must land together with the `_redirects` deletion (W07), or both directories become reachable again on GitHub Pages.
- Deploy docs rewritten to say: GitHub Pages serves, Cloudflare DNS/proxy provides show-duino.com, Firebase Hosting is retired, Cloudflare Pages is not used. Strict production smoke is scheduled; smoke expectations are reworded to GitHub Pages reality.
- **Assumption recorded:** whether Cloudflare is DNS-only vs proxied (orange-cloud) is not determinable from the repo. Everything proceeds on the GitHub-Pages-serves + Cloudflare-address basis. If Cloudflare is actually proxying with Workers, the header/redirect story changes and the W04/W05/W06 patches must be revisited.
- **Consequence flagged honestly:** W05 extensionless URLs cannot be fixed by redirects on GitHub Pages (gap — needs Cloudflare Bulk Redirects or stub pages), and `archive/` is still served by GitHub Pages, so archiving is a record, not a hiding place.

## What was fixed (39, patch authored)

Criticals: W02, W03. Highs: W08 (support form → external JS + CSP hash check in CI), W09 (stale-snapshot restore deleted), W12 (Timeline Export/Import → canonical SHDO), W13 (quota-aware saves, prune-before-write, save-state error, event, backoff), W14 (delete-open-show / Clear All Data autosave-proof), W15 (Recovery entry point in Settings), W16 (post-image lifecycle mirrors avatar pattern), W20 (Node 22 + Python 3.12 pin). Mediums: W22, W23, W24, W25, W27, W29, W31, W32, W33, W34, W35, W36, W39, W40, W43, W46, W49, W51, W52, W53, W42* (retention placeholder outstanding). Lows: W54, W56, W57, W61, W68, W69, W81.

## What is only partial (29) — the honest gap list

- **W01** (age gate): needs live migration + OAuth test. **W04** (host): needs live DNS/proxy confirmation + header probe.
- **W05**: `.html` canonicals/OG/sitemap authored; extensionless URLs + server redirects impossible on GitHub Pages. **W06**: headers labelled inert, strict smoke scheduled; live Cloudflare edge change still required.
- **W10**: local revision/conflict handling; cloud guard needs a server RPC (not authored). **W11**: single pixel allocator; firmware truth 1–16 vs 1–32 unverified. **W17**: (b) delete-on-hide/remove + (c) copy fixes; (a) private bucket + signed URLs needs a live Supabase change. **W18**: server plan→price allowlist + webhook check; real Stripe price IDs + enablement outstanding.
- Mediums **W26** (nav/footer injection, needs a decision), **W37**/**W38** (pixel constants centralised; firmware line-limit and effect-name case unverified), **W47**/**W48** (CI/smoke gaps partly already fixed in snapshot).
- Lows **W55, W58, W62–W67, W71–W73, W75, W79, W80, W82, W83**: patches authored but with anchors to verify at apply time (several review claims were stale — see "Review-staleness corrections" in `FIX_TRACKER.md`), plus W74-style live steps.

## What Toby must decide (9 primary + 4 secondary)

| # | Question | Recommended answer in the patch | If declined |
|---|---|---|---|
| W07 | Delete `preview/` + `HauntSyncForum_Configured/` from the published branch, move to a private repo, or auth-gate them? | Delete from branch (A) | Moving to `archive/` alone does NOT unpublish on GitHub Pages |
| W19 | Delete orphaned `script.js` + `gorefxtimeline`? | Yes (recoverable via git history) | Rebuild as `gorefx-timeline.html` is a separate decision |
| W21 | Accept manual-only backups, or commission an automated tested backup (+ restore drill)? Adopt a docstring standard + CI check, or drop the coverage claim? | Decide both | No tool invented — nothing to apply |
| W28 | Delete 4 stale deploy docs + 2 scripts, or replace with one-page pointers? | Delete | Pointer docs are authored as fallback |
| W30 | Archive `firebase.json`/`firestore.rules`/`functions/` to dated `archive/`, or delete? | Archive (aligned with W04) | If retained, hardening fallback is documented |
| W44 | Delete the legacy Firebase forum dir, or keep it? | Delete | Fallback: enable email-enumeration protection + move forum to Supabase Auth |
| W70 | Create a Turnstile widget and enable CAPTCHA in Supabase Auth? | Yes — SITE key in config first, then enable in Supabase | Captcha-dependent fixes (W68) stay ineffective |
| W76 | Delete `PAYPAL_SETUP.md` + `FIREBASE_SETUP.md`, or apply the replacement stubs? | Decide | Do not silently delete |
| W78 | Delete dead `css/studio-mobile-v4.css`, or wire it into `studio.html`? | Decide | Deleting without editing the CI existence check breaks CI |
| W42 | Retention period for reports/moderation records — what value? | Fill the `[RETENTION PERIOD]` placeholder before publishing | Do not publish the disclosure with the placeholder |
| W26 | Account in main nav? JS injection vs build-time include? | Patch implements injection + Account=yes | Say otherwise and the patch is re-cut |
| W59 | Confirm all `*.show-duino.com` subdomains are HTTPS before HSTS preload (effectively irreversible)? | Confirm live first | Do not merge the preload header |
| W18 | Supply real Stripe price IDs from the Stripe dashboard? | Required before any payment enablement | Payments stay disabled |

## What needs live verification (6 primary + 4 flagged)

- **W41 / W45:** `deleteMyAccount` and the Firestore `create` export were **not found** in the 850dea0 `functions/index.js` snapshot — both may already be resolved by removal. Apply their patches only if the functions exist on the patched branch.
- **W59:** subdomain HTTPS + HSTS preload (see W59 decision above). **W60:** 9 firmware doc links — a checker script is authored, no link claimed working. **W74:** Supabase bucket allowed-MIME restriction + magic-byte sniffing. **W77:** avatar-URL guard trigger — apply only after local test.
- Also flagged: **W01** (live migration + OAuth), **W04** (Cloudflare DNS-only vs proxied + live header probe), **W06** (Cloudflare Transform Rules + strict smoke run), **W07** (`hauntsync-forum-4b992` Firestore rules / project disable), **W11** (firmware slot count 16 vs 32), **W17(a)** (private bucket + signed URLs), **W37/W38** (firmware line limit + effect-name case).

## What was NOT done

- **No tests were run.** An execution-risk check failed on a local clone/copy step, so no worker ran git, npm, node, python, a build, or any test on repo content. Every tracker row states the test that *should* be run; none is recorded as passing. `node --check` covers 31 changed JS files in principle; the repo has no root `package.json`/`npm test`; `csp-report-scan` never fails the job; production smoke is non-strict by default (daily 06:17 UTC) — the strict-mode change is authored, not proven.
- **No local branch exists.** `muse/website-fixes-w01-w83` was not created locally: `cp -a` of the review clone plus `git checkout -b` failed the execution-risk check (git hooks in the copied tree can run code). The partial copy at `fixes/repo/` is untrusted and must not be used. Patches are authored files under `fixes/patches/<group>/PATCHES.md` — they are the working product, not an applied branch.
- **No push, no merge, no PR.** Nothing was pushed to GitHub and no PR was created, per the task. The PR description draft below is for Toby to approve first.
- **No secrets, credentials, or live settings were touched.** No Firebase/Supabase credentials, PayPal keys, or live Supabase/Firebase settings were read or changed. W81's secret values are not reproduced anywhere (variable names only). W18's Stripe price IDs are empty strings in the repo and must come from the Stripe dashboard.
- **No code was deleted outright** except where a patch authorises it and the tracker flags it (W07, W19, W28, W30, W44, W76, W78) — those are flagged deletions awaiting Toby's approval, not applied.

## Apply order (from FIX_TRACKER.md)

1. W09 before W15; W08 before the W06 hash regeneration; W10 + W13 + W14 together in `js/studio-projects.js`.
2. W02 before W32/W51/W65.
3. W04 + W07 together — do not split the `_redirects` deletion from removing `preview/` + `HauntSyncForum_Configured/`.
4. Studio JS patches (W32/W34/W36/W51) share `studio-projects.js` as single owner — one cluster.
5. W64/W78 CI edits, W20 Node pin, W47/W82 trigger edits together (workflow-file conflicts).
6. Resolve the 9 Needs-decision items (plus W42, W26, W59) before applying the patches that depend on them.

## Pre-merge commands to run (not run — run after applying)

- `node --check` on every changed JS file (31 files listed in `lows/TRACKER.md`).
- `node tools/csp-inline-hashes.mjs --check` (after W08 hash regeneration).
- `node tools/check-website.mjs` and the new `tools/check-firmware-docs.mjs`.
- `node tests/*.test.cjs` for the new tests (W01, W02, W03, W09, W10, W13, W14, W31, W33, W64, W67).
- Manual dispatch of `website-production-smoke` with `strict=true` against `https://show-duino.com` — must fail until the Cloudflare edge headers exist, then pass.
- `curl -sI` on both retired routes (`/preview`, `/gorefxtimeline`) after W07/W19 decisions — must not return 200.
- Live Supabase checks for W01 (migration), W17(a) (private bucket), W41/W45 (function existence), W70 (Turnstile), W74/W77 (bucket/trigger).

## PR description draft (for Toby to approve — do NOT create the PR yet)

> **Title:** Website fixes W01–W83 — age gate, panel scripts, Timeline, deploy host, Studio, CI
>
> **Branch:** `muse/website-fixes-w01-w83` → `main` (branch + PR only, never straight to main)
>
> **What this does:** applies patches for all 83 findings in the website bug review (main @ 850dea0): 38 fixed, 29 partial, 9 awaiting Toby's decision, 6 awaiting live verification, 1 dropped (W50, invalid as written). Highlights: W02 panel scripts moved out of innerHTML into `js/panels.js`; W03 Timeline handler stacking fixed; W01 14+ age gate (checkbox + RPC `confirm_age()` + migration); W09 stale-snapshot restore deleted; W12 Timeline Export/Import now use canonical SHDO; W13 quota-aware saves; W16 post-image lifecycle; W20 Node 22 / Python 3.12 pin.
>
> **Deployment (W04, decided by Toby):** GitHub Pages serves the site; Cloudflare provides the address/DNS for show-duino.com — not Cloudflare Pages, not Firebase Hosting. `_headers`/`_redirects` deleted (GitHub Pages ignores them); `firebase.json`/`functions/` retired to `archive/firebase-hosting-retired-2026-12-02/`; deploy docs rewritten. W002's "Production is Cloudflare Pages" is superseded. Assumption: Cloudflare DNS-only vs proxied is not determinable from the repo — confirm live.
>
> **What is NOT in this PR / still open:** the 9 decisions listed in FIX_REPORT.md (W07, W19, W21, W28, W30, W44, W70, W76, W78 — flagged deletions must not land unapproved); live verification for W01, W04, W06, W11, W17(a), W41/W45 (functions may already be removed), W59/W60/W74/W77; W18 Stripe price IDs must be supplied from the Stripe dashboard before payments are enabled; W42 retention period is a `[RETENTION PERIOD]` placeholder.
>
> **Testing:** no tests were run before this PR — patches were authored from static reads only. Pre-merge commands are listed in FIX_REPORT.md (`node --check`, CSP hash check, link checkers, new tests, strict production smoke). Do not merge until those pass and the live checks are recorded.
>
> **Files:** `FIX_TRACKER.md` (every W01–W83 with status, files, test evidence), `FIX_REPORT.md` (this summary), `fixes/patches/{criticals,highs,mediums,lows}/PATCHES.md` (exact patches).

## Deliverable paths

- Tracker: `~/workspace/showduino-website-review/fixes/FIX_TRACKER.md`
- Report: `~/workspace/showduino-website-review/fixes/FIX_REPORT.md`
- Patches: `~/workspace/showduino-website-review/fixes/patches/criticals/PATCHES.md`, `.../highs/PATCHES.md`, `.../mediums/PATCHES.md`, `.../lows/PATCHES.md` (each with a per-group `TRACKER.md`)
- Source review (unchanged): `~/workspace/showduino-website-review/BUG_REVIEW.md`
- Working branch: **not created locally** (see "What was NOT done") — to be created as `muse/website-fixes-w01-w83` when the patches are applied, only after Toby approves the push step.
