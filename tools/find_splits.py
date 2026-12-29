#!/usr/bin/env python3
"""Find original translation-unit boundaries from the evidence left in the DOL.

Inputs: config symbols/splits, the dtk-split objects (their relocations give
exact function -> data references), build/<ver>/rtti.json and the DOL itself.

Model
-----
The linker keeps files in the same order in every section, and MWCC emits one
constant pool per file.  So:

* Every object in .sdata2/.rodata is private to one file (vague-linkage objects
  are detected by their implausible span and dropped, see --outliers).  No
  boundary can lie between two functions that use the same private object, nor
  where the data order would contradict the text order.  What remains are
  *blocks* of functions that must share a file, separated by *gaps*.
* A gap is only called a boundary when there is positive evidence for one:
    pools    both sides have their own string pool; a file has only one
    pool-end the left string pool, which closes a file's .rodata, lies before
             .rodata used on the right
    dup      a literal value is emitted again (pools never repeat a value)
    pad      a pool ends in alignment padding, only added at the end of a file
    str      the same literal string is emitted again
    sinit    the gap holds a static initialiser, which closes a file
* Functions inside the gap are then given to one side by hard evidence (private
  data, class vtables, static initialisers, thunks) or, failing that, by soft
  evidence (who calls them).

Confidence
----------
  high    existence proven and every function next to the boundary is placed by
          hard evidence (or the gap is empty)
  medium  existence proven, position rests on callers
  low     existence proven, position only known to an interval
  none    no positive evidence; reported with --all, never to be applied.  Marked
          "one of N" when a repeated literal proves a boundary in one of N gaps

Usage: find_splits.py [--range A B] [--level high] [--all] [--json OUT]
       find_splits.py --validate   (compare against the known files below)
       find_splits.py --outliers
"""

from __future__ import annotations

import argparse
import bisect
import json
import re
import struct
from collections import defaultdict
from pathlib import Path

ROOT = Path(__file__).resolve().parent.parent
VERSION = "SLSEXJ"
# Private pool objects never span more functions than the largest known file
# (CharaTask.cpp, 434); anything wider is shared data in a pool section.
MAX_PRIVATE_SPAN = 600
POOLS = (".sdata2", ".rodata")
CTORS = (0x8072D2A0, 0x8072D440)
STATE = (".data", ".bss", ".sdata", ".sbss")

LIBRARY_START = 0x8059D000  # nw4r and the SDK follow; other compilers and flags

# Known files used by --validate: contiguous runs, each cut into its files.
# "tune" was looked at while writing the rules, "hold" was not.
KNOWN = {
    "tune": [
        ("CharaTask..ControlBreakOpen", 0x801354B4, 0x801880D0),
        ("gmk", 0x803F744C, 0x80421AB8),
    ],
    "hold": [
        ("chr A", 0x801880D0, 0x801C3414),
        ("chr B", 0x801C3DCC, 0x801CC0AC),
        ("Event data", 0x80203930, 0x80204230),
        ("GameBgm..GameEventScript", 0x8037C8C4, 0x803B27F8),
        ("MP", 0x804CD97C, 0x804FF964),
        ("Event/Action*", 0x805510FC, 0x805634D4),
        ("HBM", 0x805C00E0, 0x805C3FD4),
        ("nw4hbm lyt", 0x805CD490, 0x805D7CE0),
        ("nw4hbm ut", 0x805D7F90, 0x805E06D4),
        ("RVL OS..DVD", 0x805EC080, 0x80605FE4),
        ("RVL GX", 0x80611060, 0x80618F60),
        ("BTE", 0x806265D0, 0x80653D94),
        ("MSL_C", 0x8067A238, 0x8068B1A4),
    ],
}


class Dol:
    def __init__(self, path: Path):
        self.data = path.read_bytes()
        h = struct.unpack(">54I", self.data[:216])
        self.segs = [s for s in zip(h[:18], h[18:36], h[36:54]) if s[2]]

    def read(self, addr: int, n: int) -> bytes:
        for off, a, size in self.segs:
            if a <= addr < a + size:
                return self.data[off + addr - a : off + min(addr - a + n, size)]
        return b""

    def u32(self, addr: int) -> int:
        b = self.read(addr, 4)
        return struct.unpack(">I", b)[0] if len(b) == 4 else 0


def cstr(data: bytes, pos: int) -> str:
    return data[pos : data.index(b"\0", pos)].decode("latin1")


