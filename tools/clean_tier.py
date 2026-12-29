#!/usr/bin/env python3
"""Clean-tier tracker: verifies that every matched TU is also smell-free.

Reads build/SLSEXJ/report.json and runs lint_decomp.py on every TU with
matched functions (both its src/ file and matching include/ header).

Goal: dirty matched TUs == 0 from day 1.

Usage:
  python tools/clean_tier.py           # print clean-tier summary
  python tools/clean_tier.py --check   # exit 1 if any matched TU has smells
"""

from __future__ import annotations

import argparse
import json
import sys
from pathlib import Path

from lint_decomp import lint_file

REPORT_PATH = Path("build/SLSEXJ/report.json")


def corresponding_header(src_path: Path) -> Path:
    parts = list(src_path.parts)
    if parts and parts[0] == "src":
        parts[0] = "include"
    return Path(*parts).with_suffix(".h")


def main() -> int:
    ap = argparse.ArgumentParser(description="Report and enforce clean-tier status for matched TUs.")
    ap.add_argument("--report", type=Path, default=REPORT_PATH, help="Path to report.json")
    ap.add_argument("--check", action="store_true", help="Exit 1 if any matched TU is dirty")
    ap.add_argument("--strict", action="store_true", default=True, help="Enforce strict lint (default: on)")
    args = ap.parse_args()

    if not args.report.exists():
        print(f"Report not found: {args.report} (run ninja first)", file=sys.stderr)
        return 1

    data = json.loads(args.report.read_text(encoding="utf-8"))
    total_matched_tus = 0
    clean_tus = 0
    dirty_tus = []
    clean_funcs = 0
    clean_bytes = 0
    dirty_funcs = 0
    dirty_bytes = 0
    vendored_tus = 0
    vendored_funcs = 0
    vendored_bytes = 0

    for unit in data.get("units", []):
        m = unit.get("measures") or {}
        mf = int(m.get("matched_functions", 0))
        mc = int(m.get("matched_code", 0))
        if mf <= 0:
            continue

        meta = unit.get("metadata") or {}
        src_str = meta.get("source_path")
        if not src_str:
            continue
        src_path = Path(src_str)
        if src_path.parts and src_path.parts[0] == "libs":
            vendored_tus += 1
            vendored_funcs += mf
            vendored_bytes += mc
            continue
        hdr_path = corresponding_header(src_path)

        total_matched_tus += 1
        violations = []
        if src_path.exists():
            violations.extend(lint_file(src_path, strict=args.strict))
        if hdr_path.exists():
            violations.extend(lint_file(hdr_path, strict=args.strict))

        if violations:
            dirty_funcs += mf
            dirty_bytes += mc
            dirty_tus.append((unit.get("name", src_str), mf, mc, violations))
        else:
            clean_tus += 1
            clean_funcs += mf
            clean_bytes += mc

    print("Clean Tier Summary:")
    print(f"  Project TUs  : {total_matched_tus} ({clean_tus} clean, {len(dirty_tus)} dirty)")
    print(f"  Clean code   : {clean_funcs} functions / {clean_bytes:,} bytes")
    print(f"  Dirty code   : {dirty_funcs} functions / {dirty_bytes:,} bytes")
    if vendored_tus:
        print(f"  Vendored SDK : {vendored_tus} TUs / {vendored_funcs} functions / {vendored_bytes:,} bytes (libs/)")

    if dirty_tus:
        print("\nDirty matched TUs:")
        for name, mf, mc, viols in dirty_tus:
            print(f"  - {name}: {mf} funcs, {mc} B, {len(viols)} violation(s)")
            for v in viols[:5]:
                print(f"      {v}")
        if args.check:
            return 1
    return 0


if __name__ == "__main__":
    raise SystemExit(main())
