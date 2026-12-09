# Showduino Website — Live Verification (W01–W83 fixes)

- **Date:** 2026-12-02, probes 16:32–16:37 GMT
- **Repo:** `sumkindafreak/showduino.com`
- **Branch:** `muse/website-fixes-w01-w83` @ `6c0cdd8490b5407ae01df43616107e281db896d1`
- **Method:** `curl` header/body probes of the live site; fresh read-only clones of
  the branch and of `main` in `/tmp` (`git clone --depth 1`, nothing pushed,
  nothing merged by this check); `node tools/csp-inline-hashes.mjs` and
  `node tools/check-website.mjs` run against the full branch clone.
- **No credentials used. No Supabase / Firebase / PayPal / Stripe settings touched.
  No secrets touched.**

## Important context: PR #97 was merged during this check

Draft PR #97 was **merged into `main` at 16:34 GMT on 2026-12-02 by Toby's
instruction** (merge commit `ccac988d`; `main` head verified as `ccac988d` in a
fresh clone during this check). This verification did **not** merge anything.

That splits the probes in two:

- **16:32–16:33 GMT — pre-merge `main`** (base `850dea0`): header probe and
  first retired-route probe.
- **16:35–16:37 GMT — post-merge `main`**: re-probe after the GitHub Pages
  deploy landed (homepage ETag changed `af8974b4…` → `020c5099…`, confirming a
  new deploy). Retired routes re-probed; headers re-checked.

The branch checks (CSP hashes, check-website) apply to `main` as merged, since
the merge source is the branch tip verified above.

## 1. Live header probe — VERIFIED (with notes)

### 1a. Headers served on 200 pages — all present

`GET /`, `/system`, `/studio` (extensionless 200s) all serve the full set.
Exact values observed on `/` at 16:32 GMT (identical on `/system` and `/studio`
at 16:35 GMT):

| Header | Value served |
|---|---|
| `Strict-Transport-Security` | `max-age=31536000` — **no `includeSubDomains`, no `preload`** (matches the W59 hold: preload NOT merged) |
| `Content-Security-Policy` | `default-src 'self'; script-src 'self' https://cdn.jsdelivr.net https://unpkg.com https://challenges.cloudflare.com 'sha256-/x7W7R75k8Roq0WaVRQX9blP4OufE5xbAdzklGxsgpw=' 'sha256-eIo8k7AGOcVwaQtwXTyHBbpDEoQSuXnoI28C6JMiFmE=' 'sha256-1/qvoPIGJFTFtIQTHGNpcRH6gNrP2dz+4iBzV5SxvTs=' 'sha256-/MilyytOjDl3jis0+uYBJQJjIPg+4lwW5bv5de0ilyw='; style-src 'self' 'unsafe-inline' https://fonts.googleapis.com https://unpkg.com; font-src 'self' https://fonts.gstatic.com data:; img-src 'self' data: blob: https:; media-src 'self' data: blob:; connect-src 'self' https://fczxcvlyydcqdhjkejmd.supabase.co wss://fczxcvlyydcqdhjkejmd.supabase.co http://192.168.4.1 http://showduino.local; worker-src 'self' blob:; frame-src https://challenges.cloudflare.com; form-action 'self'; object-src 'none'; base-uri 'self'; frame-ancestors 'none'` |
| `X-Frame-Options` | `DENY` |
| `X-Content-Type-Options` | `nosniff` |
| `Referrer-Policy` | `strict-origin-when-cross-origin` |
| `Permissions-Policy` | `camera=(), microphone=(), geolocation=(), payment=(), usb=()` |
| `Cross-Origin-Opener-Policy` | `same-origin-allow-popups` |
| `Access-Control-Allow-Origin` | `*` |
| `Server` | `cloudflare` |
| `CF-RAY` | present (e.g. `a63bba07d97a30be-SEA` on `/`) |
| `Report-To` / `Nel` | Cloudflare NEL group `cf-nel` present |

Also present: `Cache-Control: public, max-age=0, must-revalidate`, `ETag`,
`alt-svc: h3=":443"; ma=86400`. **No `Cross-Origin-Embedder-Policy` and no
`Cross-Origin-Resource-Policy`** are served (not in the intended `_headers`
record either — not a gap against the record, just noting the full picture).

### 1b. The live CSP matches the branch `_headers` record exactly

The CSP served live, compared after whitespace normalisation against the CSP in
the branch `_headers` record, is **byte-identical — including the stale hash**
`'sha256-/MilyytOjDl3jis0+uYBJQJjIPg+4lwW5bv5de0ilyw='` (see §2). So the live
edge policy and the repo record agree with each other, and both are one hash stale.

### 1c. Proxy evidence — Cloudflare is PROXIED, not DNS-only (W04)

- `Server: cloudflare` + `CF-RAY` on every response (200, 308 and 404).
- DNS: `show-duino.com` A record → `198.18.13.157` — **not** a GitHub Pages IP
  (GitHub Pages serves `185.199.108–111.x`). The address is Cloudflare-fronted.
