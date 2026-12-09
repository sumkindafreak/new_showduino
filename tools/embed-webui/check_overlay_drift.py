#!/usr/bin/env python3
"""Fail CI when the S3 Studio overlay fork drifts from the website (AUD-C07).

Compares every file in web/studio-v4-overlay/ against the canonical website
Studio checkout and enforces the rule in overlay-differences.md:

* a file byte-identical to the website copy must be deleted, not overlaid;
* a file that differs from the website copy (or has no website equivalent)
  must be listed in the DRIFT-ALLOW-LIST block of overlay-differences.md
  with a reason, an owner and a review date;
* every allow-list entry must still exist in the overlay directory.

Usage:
    python tools/embed-webui/check_overlay_drift.py --website-root _studio-canonical

Exit 0 when clean, 1 with a per-file report otherwise. Stdlib only.
"""

from __future__ import annotations

import argparse
import os
import sys

ALLOW_BEGIN = "BEGIN DRIFT-ALLOW-LIST"
ALLOW_END = "END DRIFT-ALLOW-LIST"


def read_allow_list(path: str) -> set[str]:
    entries: set[str] = set()
    inside = False
    with open(path, "r", encoding="utf-8") as fh:
        for line in fh:
            stripped = line.strip()
            if ALLOW_BEGIN in stripped:
                inside = True
                continue
            if ALLOW_END in stripped:
                inside = False
                continue
            if inside and stripped and not stripped.startswith("<!--"):
                entries.add(stripped)
    if not entries:
        raise RuntimeError(f"No DRIFT-ALLOW-LIST entries found in {path}")
    return entries


def list_overlay_files(overlay_dir: str) -> list[str]:
    out: list[str] = []
    for dirpath, _dirnames, filenames in os.walk(overlay_dir):
        for name in filenames:
            if name == "overlay-differences.md":
                continue
            full = os.path.join(dirpath, name)
            out.append(os.path.relpath(full, overlay_dir).replace(os.sep, "/"))
    return sorted(out)


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--website-root", required=True,
                        help="Path to a checkout of sumkindafreak/showduino.com")
    parser.add_argument("--repo-root", default=None,
                        help="Firmware repo root (default: two levels above this script)")
    args = parser.parse_args()

    repo_root = args.repo_root or os.path.normpath(
        os.path.join(os.path.dirname(__file__), "..", ".."))
    overlay_dir = os.path.join(repo_root, "web", "studio-v4-overlay")
    differences = os.path.join(overlay_dir, "overlay-differences.md")

    try:
        allowed = read_allow_list(differences)
    except (OSError, RuntimeError) as exc:
        print(f"DRIFT FAIL: {exc}")
        return 1

    problems: list[str] = []
    overlay_files = list_overlay_files(overlay_dir)

    for rel in overlay_files:
        website_path = os.path.join(args.website_root, rel)
        overlay_path = os.path.join(overlay_dir, rel)
        with open(overlay_path, "rb") as fh:
            overlay_bytes = fh.read()
        if not os.path.isfile(website_path):
            if rel in allowed:
                print(f"DRIFT OK (S3-only, allow-listed): {rel}")
            else:
                problems.append(
                    f"{rel}: no website equivalent and not in the allow-list — "
                    "add it to overlay-differences.md with a reason/owner/review date, "
                    "or delete it.")
            continue
        with open(website_path, "rb") as fh:
            website_bytes = fh.read()
        if overlay_bytes == website_bytes:
            problems.append(
                f"{rel}: byte-identical to the website copy — delete the overlay file.")
        elif rel in allowed:
            print(f"DRIFT OK (deliberate, allow-listed): {rel}")
        else:
            problems.append(
                f"{rel}: differs from the website copy but is not in the allow-list — "
                "converge it (delete the overlay) or record the divergence in "
                "overlay-differences.md.")

    for rel in sorted(allowed):
        if rel not in overlay_files:
            problems.append(
                f"{rel}: listed in the allow-list but no longer in the overlay — "
                "remove the stale entry.")

    if problems:
        print("DRIFT FAIL: S3 Studio overlay has drifted from the website Studio:")
        for problem in problems:
            print(f"  - {problem}")
        return 1
    print(f"DRIFT OK: {len(overlay_files)} overlay file(s) checked, "
          f"{len(allowed)} allow-listed divergence(s).")
    return 0


if __name__ == "__main__":
    sys.exit(main())