class Program:
    """Functions, data objects and references, all by address."""

    def __init__(self):
        cfg = ROOT / "config" / VERSION
        self.build = ROOT / "build" / VERSION
        self.dol = Dol(ROOT / "orig" / VERSION / "sys" / "main.dol")
        self.by_name = defaultdict(list)
        self.funcs = []  # (addr, size, name)
        self.objs = defaultdict(list)  # section -> [(addr, size, name)]
        self.sections = {}
        for line in open(cfg / "symbols.txt", encoding="utf8"):
            m = re.match(r"(.+?) = (\.?\w+):0x([0-9A-F]+); // (.*)", line)
            if not m:
                continue
            name, sec, addr, attrs = m[1], m[2], int(m[3], 16), m[4]
            size = re.search(r"size:0x([0-9A-F]+)", attrs)
            size = int(size[1], 16) if size else 0
            self.by_name[name].append((sec, addr, attrs))
            if sec == ".text" and "type:function" in attrs:
                self.funcs.append((addr, size, name))
            elif sec.startswith(".") and "type:object" in attrs:
                self.objs[sec].append((addr, size, name))
        self.funcs.sort()
        self.faddr = [f[0] for f in self.funcs]
        self.oaddr = {}
        for sec, lst in self.objs.items():
            lst.sort()
            self.oaddr[sec] = [o[0] for o in lst]
        self.splits = self._load_splits(cfg / "splits.txt")
        self._load_relocs()
        self._load_rtti()

    @staticmethod
    def _load_splits(path: Path):
        out, name = defaultdict(dict), None
        for line in open(path, encoding="utf8"):
            m = re.match(r"(\S.*):\s*$", line)
            if m:
                name = m[1]
                continue
            m = re.match(r"\s+(\S+)\s+start:0x(\w+) end:0x(\w+)", line)
            if m and name != "Sections":
                out[name][m[1]] = (int(m[2], 16), int(m[3], 16))
        return dict(out)

    def func_at(self, addr: int):
        i = bisect.bisect_right(self.faddr, addr) - 1
        if i >= 0 and addr < self.funcs[i][0] + max(self.funcs[i][1], 4):
            return i
        return None

    def obj_at(self, addr: int):
        for sec, starts in self.oaddr.items():
            i = bisect.bisect_right(starts, addr) - 1
            if i >= 0 and addr < starts[i] + max(self.objs[sec][i][1], 1):
                return sec, i
        return None

    def _load_relocs(self):
        self.uses = defaultdict(set)  # object -> functions
        self.frefs = defaultdict(set)  # function -> objects
        self.ops = defaultdict(set)  # object -> load/store opcodes seen
        self.callers = defaultdict(set)  # function -> calling functions
        self.callees = defaultdict(set)
        self.data_refs = defaultdict(set)  # object -> objects/functions pointing at it
        self.ctors = set()
        self.dropped = 0
        cfg = json.load(open(self.build / "config.json", encoding="utf8"))
        for unit in cfg["units"]:
            self._read_obj(ROOT / unit["object"])
        for a in range(*CTORS, 4):
            f = self.func_at(self.dol.u32(a))
            if f is not None:
                self.ctors.add(f)

    def _read_obj(self, path: Path):
        d = path.read_bytes()
        shoff = struct.unpack_from(">I", d, 32)[0]
        num, shstr = struct.unpack_from(">HH", d, 48)
        sh = [struct.unpack_from(">10I", d, shoff + 40 * i) for i in range(num)]
        names = [cstr(d, sh[shstr][4] + s[0]) for s in sh]
        syms = []
        for s in sh:
            if s[1] == 2:
                strs = sh[s[6]][4]
                for k in range(s[5] // 16):
                    n, v, _, _, _, x = struct.unpack_from(">IIIBBH", d, s[4] + 16 * k)
                    syms.append((cstr(d, strs + n), v, x))
        base = {}
        for n, v, x in syms:
            if 0 < x < num and x not in base:
                c = [e for e in self.by_name.get(n, ()) if e[0] == names[x]]
                if len(c) == 1:
                    base[x] = c[0][1] - v
        for s in sh:
            if s[1] != 4:
                continue
            if s[7] not in base:
                self.dropped += s[5] // 12
                continue
            for k in range(s[5] // 12):
                off, info, add = struct.unpack_from(">IIi", d, s[4] + 12 * k)
                n, v, x = syms[info >> 8]
                if 0 < x < num:
                    target = base[x] + v + add if x in base else None
                else:
                    c = self.by_name.get(n, ())
                    if len(c) > 1:
                        c = [e for e in c if "scope:local" not in e[2]]
                    target = c[0][1] + add if len(c) == 1 else None
                if target is None:
                    self.dropped += 1
                    continue
                self._add_ref(names[s[7]], base[s[7]] + off, target)

    def _add_ref(self, sec: str, src: int, target: int):
        tf = self.func_at(target)
        to = None if tf is not None else self.obj_at(target)
        if sec == ".text":
            f = self.func_at(src)
            if f is None:
                return
            if tf is not None:
                if tf != f:
                    self.callers[tf].add(f)
                    self.callees[f].add(tf)
            elif to:
                self.uses[to].add(f)
                self.frefs[f].add(to)
                self.ops[to].add(self.dol.u32(src & ~3) >> 26)
        elif sec in (".data", ".rodata", ".sdata", ".sdata2"):
            o = self.obj_at(src)
            if o and tf is not None:
                self.data_refs[tf].add(o)
            elif o and to and o != to:
                self.data_refs[to].add(o)

    def _load_rtti(self):
        """Own methods of each class: slots not inherited from a base vtable."""
        classes = json.load(open(self.build / "rtti.json", encoding="utf8"))["classes"]
        first = {}

        def ancestors(c):
            """Every base, from the RTTI base list: (typeinfo, offset) pairs."""
            out, at = set(), self.dol.u32(c["typeinfo"] + 4)
            while at and (ti := self.dol.u32(at)):
                out.add(ti)
                at += 8
            return out

        for c in classes:
            c["bases"] = ancestors(c)

        self.vtables = {}  # object -> class dict
        for c in sorted(classes, key=lambda c: (len(c["bases"]), c["vtable"])):
            o = self.obj_at(c["vtable"])
            c["own"] = set()
            c["name_addr"] = self.dol.u32(c["typeinfo"])
            if not re.fullmatch(r"[A-Za-z_][\w:<>,\- *&\[\]()]+", c["name"] or ""):
                continue  # not a real typeinfo
            if o:
                self.vtables[o] = c
            for m in c["vtable_methods"]:
                f = self.func_at(m)
                if f is not None and first.setdefault(f, c) is c:
                    c["own"].add(f)
        self.method_of = first
        self.vtable_users = defaultdict(set)
        for o, c in self.vtables.items():
            for f in self.uses.get(o, ()):
                self.vtable_users[f].add(o)

    # -- literals -----------------------------------------------------------
    def literal(self, o):
        """Pooled-literal key for a constant, or None if it may be a variable."""
        sec, i = o
        addr, size, _ = self.objs[sec][i]
        ops = self.ops.get(o, set())
        if ops and ops <= {48, 49}:  # lfs
            return ("f", self.dol.read(addr, 4))
        if ops and ops <= {50, 51} and size == 8:  # lfd
            return ("d", self.dol.read(addr, 8))
        return None

    def addr(self, o) -> int:
        return self.objs[o[0]][o[1]][0]

    def is_string_pool(self, o):
        """The per-file @stringBase0: several strings, used by code only.  It is
        the last thing a file puts in .rodata."""
        if o[0] != ".rodata" or self.data_refs.get(o) or not self.strings(o):
            return False
        a, size, _ = self.objs[o[0]][o[1]]
        return self.dol.read(a, size).count(0) >= 3

    def strings(self, o):
        sec, i = o
        addr, size, _ = self.objs[sec][i]
        if sec != ".rodata" or size < 5:
            return set()
        raw = self.dol.read(addr, size)
        if any(b >= 0x80 or (b < 0x20 and b not in (0, 9, 10, 13)) for b in raw):
            # Shift-JIS text is common; accept it only if it decodes cleanly.
            try:
                raw.decode("shift_jis")
            except UnicodeDecodeError:
                return set()
            if any(b < 0x20 and b not in (0, 9, 10, 13, 27) for b in raw):
                return set()
        return {s for s in raw.split(b"\0") if len(s) >= 4}


class Analysis:
    def __init__(self, prog: Program):
        self.p = p = prog
        self.private = {}
        self.outliers = []
        for o, fs in p.uses.items():
            if o[0] in POOLS:
                if max(fs) - min(fs) > MAX_PRIVATE_SPAN:
                    self.outliers.append(o)
                else:
                    self.private[o] = fs
        self._blocks()
        while (o := self._contradiction()) is not None:
            self.outliers.append(o)
            del self.private[o]
            self._blocks()

    def _contradiction(self):
        """A block that repeats a literal was merged by a shared object: find it."""
        for blk in self.blocks:
            data = sorted(self.block_data(blk))
            keys = [(o[0], k) for o in data if (k := self.p.literal(o))]
            if len(keys) == len(set(keys)) or blk[1] - blk[0] < 50:
                continue

            def misplaced(o):
                """Objects of the section that o's users overtake."""
                lo, hi = min(self.private[o]), max(self.private[o])
                return sum(
                    q[0] == o[0]
                    and (q > o and max(self.private[q]) < hi or q < o and min(self.private[q]) > lo)
                    for q in data
                )

            return max(data, key=misplaced)
        return None

    def _blocks(self):
        n = len(self.p.funcs)
        cross = [0] * (n + 1)
        for fs in self.private.values():
            cross[min(fs) + 1] += 1
            cross[max(fs) + 1] -= 1
        run = 0
        for i in range(n + 1):
            run += cross[i]
            cross[i] = run
        ok = [c == 0 for c in cross]
        # The data order of each pool section must follow the text order.
        for sec in POOLS:
            hi, top = [-1] * (n + 1), -1
            lo, bot = [1 << 40] * (n + 2), 1 << 40
            per = defaultdict(list)
            for o, fs in self.private.items():
                if o[0] == sec:
                    for f in fs:
                        per[f].append(o[1])
            for i in range(n):
                hi[i] = top
                top = max([top, *per.get(i, ())])
            hi[n] = top
            for i in range(n - 1, -1, -1):
                bot = min([bot, *per.get(i, ())])
                lo[i] = bot
            for i in range(n):
                if hi[i] >= lo[i]:
                    ok[i] = False
        # Blocks of functions tied by pool data, and the free positions between.
        users = set().union(*self.private.values())
        self.blocks, start, last = [], None, None
        for i in range(n):
            if ok[i] and start is not None and last is not None:
                self.blocks.append((start, last))
                start = last = None
            if i in users:
                if start is None:
                    start = i
                last = i
        if start is not None:
            self.blocks.append((start, last))
        # A static initialiser closes the file before it, unless that file has
        # one already; then a file without pool data lies in between.
        for f in sorted(self.p.ctors):
            k = bisect.bisect_right([b[0] for b in self.blocks], f) - 1
            if k < 0 or self.blocks[k][1] >= f:
                continue
            if any(g in self.p.ctors for g in range(self.blocks[k][1], f)):
                self.blocks.insert(k + 1, (f, f))
            else:
                self.blocks[k] = (self.blocks[k][0], f)

    def block_data(self, blk):
        out = set()
        for f in range(blk[0], blk[1] + 1):
            out |= {o for o in self.p.frefs.get(f, ()) if o in self.private}
        return out

    def _join_misaligned(self):
        """A file's pool starts on 8 bytes.  If the right block's first constant
        directly follows the left block's last one at 4 mod 8, it is one pool."""
        out, data = [], []
        for blk in self.blocks:
            cur = self.block_data(blk)
            if out:
                l = [o for o in data[-1] if o[0] == ".sdata2"]
                r = [o for o in cur if o[0] == ".sdata2"]
                if l and r and min(r)[1] == max(l)[1] + 1 and self.p.addr(min(r)) % 8 == 4:
                    out[-1] = (out[-1][0], blk[1])
                    data[-1] |= cur
                    continue
            out.append(blk)
            data.append(cur)
        self.blocks = out

    def run(self):
        self._join_misaligned()
        self.pools = [self.block_data(b) for b in self.blocks]
        self.lits = [
            {k: o for o in d if (k := self.p.literal(o))} for d in self.pools
        ]
        self.str_pools = [{o for o in d if self.p.is_string_pool(o)} for d in self.pools]
        self.strs = [set().union(*(self.p.strings(o) for o in d)) for d in self.pools]
        result = []
        for k in range(len(self.blocks) - 1):
            result.append(self._gap(k))
        self._transitive(result)
        self.gaps = result
        for r in result:
            self._place(r)
        return result

    def _padding(self, left, right):
        """Alignment padding at the end of the left pool."""
        out = []
        for sec in POOLS:
            l = [o for o in left if o[0] == sec]
            r = [o for o in right if o[0] == sec]
            if not l or not r:
                continue
            o, first = max(l), min(r)
            addr, size, _ = self.p.objs[sec][o[1]]
            nxt = self.p.objs[sec][first[1]][0]
            if first[1] != o[1] + 1 or nxt % 8:
                continue
            ops = self.p.ops[o]
            used = 4 if ops and ops <= {48, 49} else size if size % 8 else None
            next_double = self.p.ops[first] <= {50, 51}
            tail = self.p.dol.read(addr + (used or 0), nxt - addr - (used or 0))
            if used and tail and not any(tail) and not next_double:
                # A 4-aligned successor would have followed without a hole.
                lit = self.p.literal(first)
                if lit and lit[0] == "f":
                    out.append(f"pad: {sec} ends at 0x{addr + used:08X}, next pool at 0x{nxt:08X}")
        return out

    def _gap(self, k):
        p = self.p
        why = []
        same = set(self.lits[k]) & set(self.lits[k + 1])
        for key in sorted(same)[:3]:
            a, b = self.lits[k][key], self.lits[k + 1][key]
            if a != b:
                v = struct.unpack(">f" if key[0] == "f" else ">d", key[1])[0]
                why.append(f"dup: {v:g} at 0x{p.objs[a[0]][a[1]][0]:08X} and 0x{p.objs[b[0]][b[1]][0]:08X}")
        both = self.strs[k] & self.strs[k + 1]
        if both:
            why.append("str: repeated " + ", ".join(repr(s.decode("latin1")) for s in sorted(both)[:3]))
        if self.str_pools[k]:
            pool = max(self.str_pools[k])
            after = [o for o in self.pools[k + 1] if o > pool and o[0] == ".rodata"]
            if after and pool == max(o for o in self.pools[k] if o[0] == ".rodata"):
                kind = "pools: both sides have a string pool" if self.str_pools[k + 1] else "pool-end: right side uses .rodata"
                why.append(f"{kind} after the left pool 0x{p.addr(pool):08X}")
        why += self._padding(self.pools[k], self.pools[k + 1])
        l, r = self.blocks[k][1], self.blocks[k + 1][0]
        # l is the last proven left function, r the first proven right one.
        init = [f for f in range(l, r) if f in p.ctors]
        if init:
            why.append(f"sinit: 0x{p.funcs[init[-1]][0]:08X} closes the left file")
        return {"k": k, "l": l, "r": r, "why": why, "init": init}

    def _transitive(self, result):
        """A repeat across several gaps proves a boundary in one of them."""
        for r in result:
            r["hidden"] = False
        latest = {}
        for k, lits in enumerate(self.lits):
            for key in lits:
                j = latest.get(key)
                if j is not None and not any(result[x]["why"] for x in range(j, k)):
                    for x in range(j, k):
                        result[x]["hidden"] = True
                latest[key] = k

    # -- position -----------------------------------------------------------
    def _place(self, r):
        p = self.p
        lblk, rblk = self.blocks[r["k"]], self.blocks[r["k"] + 1]
        l, rr = r["l"], r["r"]
        first = max((x["r"] for x in self.gaps[: r["k"]] if x["why"]), default=0)
        last = next((x["l"] for x in self.gaps[r["k"] + 1 :] if x["why"]), len(p.funcs))
        self._edges = first, l, rr, last
        gap = list(range(l + 1, rr))
        side = {f: "L" for f in range(lblk[0], lblk[1] + 1)}
        side |= {f: "R" for f in range(rblk[0], rblk[1] + 1)}
        reason = {}
        if r["init"]:
            for f in range(l + 1, r["init"][-1] + 1):
                side[f], reason[f] = "L", "at or before the static initialiser"

        # .rodata extent of each side: (first, last, last is the closing string pool)
        self._cut = []
        for k in (r["k"], r["k"] + 1):
            ro = sorted(o for o in self.pools[k] if o[0] == ".rodata")
            self._cut.append(ro and (p.addr(ro[0]), p.addr(ro[-1]), ro[-1] in self.str_pools[k]))

        def vote(funcs):
            s = {side[f] for f in funcs if f in side}
            return s.pop() if len(s) == 1 else None

        def fill():
            # Order: everything before an L is L, everything after an R is R.
            ls = [f for f in gap if side.get(f) == "L"]
            rs = [f for f in gap if side.get(f) == "R"]
            if ls and rs and max(ls) > min(rs):
                return False
            for f in gap:
                if ls and f < max(ls) and f not in side:
                    side[f], reason[f] = "L", "before a function placed left"
                if rs and f > min(rs) and f not in side:
                    side[f], reason[f] = "R", "after a function placed right"
            return True

        ok = fill()
        changed = True
        while changed and ok:
            changed = False
            for f in gap:
                if f in side:
                    continue
                s, w = self._hard(f, side, vote, lblk, rblk)
                if s:
                    side[f], reason[f] = s, w
                    changed = True
            ok = fill()
        # Placed without soft evidence: left functions end at hl, right start at hr.
        r["hl"] = max([f for f in gap if side.get(f) == "L"], default=l) + 1
        r["hr"] = min([f for f in gap if side.get(f) == "R"], default=rr)
        soft = False
        while ok and any(f not in side for f in gap):
            # Work inwards from both ends so that soft evidence stays monotone.
            und = [f for f in gap if f not in side]
            done = False
            for f in (und[0], und[-1]):
                around = p.callers.get(f, set()) | p.callees.get(f, set())
                near = {side[g] for g in around if g in side}
                c = {side[g] for g in p.callers.get(f, ()) if g in side}
                outside = [g for g in p.callers.get(f, ()) if g not in side and g not in gap]
                if len(near) == 1 and c and not outside:
                    side[f], reason[f] = c.pop(), "only called from this side"
                    soft = done = True
                    break
            if not done:
                break
            ok = fill()
        r["reason"] = reason
        und = [f for f in gap if f not in side]
        lefts = [f for f in gap if side.get(f) == "L"]
        r["lo"] = (max(lefts) if lefts else l) + 1
        r["hi"] = r["lo"] + len(und)
        r["conflict"] = not ok
        if not r["why"]:
            r["level"] = "none"
        elif not ok or und:
            r["level"] = "low"
        else:
            r["level"] = "medium" if soft else "high"

    def _hard(self, f, side, vote, lblk, rblk):
        p = self.p
        name = p.funcs[f][2]
        # this-adjusting thunk: addi r3,r3,-n ; b target
        a, size, _ = p.funcs[f]
        if size == 8 and p.dol.u32(a) >> 16 == 0x3863 and p.dol.u32(a + 4) >> 26 == 18:
            s = vote(p.callees.get(f, ()))
            if s:
                return s, "this-adjusting thunk of a function on this side"
        votes = {}
        c = p.method_of.get(f)
        if c:
            s = self._class_side(c, side, exclude=f)
            if s:
                votes[s] = f"virtual method of {c['name']}"
        for o in p.vtable_users.get(f, ()):
            s = self._class_side(p.vtables[o], side)
            if s:
                votes.setdefault(s, f"installs the vtable of {p.vtables[o]['name']}")
        for o in p.frefs.get(f, ()):
            if o[0] not in STATE or o in p.vtables:
                continue
            fs = p.uses[o]
            if min(fs) < lblk[0] or max(fs) > rblk[1]:
                continue  # also used elsewhere: shared state
            s = vote(fs)
            if s:
                votes.setdefault(s, f"uses {o[0]} 0x{p.objs[o[0]][o[1]][0]:08X} private to this side")
        for o in p.frefs.get(f, ()):
            if o[0] in STATE and p.uses[o] == {f} and o not in p.vtables:
                for s in self._state_order(o, side, lblk, rblk):
                    votes.setdefault(s, f"uses {o[0]} 0x{p.addr(o):08X}, which lies among this side's data")
        # Function pointer in a table that only one side uses.
        for o in p.data_refs.get(f, ()):
            if o in p.vtables:
                continue
            fs = p.uses.get(o, ())
            if fs and lblk[0] <= min(fs) and max(fs) <= rblk[1]:
                s = vote(fs)
                if s:
                    votes.setdefault(s, f"listed in table 0x{p.objs[o[0]][o[1]][0]:08X} of this side")
        if len(votes) == 1:
            return next(iter(votes.items()))
        return None, None

    def _state_order(self, o, side, lblk, rblk):
        """Side by address, from state objects private to exactly one block."""
        p = self.p
        for d, s, blk in ((-1, "R", rblk), (1, "L", lblk)):
            i = o[1] + d
            while 0 <= i < len(p.objs[o[0]]) and not p.uses.get((o[0], i)):
                i += d
            fs = p.uses.get((o[0], i))
            # Only the nearest used object counts: a lone object further away may
            # be another file's data.
            if fs and blk[0] <= min(fs) and max(fs) <= blk[1]:
                yield s
                return

    def _class_side(self, c, side, exclude=None):
        """Side holding a class: all its own placed methods must agree."""
        # The type name sits in the file's .rodata, before its string pool.
        lro, rro = self._cut
        if lro and rro:
            if c["name_addr"] < lro[1] and c["name_addr"] > lro[0]:
                return "L"
            if rro[0] < c["name_addr"] < rro[1] or lro[2] and lro[1] < c["name_addr"] < rro[1]:
                return "R"
        own = [f for f in c["own"] if f != exclude]
        # Neighbouring blocks that may be the same file count too.  Methods farther
        # away do not: weak inline virtuals land in whichever file used them first.
        first, l, r, last = self._edges
        s = {"L" if first <= f <= l else "R" if r <= f <= last else side.get(f) for f in own}
        s.discard(None)
        return s.pop() if len(s) == 1 else None


class Files:
    """Stretches of text between proven boundaries, with their data ranges."""

    SECTIONS = (".rodata", ".data", ".bss", ".sdata", ".sbss", ".sdata2")

    def __init__(self, an: Analysis, res):
        self.p = p = an.p
        self.blocks = an.blocks
        self.files = []
        start, level = 0, "high"
        for r in [r for r in res if r["why"]] + [None]:
            if r and p.funcs[r["r"]][0] >= LIBRARY_START:
                r = None
            end = r["hl"] if r else bisect.bisect_left(p.faddr, LIBRARY_START)
            inner = [x for x in res if not x["why"] and start <= x["l"] and x["r"] <= end]
            self.files.append(
                {
                    "funcs": (start, end),
                    "levels": (level, r["level"] if r else "low"),
                    # Gaps inside where a further boundary is possible / certain.
                    "open": len(inner),
                    "hidden": any(x["hidden"] for x in inner),
                    "sections": {},
                }
            )
            if not r:
                break
            start, level = r["hr"], r["level"]
        self.region = {}
        for k, f in enumerate(self.files):
            for i in range(*f["funcs"]):
                self.region[i] = k
        self._classes()
        self._data()

    def _classes(self):
        p = self.p
        for f in self.files:
            f["classes"] = []
        for o, c in p.vtables.items():
            ks = [self.region.get(m) for m in c["own"]]
            ks = [k for k in ks if k is not None]
            if ks:
                k = max(set(ks), key=ks.count)
                if ks.count(k) * 2 > len(ks):
                    c["file"] = k
                    self.files[k]["classes"].append((min(m for m in c["own"] if self.region.get(m) == k), p.addr(o), c["name"]))
        for f in self.files:
            f["classes"].sort()
            # One file emits vtables in reverse class order.  A class entirely
            # outside the functions tied by pool data that breaks this order may
            # be a small file of its own, without pool data to show it.
            f["suspects"] = []
            blocks = [b for b in self.blocks if f["funcs"][0] <= b[0] < f["funcs"][1]]
            if not blocks:
                continue
            lo, hi = blocks[0][0], blocks[-1][1]
            where = defaultdict(list)
            for i in range(*f["funcs"]):
                part = "head" if i < lo else "tail" if i > hi else "body"
                c = p.method_of.get(i)
                for c in ([c] if c else []) + [p.vtables[o] for o in p.vtable_users.get(i, ())]:
                    if c.get("file") == self.files.index(f):
                        where[c["vtable"], c["name"]].append(part)
            body = [v for (v, _), ps in where.items() if ps.count("body") * 2 >= len(ps)]
            for (v, n), ps in sorted(where.items()):
                if body and ps.count("body") * 2 < len(ps):
                    if ps.count("tail") and v > max(body) or ps.count("head") and v < min(body):
                        f["suspects"].append(n)

    def _data(self):
        p = self.p
        owner = {}
        for sec in self.SECTIONS:
            for i in range(len(p.objs[sec])):
                o = (sec, i)
                ks = {self.region.get(f) for f in p.uses.get(o, ())}
                c = p.vtables.get(o)
                if c and "file" in c:
                    owner[o] = c["file"]
                elif self._vtable_like(o):
                    continue  # weak vtables are used far from where they live
                elif len(ks) == 1 and None not in ks and not c:
                    owner[o] = ks.pop()
        self.owner = owner
        # .rodata goes first: type names lie inside a file's range, and they in
        # turn place the typeinfo (name, bases) and base list objects in .data.
        for c in p.vtables.values():
            name = p.obj_at(c["name_addr"])
            if "file" in c and name and not p.uses.get(name):
                owner.setdefault(name, c["file"])
        self._ranges(".rodata")
        for i, (a, size, _) in enumerate(p.objs[".data"]):
            if size != 8:
                continue
            name = p.obj_at(p.dol.u32(a))
            bases = p.obj_at(p.dol.u32(a + 4))
            if name and name[0] == ".rodata" and name in owner and re.match(rb"[\w:]+[<\w]*", p.dol.read(p.addr(name), 40)):
                owner[(".data", i)] = owner[name]
                if bases and bases[0] == ".data":
                    owner[bases] = owner[name]
        # Things only reachable through data of one file: typeinfo, names, tables.
        for _ in range(6):
            for sec in self.SECTIONS:
                for i in range(len(p.objs[sec])):
                    o = (sec, i)
                    if o in owner or p.uses.get(o) or o in p.vtables:
                        continue
                    ks = {owner.get(d) for d in p.data_refs.get(o, ())}
                    if len(ks) == 1 and None not in ks:
                        owner[o] = ks.pop()
        for sec in self.SECTIONS[1:]:
            self._ranges(sec)
        inits = {}
        for a in range(*CTORS, 4):
            f = p.func_at(p.dol.u32(a))
            if f in self.region:
                inits.setdefault(self.region[f], []).append(a)
        for k, lst in inits.items():
            self.files[k]["sections"][".ctors"] = (min(lst), max(lst) + 4)

    def _vtable_like(self, o):
        a, size, _ = self.p.objs[o[0]][o[1]]
        if o[0] != ".data" or size < 12 or self.p.dol.u32(a + 4):
            return False
        t = self.p.dol.u32(a)
        n = self.p.obj_at(t) if t else None
        return bool(n and n[0] == ".data" and self.p.objs[".data"][n[1]][1] == 8)

    def _ranges(self, sec):
        p, owner = self.p, self.owner
        objs = p.objs[sec]
        seq = [(i, owner[(sec, i)]) for i in range(len(objs)) if (sec, i) in owner]
        # Longest non-decreasing run of owners; the rest is misattributed.
        tails, links = [], []
        for n, (_, k) in enumerate(seq):
            j = bisect.bisect_right([seq[t][1] for t in tails], k)
            links.append(tails[j - 1] if j else None)
            tails[j : j + 1] = [n]
        keep, n = [], tails[-1] if tails else None
        while n is not None:
            keep.append(n)
            n = links[n]
        kept = {seq[n][0]: seq[n][1] for n in keep}
        spans = {}
        for i, k in kept.items():
            a, b = spans.get(k, (i, i))
            spans[k] = (min(a, i), max(b, i))
        order = sorted(spans.items(), key=lambda kv: kv[1])
        edges = []
        for n, (k, (a, b)) in enumerate(order):
            # Whatever follows a string pool belongs to the next file.
            if n and sec == ".rodata":
                prev, (_, q) = order[n - 1]
                if p.is_string_pool((sec, q)) and k == prev + 1:
                    a = q + 1
            edges.append((k, a, b))
        for n, (k, a, b) in enumerate(edges):
            for i in range(a, b + 1):
                owner[(sec, i)] = k
            # Both ends must touch attributed data, or the edge is unknown.
            if n == 0 or n + 1 == len(edges) or edges[n - 1][2] + 1 != a or edges[n + 1][1] != b + 1:
                self.files[k].setdefault("partial", {})[sec] = (objs[a][0], objs[b][0] + objs[b][1])
                continue
            start, end = objs[a][0], objs[b + 1][0]
            if start % 8 == 0 and end % 8 == 0:
                self.files[k]["sections"][sec] = (start, end)


def fmt(p, r):
    a = p.funcs[r["lo"]][0]
    if r["level"] == "low" or r["lo"] != r["hi"]:
        return f"0x{a:08X}..0x{p.funcs[r['hi']][0]:08X}"
    return f"0x{a:08X}"


def selftest(an):
    """Where two blocks touch, the boundary is exact.  Hide the functions next to
    it one at a time and see where the placement rules would have put them."""
    p, score = an.p, defaultdict(lambda: [0, 0])
    for k in range(len(an.blocks) - 1):
        l, r = an.blocks[k][1], an.blocks[k + 1][0]
        g = an._gap(k)
        if r != l + 1 or not g["why"] or p.funcs[r][0] >= LIBRARY_START:
            continue
        for f, true in ((l, "L"), (r, "R")):
            blocks = list(an.blocks)
            a, b = blocks[k], blocks[k + 1]
            if (a if true == "L" else b)[0] == (a if true == "L" else b)[1]:
                continue
            an.blocks[k] = (a[0], a[1] - (true == "L"))
            an.blocks[k + 1] = (b[0] + (true == "R"), b[1])
            t = {"k": k, "l": an.blocks[k][1], "r": an.blocks[k + 1][0], "why": ["x"], "init": []}
            an._place(t)
            an.blocks[:] = blocks
            got = "L" if t["lo"] > f else "R" if t["hi"] <= f else None
            kind = t["level"] if got else "undecided"
            score[kind][0] += 1
            score[kind][1] += got == true
            if got and got != true:
                print(f"  WRONG {t['level']} 0x{p.funcs[f][0]:08X} is {true}: {t['reason'].get(f)}")
    for kind, (n, ok) in sorted(score.items()):
        print(f"  {kind:10} {n:4} functions, {ok:4} placed correctly")


def validate(p, res):
    starts = {}
    for name, secs in p.splits.items():
        if ".text" in secs:
            starts[secs[".text"][0]] = name
    total = {}
    for group, runs in KNOWN.items():
        print(f"== {group}")
        tally = defaultdict(lambda: [0, 0])
        truth_n = 0
        found = defaultdict(int)
        for label, a, b in runs:
            truth = {s for s in starts if a < s < b}
            truth_n += len(truth)
            hit = {}
            for r in res:
                x, y = p.funcs[r["lo"]][0], p.funcs[r["hi"]][0]
                if not (a < x and y < b):
                    continue
                t = tally[r["level"]]
                good = [s for s in truth if x <= s <= y]
                t[0] += 1
                t[1] += bool(good)
                for s in good:
                    hit[s] = r["level"]
                    found[r["level"]] += 1
                if r["level"] != "none" and not good:
                    near = min(truth, key=lambda s: abs(s - x), default=0)
                    print(f"  WRONG {label} {r['level']} {fmt(p, r)} (nearest real 0x{near:08X} {starts.get(near)}) {r['why']}")
            for s in sorted(truth):
                if hit.get(s) not in ("high", "medium"):
                    print(f"  missed {label} 0x{s:08X} {starts[s]} [{hit.get(s, 'inside a block')}]")
        for lvl in ("high", "medium", "low", "none"):
            n, g = tally[lvl]
            print(f"  {lvl:7} proposed {n:4}  correct {g:4}  precision {100 * g / max(n, 1):5.1f}%  recall {100 * found[lvl] / max(truth_n, 1):5.1f}% of {truth_n}")
        total[group] = tally


def validate_data(p, fs):
    """Compare data ranges with files whose ranges were proven by hand."""
    known = {}
    for name, secs in p.splits.items():
        if ".text" in secs and len(secs) > 1:
            known[secs[".text"]] = (name, secs)
    tally = defaultdict(lambda: [0, 0, 0])
    for f in fs.files:
        a, b = f["funcs"]
        got = known.get((p.funcs[a][0], p.funcs[b][0]))
        if not got:
            continue
        name, secs = got
        for sec in (*fs.SECTIONS, ".ctors"):
            mine = f["sections"].get(sec)
            real = secs.get(sec)
            t = tally[sec]
            if mine:
                t[0] += 1
                t[1] += real == tuple(mine[:2])
                if real != tuple(mine[:2]):
                    print(f"  differs {name} {sec}: 0x{mine[0]:08X}-0x{mine[1]:08X} vs " + (f"0x{real[0]:08X}-0x{real[1]:08X}" if real else "none"))
            t[2] += bool(real)
    for sec, (n, ok, real) in tally.items():
        print(f"  {sec:8} proposed {n:3}  equal {ok:3}  recorded by hand {real:3}")


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("--range", nargs=2, type=lambda x: int(x, 16))
    ap.add_argument("--level", choices=("high", "medium", "low"), default="low")
    ap.add_argument("--all", action="store_true", help="also list gaps without positive evidence")
    ap.add_argument("--json", type=Path)
    ap.add_argument("--validate", action="store_true")
    ap.add_argument("--files", type=Path, metavar="OUT", help="write files with data ranges as JSON; with --validate, check them")
    ap.add_argument("--outliers", action="store_true")
    args = ap.parse_args()
    p = Program()
    an = Analysis(p)
    res = an.run()
    if args.files:
        fs = Files(an, res)
        if args.validate:
            validate_data(p, fs)
        for f in fs.files:
            a, b = f["funcs"]
            f["text"] = (p.funcs[a][0], p.funcs[b][0])
            f["count"] = b - a
        args.files.write_text(json.dumps(fs.files, indent=1))
        return
    if args.outliers:
        for o in an.outliers:
            a, _, n = p.objs[o[0]][o[1]]
            fs = p.uses[o]
            print(f"{o[0]} 0x{a:08X} {n}: {len(fs)} users, 0x{p.funcs[min(fs)][0]:08X}-0x{p.funcs[max(fs)][0]:08X}")
        return
    if args.validate:
        validate(p, res)
        print("== self-test of the placement rules on exact game-code boundaries")
        selftest(an)
        return
    rank = {"high": 0, "medium": 1, "low": 2, "none": 3}
    limit = 3 if args.all else rank[args.level]
    out = []
    for r in res:
        a, b = p.funcs[r["lo"]][0], p.funcs[r["hi"]][0]
        if rank[r["level"]] > limit or (args.range and not (args.range[0] <= a <= args.range[1])):
            continue
        why = list(r["why"])
        why += [f"0x{p.funcs[f][0]:08X} {'left' if f < r['lo'] else 'right'}: {w}" for f, w in sorted(r["reason"].items()) if f in (r["lo"] - 1, r["hi"])]
        if r["hidden"]:
            why.append("one of N: a boundary exists in this or a neighbouring gap")
        out.append({"level": r["level"], "start": a, "end": b, "gap": [p.funcs[r["l"]][0], p.funcs[r["r"]][0]], "why": why})
        print(f"{r['level']:7} {fmt(p, r):24} {'; '.join(why)}")
    if args.json:
        args.json.write_text(json.dumps(out, indent=1))


if __name__ == "__main__":
    main()
