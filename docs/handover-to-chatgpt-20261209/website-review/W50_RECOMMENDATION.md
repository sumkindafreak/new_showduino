# W50 — Reviewer recommendation: DROP the finding as invalid

- **Finding:** W50 (Medium) — "`tools/db-test-local.sh` W005 rollback ignores `moderation_log`" (BUG_REVIEW.md §W50, `[I-F09]`).
- **Repo / branch checked:** `sumkindafreak/showduino.com`, branch `muse/website-fixes-w01-w83` @ `6c0cdd8490b5407ae01df43616107e281db896d1` (live via GitHub API `get_file_contents`). The file is byte-identical on `main` @ `850dea0`, so this is not a branch artefact.
- **Verdict: (a) DROP the finding as invalid. No code change. Do not apply the authored patch.**
- **Date:** 2026-12-02. Reviewer only — nothing pushed, merged, or edited in the repo.

## One-sentence reason

The finding describes a rollback that does not exist, proposes DELETEs that the database itself forbids, and predicts a failure mode that cannot happen — `moderation_log` is append-only by trigger, the script already excludes it from its rollback check by design, and every run uses a fresh database that is dropped on exit.

## Evidence

All line numbers are from the live branch copies fetched 2026-12-02 (identical on `main`).

### 1. The patch's anchors are absent — the described rollback does not exist

`tools/db-test-local.sh` is 68 lines, not "lines 1–40". The W005 section is lines 44–64, and it contains **no** inline DELETEs at all:

- No `TEST_POST_ID` variable, no `DELETE FROM posts`, no `DELETE FROM community_reports`, no comment "W005 rollback: deletes the post row…". The patch's old-text anchor (PATCHES.md, mediums, W50) matches nothing in the file.
- The W005 rollback is delegated to a separate SQL file, line 55: `run "$W005_ROLLBACK"` where `W005_ROLLBACK=supabase/rollback/20261023090000_w005_community_protection.rollback.sql` (line 47). That rollback file restores W004 definitions (policies/functions); it deletes no test data rows.
- The script inserts no post, hides nothing, and asserts nothing about a post — the W005 test is `supabase/tests/w005_community_protection.sql`, run at lines 50–51 and again at line 63 after re-apply. BUG_REVIEW's "inserts a post, hides it, asserts it is hidden, then rolls back by deleting the post row and the `community_reports` row" matches no code in the script.
- BUG_REVIEW's migration citation is also wrong: `supabase/migrations/20261023090000_w005_community_protection.sql:120–140` is the quota/`my_usage()`/`enforce_account_limit()` section, not the hide/moderation section (§4, "Moderation evidence and file removal", lines ~177–216). The hide path is `admin_moderate()` (defined in the W004 migration, line 573), which logs via `log_moderation()` — it never deletes rows.

### 2. `moderation_log` is append-only — by an enforced trigger, not just by convention

`supabase/migrations/20261018100000_w004_roles_and_community.sql`, §11 "Moderation audit trail (append-only)", lines 532–557:

- Table definition, lines 532–541; RLS enabled, line 544; `revoke all … from public, anon, authenticated, service_role`, line 545; only a SELECT policy for the owner, lines 546–547 — **no DELETE policy exists at all**.
- The hard block, lines 549–557:

```sql
create function public.moderation_log_append_only() returns trigger language plpgsql set search_path = '' as $$
begin
  raise exception 'The moderation log is append-only.' using errcode = '42501';
end;
$$;
create trigger moderation_log_append_only before update or delete on public.moderation_log
  for each row execute function public.moderation_log_append_only();
create trigger moderation_log_no_truncate before truncate on public.moderation_log
  for each statement execute function public.moderation_log_append_only();
```

A `BEFORE DELETE` trigger fires for every role, including the local superuser the test script runs as, so the patch's `DELETE FROM moderation_log WHERE post_id = …` would raise `42501 'The moderation log is append-only.'` instead of cleaning anything up. (It would also match nothing in any case: `moderation_log` has no `post_id` column — its columns are `id, actor_id, action, target_type, target_id, reason, details, created_at`.)

The design is stated twice more in the repo:

- W005 migration header, lines 7–9 and §4 comment lines 180–182: "The owner acts only through the logged `admin_moderate()` function (restore, hide, remove), **never by deleting rows**."
- W005 rollback file, line 2: `-- moderation_log is append-only, so its 'migration_applied' entry stays; a rollback entry is added.` — and lines 57–58 do exactly that, `INSERT`ing a `migration_rolled_back` row rather than deleting anything. Deleting log rows would destroy the audit trail the W005 migration exists to create.
- Consistent with W42 (same review): reports/`moderation_log` are "deliberately kept after deletion".

### 3. The predicted failure mode cannot happen — two independent reasons

(a) **No accumulation across runs.** `tools/db-test-local.sh:11–14` creates a fresh database per run (`db="showduino_test_$$"`) and drops it on exit (`trap '… drop database if exists $db …' EXIT`). A "second run" never sees a first run's rows, stale or otherwise.

