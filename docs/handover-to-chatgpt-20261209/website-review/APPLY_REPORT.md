# Showduino Website — Apply Report W01–W83

- **Repo:** `sumkindafreak/showduino.com` (website only)
- **Base:** `main` @ `850dea084320a45fb89b584507eda1514662b8dd`
- **Branch:** [`muse/website-fixes-w01-w83`](https://github.com/sumkindafreak/showduino.com/tree/muse/website-fixes-w01-w83)
- **Branch tip at report time:** `6c0cdd8490b5407ae01df43616107e281db896d1`
- **Date:** 2026-12-02
- **Status:** all four patch groups applied to the branch (plus Mediums re-apply after a `/tmp` wipe). Nothing merged by this work. Draft PR #97 was opened for Toby's review — Toby then asked for it to be merged; the merge was handled separately, and post-merge `main` was observed at `ccac988d` (see Post-merge live verification below). Branch tip unchanged at `6c0cdd84`.

## What was applied

| Group | Findings | On the branch |
|---|---|---|
| Criticals W01–W04 | W01, W03 applied cleanly; W02 applied after a re-approval (see below); W04 applied | Age gate (migration + RPC + tests), Timeline handler fix, GitHub-Pages host decision |
| Highs W05–W21 | W05, W07–W16, W17(b)(c), W18, W19, W21 applied; W06 partial; W20 blocked | Preview/forum deleted, support form externalised, Timeline show-swap fixed, cross-tab conflict (local), pixel allocator, canonical SHDO export/import, quota-aware saves, post-image lifecycle, Stripe allowlist (empty), manual-only backups |
| Mediums W22–W53 | Applied except W28/W29/W41/W44/W45 (skipped, see below), W50 (dropped as invalid), and W47/W49 workflow parts (403) | Stub deletions, nav/Account, sitemap, settings/persistence overhaul, pixel constants, privacy 90-day retention, Firebase removal from Studio, motion caps, token CSS |
| Lows W54–W83 | Applied except W59/W70 (held), W78/W82/W83f (403) | Defer, robots/noindex, parity tooling, DMX parity test, avatar guards, setup-doc deletions |

## Decisions applied (Toby, 2026-12-02)

- **W04:** GitHub Pages serves; Cloudflare provides the address/DNS for `show-duino.com` — not Cloudflare Pages, not Firebase Hosting. `CNAME` kept; `_headers`/`_redirects` deleted (but see W06 note below); Firebase retired to `archive/firebase-hosting-retired-2026-12-02/`. Live probe 16:32 UTC: Cloudflare is **proxied** (CF-RAY present), not DNS-only — see Live probe section.
- **W07/W19/W44:** delete `preview/` + `HauntSyncForum_Configured/`, orphaned `script.js` + `gorefxtimeline`, legacy forum dir. All verified gone from the branch.
- **W28:** SKIPPED — superseded. The 5 files were rewritten by Criticals under W04 (each now carries a W04 banner); deleting them would remove W04's deploy docs. Root `DEPLOY.md` is authoritative; `docs/DEPLOY.md` was not created.
- **W30:** archive Firebase files to the dated archive dir (done; archive copy of `functions/index.js` holds W40+W18+W69 merged, root copy deleted, root `functions/` no longer exists).
- **W76:** `PAYPAL_SETUP.md` + `FIREBASE_SETUP.md` deleted (verified gone from root; Firebase one lives in the archive).
- **W78:** NOT applied — delete + CI edit together-or-neither, and the CI edit is 403-blocked (see below). `css/studio-mobile-v4.css` stays for now.
- **W21:** manual-only backups recorded in `docs/BACKUPS_AND_COVERAGE.md`; automated backup + docstring standard/CI check deferred, nothing invented.
- **W42:** retention = **90 days**. Filled in `privacy.html` and in `docs/ACCOUNT_DELETION.md` (the "remain to be settled in legal draft #82" line now states 90 days for retained moderation/security records).
- **W70:** HELD — no Turnstile work at all. W68 stays ineffective (known gap).
- **W26:** Account in main nav = yes (JS injection + Account=yes).
- **W59:** HSTS preload NOT merged. Subdomain-HTTPS confirmation still required first (effectively irreversible).
- **W06 `_headers`:** re-created on the branch as a **commented record** of the intended header set (commit `cb849d8e`), per the W06 patch — inert on GitHub Pages, documents that it does not apply there. Its CSP hash list is **stale** until `node tools/csp-inline-hashes.mjs` regenerates it (W08 follow-up — one hash went stale when the support form moved to external JS).

## Conflicts resolved during apply

- **W04 vs W22/W29/W54:** W04 deletion wins — `_redirects` additions, 302→301 rewrite and `_headers` rewrite are moot and were not applied.
- **W04 vs W18/W69/W40 (`functions/index.js`):** root copy (W18 allowlist + W69 idempotency) was merged with W40 (`safeReturnUrl`) into the archive copy; root deleted after verification. Archive copy verified live.
- **W02 re-apply:** the `js/panels.js` approval expired once; the staged file was verified still current (already contained W15 Recovery + W65 playback work), pushed in order panels.js → app.js → test (commits `e12278ec`, `88ebd871`, `b3342ccc`), and the W02 test passes against live branch copies.
- **W03 test vs W32:** the W03 test initially failed on the branch — not a regression. W32 retired the Timeline 30 s timer, so `_startAutosave()` correctly creates **zero** intervals. The test was updated to expect 0 intervals (stacking impossible) and now passes. No timer is created, so no stacking can occur.
- **Concurrent-worker clobbering** was observed twice (stale-base overwrites). All workers re-applied on current content and re-verified markers; I re-verified key markers myself (see Checks).
- **W50:** NOT applied — finding **dropped as invalid** on reviewer evidence (see `fixes/W50_RECOMMENDATION.md`). Its patch anchors are absent (`tools/db-test-local.sh` has no inline W005 rollback, no `TEST_POST_ID`, and no `DELETE FROM` at all; the W005 rollback is the separate file `supabase/rollback/20261023090000_w005_community_protection.rollback.sql`). The proposed `DELETE FROM moderation_log` contradicts the append-only design enforced by the `moderation_log_append_only` BEFORE UPDATE/DELETE trigger (`supabase/migrations/20261018100000_w004_roles_and_community.sql:549–557`, raising `42501 'The moderation log is append-only.'`), and `moderation_log` has no `post_id` column. The predicted failure cannot occur: each script run creates a fresh database and drops it on exit (`tools/db-test-local.sh:11–14`), the W005 test file runs inside its own `begin … rollback` (`supabase/tests/w005_community_protection.sql:4,164`), its `moderation_log` assertions are existence checks only (lines 151–152), and the script's rollback check already excludes `moderation_log` by design (line 57). No corrected fix is warranted. FIX_TRACKER.md, the mediums tracker and the W50 patch section have been corrected to "Dropped — invalid as written" (Fixed count 39 → 38).
- **W32 `.theme-*` CSS:** the body class is set but no `.theme-*` rules exist, so it is visually inert. Follow-up, not blocking.

## Checks run (coordinator, against fresh branch copies)

- `node --check` — PASS on 10 fetched branch JS files (`js/timeline.js`, `js/timeline-fx-daw.js`, `js/timeline-mixer.js`, `js/panels.js`, `js/studio-v4.js`, `app.js`, `js/account-page.js`, `js/cloud/supabase-service.js`, `config/runtime-config.js`, `config/runtime-config.example.js`). Workers also ran `node --check` on all their edited JS files — all passed.
- **Tests run against live branch copies — all 5 pass:**
  - `tests/w01-age-gate.test.cjs` — PASS ("registration refusal, interstitial, RPCs, triggers and legal text present")
  - `tests/w02` / `tests/studio-panels.test.cjs` — PASS ("Help and all 10 sidebar render paths passed")
  - `tests/w03-timeline-reopen.test.cjs` — PASS after the W32-aware update ("one keydown listener after 3 inits; no autosave interval")
  - `tests/runtime-config-shape.test.cjs` — PASS ("33 live keys present in example")
  - `tests/studio-reset-preview.test.cjs` — PASS ("W33 guard OK")
- **Branch markers verified live by me:** `creator.html` loads `site-tokens.css`; `site-pages.css` / `showduino-stage-theme.css` have no `--site-blue` redefinition; `functions/index.js` absent at root; `studio-mobile-v4.css` present (W78 held); `_headers` present as record; `js/panels.js` has `bindPanel`; `js/studio-projects.js` has `ShowduinoSettings`; `privacy.html` says 90 days, no placeholder.
- **NOT run at apply time:** full `node tools/check-website.mjs` end-to-end (needs the full repo tree incl. media; known pre-existing failure at main — `css/product-media.css` missing — not caused by this work); `node tools/csp-inline-hashes.mjs --check` (moot while `_headers` is a commented record; the stale hash must be regenerated before any enforcement claim); no CI run (workflow edits blocked, see below); no live-browser, live-Supabase/Firebase, or hardware tests. **Update 16:38 UTC (post-merge live verification):** `node tools/check-website.mjs` now **PASSES** on the branch and on merged `main` (`ccac988d`) — "PASS: 20 pages, 248 asset references, 56 scripts parsed." The `product-media.css` failure did not reproduce anywhere (the file exists on the branch and on `main`). CSP hash `--check` exits **1** with exactly one stale hash — see Post-merge live verification below.

## Live probe — 2026-12-02 16:32 UTC (parent agent, recorded here, not re-run)

- GET `https://show-duino.com` → **200 OK in 0.67 s, 13,812 bytes**, homepage content renders.
- **Server: `cloudflare`, CF-RAY present — Cloudflare is PROXIED, not DNS-only.** This answers the W04 live question that the report had left open as "not determinable from the repo". The W04 decision (GitHub Pages serves, Cloudflare is the address) still stands; "the address" should now be read as Cloudflare proxied in front of GitHub Pages, not DNS-only.
- **Security headers ARE served live:** HSTS `max-age=31536000` (no preload), CSP, `X-Frame-Options: DENY`, `nosniff`, Referrer-Policy, Permissions-Policy. This **contradicts** the 2026-10-17 probe recorded in `docs/WEBSITE_PRODUCTION_DEPLOYMENT_W002.md` §2, which found no CSP/HSTS/X-Frame-Options.
- **Reconciliation with W06:** `_headers` is inert on GitHub Pages (Cloudflare Pages format), so the live headers must be applied by something else in front — most likely Cloudflare Transform Rules / managed rules already configured on the zone. That mechanism is **not verified** (no Cloudflare dashboard access in this run). Open question for Toby: confirm in the Cloudflare dashboard which rules set these headers, and reconcile the W002 §2/§5 wording ("enforced" vs "report-only") against what is actually served. The W06 follow-up (record the owning config + strict smoke run) still stands, but its premise ("headers may not be live") is now contradicted — headers ARE live.
- `/index.html` → **308 to `/`**.
- **The live site is `main`, so PR #97 fixes are NOT live yet** — this probe describes main, not the branch. Re-probe after merge.

## Post-merge live verification — 2026-12-02 16:32–16:38 UTC

PR #97 was merged separately on Toby's instruction (merge commit `ccac988d`; branch tip unchanged at `6c0cdd84`). This work merged nothing itself. Full evidence in `fixes/LIVE_VERIFICATION.md` (13,768 bytes) and `fixes/CSP_HASHES.md` (5,383 bytes, local-only).

- **Merge deploy confirmed live:** homepage ETag changed (`af8974b4…` → `020c5099…`) after the merge; homepage 200 in ~0.66 s.
- **W04 hosting model confirmed live:** `show-duino.com` A record → `198.18.13.157` (not a GitHub Pages IP); direct `sumkindafreak.github.io/showduino.com/` returns 404 with `Server: GitHub.com`. Cloudflare proxy is ON and is what adds the headers — GitHub Pages serves, Cloudflare proxies.
- **Headers live (200 pages):** CSP, HSTS `max-age=31536000` (no preload/includeSubDomains, per the W59 hold), X-Frame-Options `DENY`, nosniff, Referrer-Policy `strict-origin-when-cross-origin`, Permissions-Policy, COOP `same-origin-allow-popups`. No COEP/CORP (not in the intended record either). Live CSP is byte-identical to the branch `_headers` record after whitespace normalisation — including the stale hash. Caveat: 404 pages get CSP only, no HSTS/XFO/nosniff/etc.
- **Retired routes, post-merge:** `/preview`, `/preview/hauntsync.html`, `/gorefxtimeline`, `/gorefxtimeline/` all **404**; `/retired` is **200**. Pre-merge, `/gorefxtimeline` still returned 200 and `/preview*` 302'd to `/retired` — both fixed by the merged deploy. Note: the friendly 302 to `/retired` is gone with the merge; restoring it needs a Cloudflare Bulk Redirect decision.
- **Spot checks post-merge:** `js/panels.js` serves 200 containing `bindPanel` (W02 live); `js/support-form.js` serves 200 (W08 live).
- **CSP hash list — stale; regenerated (local file only, NOT pushed):** `node tools/csp-inline-hashes.mjs --check` exits **1** with exactly one stale hash, `'sha256-/MilyytOjDl3jis0+uYBJQJjIPg+4lwW5bv5de0ilyw='` (the old inline support-form handler, now external `js/support-form.js`). No missing hashes. Only 3 hashes are needed. The same one-hash removal is needed in **two** places: `_headers` in the repo and the live Cloudflare Transform Rule (live CSP still contains the stale hash). The stale hash is harmless (it allowlists a script that no longer exists), but no "hashes are current" claim can be made until both are updated. Caveat: the tool only scans root `*.html`; `archive/touchscreen-ui.html` has 3 inline scripts not covered by any hash (pre-existing, not introduced by this work).
- **check-website — PASS:** on the branch and on merged `main` (`ccac988d`): "PASS: 20 pages, 248 asset references, 56 scripts parsed." The known pre-existing `css/product-media.css` failure at old `main` did **not** reproduce anywhere.
- **Still needs Toby / live access (not attempted):** W01 migration apply + Google-OAuth test; W06 Transform Rule edit (stale hash removal; optional 404 header coverage); W07 Firestore project; W11 pixel slots; W17a private bucket; W18 Stripe IDs + test checkout; W37/W38; W59 inventory; W60; W74; W77; held items W70/W78/W50; and the 4 workflow files remain 403-blocked so CI has never run on this work.

## Blocked — workflows permission (403)

The GitHub App token cannot write `.github/workflows/` ("refusing to allow a GitHub App to create or update workflow … without `workflows` permission"). This blocks 4 files, ready edited copies of which exist in `~/workspace/showduino-website-review/fixes/work-highs/.github/workflows/` (3 files) plus the W83f-patched `database-rls-tests.yml` in `~/workspace/showduino-website-review/fixes/work-workflows-retry/`:
- `website-production-smoke.yml` (W06 strict smoke, W07 retired-route check, W82 PR trigger, W49 timeout)
- `website-static-smoke.yml` (W08 CSP hash check, W47 triggers)
- `studio-validate.yml` (W20 Node 22 / Python 3.12 pins, W64 parity CI step, W78 CI edit)
- `database-rls-tests.yml` (W83f coverage echo)

**Retry 2026-12-02 16:34 UTC — 403 confirmed, nothing landed.** `website-production-smoke.yml` and `website-static-smoke.yml` were each attempted once and hit the identical 403; `studio-validate.yml` and `database-rls-tests.yml` were not attempted (stop order — Toby asked to merge PR #97). Branch tip still `6c0cdd84`. Full per-file record in `fixes/work-workflows-retry/STATUS.md`.

**Verified unblock steps (checked against the GitHub connector doc and GitHub Docs):**
- Toby **cannot** add this permission himself — app permissions are set by the app owner; the installer only grants what the app requested. A fresh install / re-authorisation alone does NOT unblock it.
- **Option A (needs Meta/Muse, then Toby):** Muse adds the `Workflows` repository permission (Read and write) to the Muse GitHub App; then Toby approves the new permission on the installation (Settings → Applications → Installed GitHub Apps → Configure → Review request). New permissions do not take effect until approved.
- **Option B (Toby, works now):** Toby pushes the 4 ready files himself — via git CLI with a PAT carrying the `workflow` scope (classic: `workflow` + `repo`; fine-grained: Contents read/write + Workflows read/write), or via the GitHub web editor. W78 can be completed in the same push (delete `css/studio-mobile-v4.css` + the ready `studio-validate.yml` already contains the W78 CI edit).

**Merge caveat:** merging PR #97 as-is merges **without** these 4 workflow changes (W06/W07/W08/W20/W47/W49/W64/W78/W82/W83f) — they would need a follow-up PR via Option A or B. **W78 is blocked by this too** (delete + CI edit together-or-neither).

## Still needs Toby / live verification (do not treat as done)

- **Live:** W01 migration apply to Supabase (backup + branch first) + Google-OAuth return test + confirm table names; W04 Cloudflare DNS-only vs proxied **answered 16:32 UTC — proxied, CF-RAY present** (see Live probe section); W06 confirm in the Cloudflare dashboard which rules serve the live headers + strict smoke run; W07 `hauntsync-forum-4b992` Firestore rules/disable; W11 firmware pixel slots 16 vs 32; W17(a) private bucket + signed URLs; W18 real Stripe price IDs + test checkout before any enablement; W37/W38 firmware line-limit/effect case; W59 subdomain-HTTPS inventory; W60 firmware doc links (checker authored, never run live); W74 bucket MIME restriction; W77 migration local-DB test then live apply; W41/W45 patches conditional (functions already absent — likely resolved).
- **Held by decision:** W70 Turnstile (W68 ineffective until done), W59 preload, W78 (blocked, see above). W50 dropped as invalid — see W50_RECOMMENDATION.md (tracker corrected).
- **Follow-ups:** W10 cloud RPC `save_project_if_newer` (not authored); W16 orphan sweep (where it runs, undecided); W72 replaced-image orphan; W32 `.theme-*` CSS rules; W49 per-commit preview slug; W53 Studio CSS tokens (studio.html does not load `site-pages.css`).

## PR

Draft PR opened from `muse/website-fixes-w01-w83` to `main` (see handoff for URL). Title and description below are the PR text as submitted (updated from the FIX_REPORT.md draft to reflect what actually landed vs what was held/blocked).

**Title:** Website fixes W01–W83 — age gate, panel scripts, Timeline, deploy host, Studio, CI

**Body highlights:** 39 fixed / 29 partial / 9 decided / 6 live-verification as authored; applied to this branch per Toby's approved decisions (GitHub Pages serves, Cloudflare is the address; recommended deletes/archives; manual backups; 90 days; Turnstile held; no HSTS preload). W02/W03/W01 tests + 2 new Mediums tests pass against branch copies. NOT in this PR: workflow-file edits (403 — App lacks `workflows` permission), W78, W70, W59 preload, W50 (invalid as written). Live verification still required (list above). Do not merge until the pre-merge commands in this report pass in CI and the live checks are recorded.