- Direct GitHub Pages path `https://sumkindafreak.github.io/showduino.com/`
  returns **404** with `Server: GitHub.com` — the site is not reachable that way;
  the custom domain goes through Cloudflare.
- Conclusion: **Cloudflare proxy is ON (orange-cloud) and is the thing adding
  the security headers** — consistent with the W06 Transform Rules mechanism.
  GitHub Pages alone serves no custom security headers, so the headers observed
  cannot be coming from Pages. **W04 hosting model confirmed live: GitHub Pages
  serves, Cloudflare proxies and adds headers.**

### 1d. Extensionless URLs

- `/system.html` → **308** to `/system`; `/studio.html` → **308** to `/studio`;
  `/support.html` → **308** to `/support`. Extensionless `/system`, `/studio`,
  `/support` all return **200** with the full header set. (The 308s also carry
  the full header set.)

### 1e. 404 pages get only CSP, not the rest

`GET /gorefxtimeline` post-merge returns **404** whose headers carry `CSP`,
`Server: cloudflare` and `CF-RAY` — but **no** `Strict-Transport-Security`,
`X-Frame-Options`, `X-Content-Type-Options`, `Referrer-Policy`,
`Permissions-Policy` or `Cross-Origin-Opener-Policy`. The Transform Rules
apparently apply the full set to successful responses and only CSP to the
GitHub Pages 404 page. Minor gap; error pages are less exposed, but the W06
strict smoke run should cover a 404 path if full coverage is wanted.

### 1f. Retired routes — VERIFIED (post-merge deploy)

| Route | Pre-merge (16:32 GMT) | Post-merge (16:36 GMT) | Required |
|---|---|---|---|
| `/preview` | 302 → `https://show-duino.com/retired` | **404** | not 200 ✓ |
| `/preview/hauntsync.html` | 302 → `https://show-duino.com/retired` | **404** | not 200 ✓ |
| `/preview/` | 302 → `https://show-duino.com/retired` | — (not re-probed; same prefix) | not 200 ✓ (pre-merge) |
| `/gorefxtimeline` | **200** (`application/octet-stream`, 1674 B) | **404** | not 200 ✓ (post-merge) |
| `/gorefxtimeline/` | — | **404** | not 200 ✓ |
| `/retired` | — | **200** (2065 B) | exists ✓ |

- The pre-merge 200 on `/gorefxtimeline` was the old `main` still serving the
  orphaned file; the merged deploy removed it. Post-merge it is 404, as required.
- Note the behaviour change: pre-merge `/preview*` returned a 302 to `/retired`
  (the old redirect, presumably a Cloudflare rule / old `_redirects` era); post-merge
  they return plain GitHub Pages 404s. Both satisfy "not 200", but the friendly
  redirect to `/retired` is gone — if Toby wants retired URLs to land on the
  retired page, that needs a Cloudflare Bulk Redirect (GitHub Pages cannot do it).
- Branch-tree check confirms the deletions: the branch tree (316 entries, not
  truncated) contains **no** `preview/` paths and **no** `gorefxtimeline` path,
  and **no** `_redirects` file. `_headers` exists on the branch as the commented
  record (inert on Pages).

### 1g. W02 / W08 spot-checks live (bonus, post-merge)

- `https://show-duino.com/js/panels.js` → **200**, contains `bindPanel`
  (2 occurrences) — W02 fix confirmed live.
- `https://show-duino.com/js/support-form.js` → **200** — W08 externalised
  form handler confirmed live.

## 2. CSP hash check — STALE, regenerated (W06/W08)

- **Tool:** `node tools/csp-inline-hashes.mjs` (branch copy) run against a fresh
  full clone of the branch in `/tmp/lv-full`.
- **List output:** 3 current hashes — `'sha256-/x7W7R75k8Roq0WaVRQX9blP4OufE5xbAdzklGxsgpw='`
  (common `document.documentElement.classList.add('js');` snippet, 18 pages),
  `'sha256-eIo8k7AGOcVwaQtwXTyHBbpDEoQSuXnoI28C6JMiFmE='` (studio.html mobile
  cue-editor IIFE), `'sha256-1/qvoPIGJFTFtIQTHGNpcRH6gNrP2dz+4iBzV5SxvTs='`
  (studio.html `ConnectionDetector` init).
- **`--check` output (exit 1):**

  ```
  Content-Security-Policy: script-src lists hashes no page uses:
    'sha256-/MilyytOjDl3jis0+uYBJQJjIPg+4lwW5bv5de0ilyw='
  ```

  No missing hashes — the only problem is that one stale hash.
- **Cause confirmed:** the stale hash was the inline support-form handler in
  `support.html`; W08 moved it to `js/support-form.js`, which needs no hash.
- **Regenerated list written to:** `~/workspace/showduino-website-review/fixes/CSP_HASHES.md`
  — full corrected `script-src` (drop the stale hash, keep the other three) and
  the full corrected CSP. **NOT pushed to the branch** — left as a file for the
  coordinator, per the task.