(b) **No count-sensitive assertion within a run.** The W005 test file wraps all its own work in `begin; … rollback;` (`supabase/tests/w005_community_protection.sql:4` and `:164` — header: "Everything is rolled back"). Its only `moderation_log` assertions are existence checks, lines 151–152 (`exists … action = 'file_removed' …` and `exists … action = 'migration_applied' …`), never counts — extra log rows cannot fail them.

(c) **The script already handles this, deliberately.** The W005 rollback check, `tools/db-test-local.sh:57`, compares the catalogue snapshots with `moderation_log` excluded on *both* sides:

```sh
if ! diff -u <(grep -v moderation_log "$tmp/w004.txt") <(grep -v moderation_log "$tmp/w005-rolled-back.txt"); then
```

That exclusion is the correct handling of an append-only audit log (the rollback legitimately *adds* a `migration_rolled_back` row), not an oversight. The finding mistakes a deliberate design decision for a bug.

### 4. The patch's own alternative is already the reality

BUG_REVIEW's fix offers "add `moderation_log` to the rollback, **or** wrap the whole test in a transaction that rolls back". The second option is already true: the W005 test file runs inside `begin … rollback` (see §3b). There is nothing left for either branch of the fix to do.

### 5. Applying the patch would make things worse

- The `DELETE FROM moderation_log …` statement would error (`42501`, see §2). Under the script's `set -euo pipefail` (line 10) that failure mode is at best noise and at worst a spurious script failure, depending on how the statement is invoked.
- The patch also re-issues deletes of `community_reports` and `posts` by a `TEST_POST_ID` that does not exist in the script, so the added lines would be dead code referencing an undefined variable (fatal under `set -u`).

## Recommendation

- **Drop W50 entirely.** Remove it from the Fixed count; it is not a fix, not a partial, and not a question for Toby — the repo already answers it.
- **Do not apply the authored patch** in `fixes/patches/mediums/PATCHES.md` (W50 section), and do not author a corrected version: no genuinely warranted code change exists. The "explicit deletes OR wrapping transaction" choice in FIX_TRACKER is moot — the transaction already exists and the deletes are forbidden.
- **Tracker corrections needed** (coordinator, not this review): FIX_TRACKER.md lists W50 as "Fixed" (counts table and Mediums table) — change to "Dropped — invalid as written (see W50_RECOMMENDATION.md)" and adjust the Fixed count 39 → 38 (total findings 83 unchanged; dropped findings are not fixed). The mediums TRACKER.md W50 row needs the same correction. The W50 patch section in `fixes/patches/mediums/PATCHES.md` should be struck/annotated as withdrawn, not left looking applicable.
- **Optional, not required:** a one-line comment above `tools/db-test-local.sh:57` noting the `grep -v moderation_log` exclusion is deliberate because the log is append-only (per the W004 trigger) would stop a future reviewer re-raising W50. This is documentation hygiene only; it is not a fix and should not block or delay the PR either way.

## Exact wording to add to APPLY_REPORT.md

> **W50:** NOT applied — finding dropped as invalid on reviewer evidence (see `fixes/W50_RECOMMENDATION.md`). Its patch anchors are absent (`tools/db-test-local.sh` has no inline W005 rollback, no `TEST_POST_ID`, and no `DELETE FROM` at all; the W005 rollback is the separate file `supabase/rollback/20261023090000_w005_community_protection.rollback.sql`). The proposed `DELETE FROM moderation_log` contradicts the append-only design enforced by the `moderation_log_append_only` BEFORE UPDATE/DELETE trigger (`supabase/migrations/20261018100000_w004_roles_and_community.sql:549–557`, raising `42501 'The moderation log is append-only.'`), and `moderation_log` has no `post_id` column. The predicted failure cannot occur: each script run creates a fresh database and drops it on exit (`tools/db-test-local.sh:11–14`), the W005 test file runs inside its own `begin … rollback` (`supabase/tests/w005_community_protection.sql:4,164`), its `moderation_log` assertions are existence checks only (lines 151–152), and the script's rollback check already excludes `moderation_log` by design (line 57). No corrected fix is warranted; FIX_TRACKER.md must be corrected from "Fixed" to "Dropped — invalid".

## Sources checked (live, branch `muse/website-fixes-w01-w83` @ `6c0cdd84`, verified identical on `main` @ `850dea0` where stated)

- `tools/db-test-local.sh` (68 lines; W005 § lines 44–64; fresh-DB lines 11–14; exclusion line 57) — identical on `main`.
- `supabase/migrations/20261018100000_w004_roles_and_community.sql` (§11, lines 532–557; `admin_moderate` line 573; `log_moderation` lines 559–564).
- `supabase/migrations/20261023090000_w005_community_protection.sql` (header lines 7–9; §4 lines 180–182; `migration_applied` insert lines 212–214; lines 120–140 are the quota section, not moderation).
- `supabase/rollback/20261023090000_w005_community_protection.rollback.sql` (line 2 append-only comment; `migration_rolled_back` insert lines 57–58).
- `supabase/tests/w005_community_protection.sql` (164 lines; `begin` line 4, `rollback` line 164; existence assertions lines 151–152).
- BUG_REVIEW.md §W50 and §W42; `fixes/patches/mediums/PATCHES.md` W50 section; FIX_TRACKER.md W50 row.
