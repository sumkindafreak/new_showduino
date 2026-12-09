# W22–W53 (Mediums) — status 2026-12-02 ~13:05 UTC

## Local application: COMPLETE (in /tmp/branch, verified)
- `python3 /tmp/apply3.py` ran clean. Part-1 log + regenerated part-2 log + part-3 in
  `/tmp/apply_report.json` (152 entries; 1 FAIL is the pre-existing check-website
  product-media.css breakage at main, not caused by these edits).
- Tests actually run locally against the edited files: `node tests/runtime-config-shape.test.cjs`
  PASS ("33 live keys present in example"); `node tests/studio-reset-preview.test.cjs` PASS;
  `node --check` PASS on all 21 edited/created JS+MJS+CJS files; both edited workflow
  files parse as YAML (static-smoke: push[main] + schedule 0 7 * * 1; production-smoke
  timeout-minutes=15). `tools/check-website.mjs` FAILS pre-existing on main:
  "Broken asset on index.html: css/product-media.css" (file absent from repo, pristine
  index.html already references it). Two apply3.py FAILs were false alarms, corrected in
  the report: app.js "firebase" hits are only W51 explanatory comments (zero code refs
  to firebaseAuth/firebaseSync/syncToFirebase/firestore/firebase.auth); style.css
  top-level duplicate counts are 1/1/1 (unanchored count also matched @media blocks).
- Diffs reviewed vs /tmp/pristine: 40 files differ + new files (see below). No dangling
  references to removed Firebase auth functions; the one remaining "Ctrl+S" in
  timeline-fx-daw.js is a keyboard-hint label, not a handler.

## Upload to branch muse/website-fixes-w01-w83: PARTIAL — 3 of 84 writes done
DONE (commits on branch):
- sitemap.xml — W27 — commit f2082b999d97e3b030d184e138dbe6ccf14e00f9 (new SHA d0027601928ba35ec2e8345583c502410f0817ad)
- css/site-tokens.css (new) — W53 — commit d39dd771b8e47c0f5ad6ffab5f82b5c47258a16a
- DEPLOY-TO-GITHUB.bat deleted — W28 — commit 87bb4d5e2b8d6b4c9406823bcded1995ab884696

BLOCKED: background batch uploader `/tmp/upload_all.py` (pid 10727, started 12:39 UTC,
log `/tmp/upload_log.jsonl`, stdout `/tmp/upload_all.out`) is stuck on its FIRST write
(archive/firebase-hosting-retired-2026-12-02/README.md create) awaiting a GitHub-write
approval card. No approval decision has been made since 12:39:17 UTC; 4 cards were
pending as of ~13:03, including this worker's card connector-attempt-cc3e5d77...
(requested 12:39:26, expires 13:09:26 UTC) plus a Criticals W02 js/panels.js card
(12:41:11) and two other workers' cards (privacy.html 12:39:22; generic 12:39:25).
If/when approvals resume, the batch proceeds file-by-file (81 writes remain:
45 puts, 9 creates, 26 deletes — full list in /tmp/upload_all.py).

## Resume instructions (for a later session / coordinator)
- Check `wc -l /tmp/upload_log.jsonl` and `ps aux | grep upload_all` for progress.
- If the batch died: re-run `nohup python3 /tmp/upload_all.py > /tmp/upload_all.out 2>&1 &`.
  It is idempotent-ish: put.py re-fetches the live SHA and ABORTS a file if the live
  SHA differs from the download-time SHA in /tmp/expected_sha.json, so already-uploaded
  files (sitemap.xml, site-tokens.css) will not be overwritten; already-deleted files
  abort cleanly (SHA fetch fails). Review any ABORT lines before re-running.
- Upload order in the script: archive creates -> W30 root deletes -> 45 puts ->
  4 new-file creates -> W28/W22/W44 deletes.
- NOTE: root functions/index.js is intentionally NOT uploaded (its W40 fix lives only
  in the archive copy); it is deleted after the archive creates.
- Files changed locally (45 puts): _redirects, .github/workflows/website-static-smoke.yml,
  .github/workflows/website-production-smoke.yml, 404.html, aboutme.html, account.html,
  admin.html, community.html, docs.html, feed.html, guidelines.html, hauntsync.html,
  index.html, privacy.html, profile.html, support.html, system.html, terms.html,
  tools.html, welcome.html, app.js, config/runtime-config.example.js,
  config/runtime-config.js, creator.html, creators.html, css/showduino-stage-theme.css,
  css/site-pages.css, docs/WEBSITE_PRODUCTION_DEPLOYMENT_W002.md,
  js/cloud/supabase-service.js, js/hauntsync-public-creators.js, js/panels.js,
  js/showduino-pixel-authoring.js, js/site-motion.js, js/site-nav.js,
  js/studio-actions.js, js/studio-deploy.js, js/studio-projects.js, js/studio-v4.js,
  js/timeline-fx-daw.js, js/timeline-professional-inspector.js, js/timeline.js,
  retired.html, studio.html, style.css, tools/check-website.mjs.
- New files (9 creates): docs/DEPLOY.md, js/showduino-pixel-constants.js,
  tests/runtime-config-shape.test.cjs, tests/studio-reset-preview.test.cjs,
  archive/firebase-hosting-retired-2026-12-02/{README.md, firebase.json,
  firestore.rules, functions/index.js, functions/package.json}.
- Deletions (26 remaining): W30 firebase.json, firestore.rules, functions/index.js,
  functions/package.json; W28 DEPLOY.md, DEPLOYMENT_SUMMARY.md,
  GITHUB_UPDATE_INSTRUCTIONS.md, START_HERE.md, DEPLOY-TO-GITHUB.ps1; W22 addons.html,
  bluetooth-wifi.html, diagnostics.html, ir-remote.html, neopixel-ui.html; W44 all 12
  HauntSyncForum_Configured/ files. (DEPLOY-TO-GITHUB.bat already deleted.)