- **Two places need the same one-hash removal:** (1) `_headers` in the repo,
  (2) the live Cloudflare Transform Rule (the live CSP still contains the stale
  hash — see §1b). The stale hash is harmless (it allowlists a script that no
  longer exists), but the "hashes are current" claim cannot be made until both
  are updated and `--check` passes.
- **Caveat:** the tool only scans root `*.html`. `archive/touchscreen-ui.html`
  has 3 inline `<script>` blocks not covered by any hash (it is served at
  `/archive/touchscreen-ui.html`, so its inline scripts would be blocked by the
  live CSP). Pre-existing, not introduced by this work — details in `CSP_HASHES.md`.
  Email templates (`supabase/email-templates/*.html`) have no scripts.

## 3. check-website — PASS on the branch AND on main

- **Branch** (`muse/website-fixes-w01-w83` @ `6c0cdd84`, full clone):

  ```
  PASS: 20 pages, 248 asset references, 56 scripts parsed.
  Static check only: live browser interaction, network APIs, deployment and hardware need separate tests.
  ```

  Exit code **0**.
- **Main** (fresh clone @ `ccac988d`, post-merge) — also run for comparison:
  `PASS: 20 pages, 248 asset references, 56 scripts parsed.`, exit **0**.
- **Pre-existing failure:** the known failure at the old `main` (`css/product-media.css`
  missing) **did not reproduce anywhere in this check**. The file exists on the
  branch, exists on the merged `main`, and even the pre-merge `main` file
  `https://raw.githubusercontent.com/.../main/css/product-media.css` returned
  200 during this probe — `main` has evidently moved on since that failure was
  recorded. Nothing in this result is attributable to the fixes work; no new
  failures appeared. **No failure is claimed as caused by this work.**

## What is verified

- [x] **W04 (host):** GitHub Pages serves, Cloudflare proxies (Server/CF-RAY/DNS evidence). Confirmed live.
- [x] **W06 (headers, live):** full intended header set is actually served on 200 pages via Cloudflare; live CSP matches the `_headers` record exactly. (Caveat: 404 pages get CSP only; HSTS has no preload/includeSubDomains, per the W59 hold.)
- [x] **W07 (retired routes):** `/preview*` and `/gorefxtimeline*` do not return 200 on the live merged site (404). `/retired` exists (200).
- [x] **W02 (live):** `panels.js` with `bindPanel` served live.
- [x] **W08 (live):** `support-form.js` served live; support form no longer inline.
- [x] **check-website:** passes on branch and merged main (20 pages, 248 assets, 56 scripts).
- [x] **CSP hashes:** current set determined; stale hash identified and corrected list written to `CSP_HASHES.md`.

## What is still unverified

- **CSP hash freshness end-to-end:** `--check` still fails (exit 1) until the
  stale hash is removed from `_headers` and from the live Cloudflare Transform
  Rule. Corrected list is in `CSP_HASHES.md`; neither place was edited here.
- **404 header coverage:** 404 pages lack HSTS/XFO/nosniff/etc. (CSP only).
  Needs a decision on whether the Transform Rules should cover error responses.
- **`/preview` redirect loss:** retired URLs now 404 instead of 302 → `/retired`.
  Needs a decision (Cloudflare Bulk Redirect) if the friendly redirect is wanted back.
- **W06 strict production smoke run** (workflow file is 403-blocked from the PR;
  the run itself was not attempted here beyond these manual probes).
- Everything static-check-only: live browser interaction, network APIs (Supabase
  calls from the live site), and deployment behaviour beyond the probes above
  were not tested by this check.

## Still needs Toby / live access (NOT attempted)

- **W01:** migration apply to Supabase (backup + branch first) + Google-OAuth return test + confirm table names.
- **W06:** Cloudflare Transform Rules edit (remove the stale CSP hash; optionally extend header coverage to 404s).
- **W07:** `hauntsync-forum-4b992` Firestore rules / disable.
- **W11:** firmware pixel slots 16 vs 32.
- **W17(a):** private bucket + signed URLs.
- **W18:** real Stripe price IDs + test checkout before any enablement.
- **W37/W38:** firmware line-limit / effect case.
- **W59:** subdomain-HTTPS inventory (before any preload decision — preload still not served, as held).
- **W60:** firmware doc links (checker authored, never run live).
- **W74:** bucket MIME restriction.
- **W77:** migration local-DB test then live apply.
- **W70:** Turnstile (held by decision; W68 stays ineffective — known gap).
- **W78:** blocked with the CI edit (403 workflows permission).
- **W50:** finding validity — reviewer call, not a code change.
- **W10/W16/W72/W32/W49/W53 follow-ups** as listed in `APPLY_REPORT.md`.
- **Workflow files:** the 4 edited workflow files remain unmerged (403-blocked);
  CI has not run on this work.

## Files produced by this check

- `~/workspace/showduino-website-review/fixes/LIVE_VERIFICATION.md` (this file)
- `~/workspace/showduino-website-review/fixes/CSP_HASHES.md` (regenerated hash list)
- Scratch (not for keeping): `/tmp/lv-full` (branch clone), `/tmp/lv-main` (main clone), `/tmp/lv-branch` (fetched branch files)
