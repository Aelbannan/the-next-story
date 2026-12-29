#!/usr/bin/env python3
"""Fast single-TU compile + objdiff helper for matching loops (humans & agents).

Usage:
  python tools/match_tu.py atn/ParseTree
  python tools/match_tu.py atn/ParseTree --disasm
  python tools/match_tu.py atn/ParseTree --diff Eval__Q23atn12OperatorNodeFv

Needs ninja as a module of Python (pip install ninja).
"""

import argparse
import json
import os
import subprocess
import sys
import time
from pathlib import Path

VERSION = "SLSEXJ"
BUILD_DIR = Path("build") / VERSION
EXE = ".exe" if os.name == "nt" else ""
OBJDIFF = Path(f"build/tools/objdiff-cli{EXE}")
DTK = Path(f"build/tools/dtk{EXE}")


def normalize_unit(name: str) -> str:
    name = name.replace("\\", "/")
    for prefix in ("src/", "main/"):
        if name.startswith(prefix):
            name = name[len(prefix) :]
    for suffix in (".cpp", ".c", ".o"):
        if name.endswith(suffix):
            name = name[: -len(suffix)]
    return name


def run_disasm(unit: str) -> int:
    target_o = BUILD_DIR / "obj" / f"{unit}.o"
    if not target_o.exists():
        print(f"Target object not found: {target_o}", file=sys.stderr)
        return 1
    tmp_s = Path("build/tmp") / f"{unit.replace('/', '_')}.s"
    tmp_s.parent.mkdir(parents=True, exist_ok=True)
    r = subprocess.run([str(DTK), "elf", "disasm", str(target_o), str(tmp_s)],
                       capture_output=True, text=True)
    if r.returncode != 0:
        print(r.stderr, file=sys.stderr)
        return r.returncode
    print(tmp_s.read_text(encoding="utf-8"))
    return 0


def main() -> int:
    ap = argparse.ArgumentParser(description="Compile one TU and report objdiff match status.")
    ap.add_argument("unit", help="TU path, e.g. atn/ParseTree or src/atn/ParseTree.cpp")
    ap.add_argument("--disasm", action="store_true", help="Print target assembly via dtk and exit")
    ap.add_argument("--diff", metavar="SYMBOL", help="Print instruction diff for a specific symbol")
    ap.add_argument("--no-build", action="store_true", help="Skip ninja build step")
    ap.add_argument("--no-lint", action="store_true", help="Skip anti-smell lint check")
    ap.add_argument("--strict-lint", action="store_true", help="Ignore // lint:allow(...) suppressions")
    args = ap.parse_args()

    unit = normalize_unit(args.unit)
    if args.disasm:
        return run_disasm(unit)

    t0 = time.perf_counter()
    lint_failed = False
    if not args.no_lint:
        from lint_decomp import lint_file

        candidates = [
            Path("src") / f"{unit}.cpp",
            Path("src") / f"{unit}.c",
            Path("include") / f"{unit}.h",
        ]
        lint_errors = []
        for p in candidates:
            if p.exists():
                lint_errors.extend(lint_file(p, strict=args.strict_lint))
        if lint_errors:
            lint_failed = True
            print(f"LINT FAILED ({len(lint_errors)} violation(s)):", file=sys.stderr)
            for err in lint_errors:
                print(f"  {err}", file=sys.stderr)
    if not args.no_build:
        obj_target = str((BUILD_DIR / "src" / f"{unit}.o").as_posix())
        r = subprocess.run([sys.executable, "-m", "ninja", obj_target],
                           capture_output=True, text=True)
        if r.returncode != 0:
            print(r.stdout)
            print(r.stderr, file=sys.stderr)
            return r.returncode

    cmd = [str(OBJDIFF), "diff", "-u", f"main/{unit}", "-o", "-", "--format", "json"]
    cmd += ["-c", "functionRelocDiffs=none"]  # like report.json: names of data labels do not count
    if args.diff:
        cmd.append(args.diff)
    r = subprocess.run(cmd, capture_output=True, text=True)
    if r.returncode != 0:
        print(r.stderr, file=sys.stderr)
        return r.returncode

    data = json.loads(r.stdout)
    dt_ms = (time.perf_counter() - t0) * 1000.0

    left = data.get("left") or {}
    right = data.get("right") or {}
    # dtk names the padding between functions gap_*; it is no function of the file
    funcs = [
        s for s in (left.get("symbols") or []) if s.get("instructions") and not s.get("name", "").startswith("gap_")
    ]

    if not funcs:
        print(f"[{unit}] No .text functions found ({dt_ms:.0f} ms)")
        return 0

    matched = 0
    print(f"=== {unit} ({dt_ms:.0f} ms) ===")
    for fn in funcs:
        name = fn.get("name", "?")
        size = int(fn.get("size", 0))
        pct = float(fn.get("match_percent", 0.0))
        if pct >= 100.0:
            matched += 1
            tag = "MATCH"
        elif pct > 0.0:
            tag = f"{pct:5.1f}%"
        else:
            tag = "  0.0%"
        print(f"  {tag:6s}  0x{size:04X} ({size:4d} B)  {name}")

    if args.diff:
        l_fn = next((s for s in funcs if s.get("name") == args.diff), None)
        r_syms = right.get("symbols") or []
        r_fn = next((s for s in r_syms if s.get("name") == args.diff), None)
        if l_fn is None:
            print(f"\nSymbol not found in target: {args.diff}", file=sys.stderr)
            return 1
        print(f"\n--- Diff: {args.diff} ---")
        l_insns = l_fn.get("instructions") or []
        r_insns = (r_fn.get("instructions") or []) if r_fn else []
        n = max(len(l_insns), len(r_insns))
        for i in range(n):
            li = l_insns[i] if i < len(l_insns) else {}
            ri = r_insns[i] if i < len(r_insns) else {}
            lt = (li.get("instruction") or {}).get("formatted", "")
            rt = (ri.get("instruction") or {}).get("formatted", "")
            kind = li.get("diff_kind") or ri.get("diff_kind")
            mark = "!" if kind else " "
            print(f"  {mark} {lt:38s} | {rt}")

    print(f"Summary: {matched}/{len(funcs)} matched" + (" [LINT FAILED]" if lint_failed else " [LINT OK]"))
    if lint_failed:
        return 3
    return 0 if matched == len(funcs) else 2


if __name__ == "__main__":
    raise SystemExit(main())
