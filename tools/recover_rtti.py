#!/usr/bin/env python3
"""
Recover class vtables + typeinfo + virtual method addresses from a DOL.

Format (verified against LastWorld_tools.rso, same compiler + symbol table):

    vtable:
        +0x00  typeinfo ptr          (-> {name@+0, base_typeinfo@+4})
        +0x04  offset to top (0/-1/small)
        +0x08  virtual methods (code ptrs, declaration order)

Output: build/SLSEXJ/rtti.json
"""
import json
import re
import struct
from pathlib import Path

DOL_PATH = Path("orig/SLSEXJ/sys/main.dol")
OUT_PATH = Path("build/SLSEXJ/rtti.json")

CODE_LO, CODE_HI = 0x80004000, 0x8072D2A0  # .text range
DATA_LO = 0x8072D2A0


def parse_dol(data: bytes):
    h = data[:0x100]
    toff = struct.unpack(">7I", h[0x00:0x1C])
    doff = struct.unpack(">11I", h[0x1C:0x48])
    taddr = struct.unpack(">7I", h[0x48:0x64])
    daddr = struct.unpack(">11I", h[0x64:0x90])
    tsz = struct.unpack(">7I", h[0x90:0xAC])
    dsz = struct.unpack(">11I", h[0xAC:0xD8])
    secs = []
    for off, addr, size in zip(toff, taddr, tsz):
        if off:
            secs.append((off, addr, size))
    for off, addr, size in zip(doff, daddr, dsz):
        if off:
            secs.append((off, addr, size))
    secs.sort(key=lambda s: s[0])
    return secs


class Dol:
    def __init__(self, data: bytes):
        self.data = data
        self.secs = parse_dol(data)

    def v2f(self, vaddr: int):
        for off, addr, size in self.secs:
            if addr <= vaddr < addr + size:
                return off + (vaddr - addr)
        return None

    def f2v(self, foff: int):
        for off, addr, size in self.secs:
            if off <= foff < off + size:
                return addr + (foff - off)
        return None

    def u32(self, vaddr: int):
        f = self.v2f(vaddr)
        if f is None or f + 4 > len(self.data):
            return None
        return struct.unpack(">I", self.data[f:f + 4])[0]

    def cstr(self, vaddr: int, maxlen=200):
        f = self.v2f(vaddr)
        if f is None:
            return None
        end = self.data.find(b"\x00", f, f + maxlen)
        if end < 0:
            return None
        try:
            return self.data[f:end].decode("latin1")
        except Exception:
            return None

    def is_code(self, vaddr: int) -> bool:
        return vaddr is not None and CODE_LO <= vaddr < CODE_HI

    def in_data(self, vaddr: int) -> bool:
        return vaddr is not None and DATA_LO <= vaddr < 0x80890000

    def data_sections(self):
        return [s for s in self.secs if s[1] >= DATA_LO]


NAME_RE = re.compile(r"^[A-Za-z_][A-Za-z0-9_]*"
                     r"(?:::[A-Za-z_][A-Za-z0-9_]*)+"
                     r"(?:<[^<>]*>)?$")


NAME_OK = re.compile(r"^[A-Za-z_][A-Za-z0-9_]*"
                      r"(?:::[A-Za-z_][A-Za-z0-9_]*)*(?:<[^<>]*>)?$")


def is_name_str(s):
    return bool(s) and len(s) <= 100 and NAME_OK.match(s)


def main():
    data = DOL_PATH.read_bytes()
    dol = Dol(data)

    vtables = []  # dicts
    seen_vtables = set()

    for off, addr, size in dol.secs:
        if addr < DATA_LO:
            continue
        f = off
        end = off + size
        while f <= end - 8:
            w = struct.unpack(">I", data[f:f + 4])[0]
            if not dol.is_code(w):
                f += 4
                continue
            # run of code pointers
            j = 1
            while f + j * 4 + 4 <= end and dol.is_code(
                    struct.unpack(">I", data[f + j * 4:f + j * 4 + 4])[0]):
                j += 1
            if j < 2:
                f += 4
                continue
            vaddr = dol.f2v(f)
            # candidate vtable starts: {ti, off} at -8, or {ti} at -4
            ti, offslot = None, None
            if f >= 8:
                w8 = struct.unpack(">I", data[f - 8:f - 4])[0]
                w4 = struct.unpack(">I", data[f - 4:f])[0]
                if dol.in_data(w8) and (w4 in (0, 0xFFFFFFFF) or w4 < 0x1000):
                    ti, offslot = w8, w4
            if ti is None and f >= 4:
                w4 = struct.unpack(">I", data[f - 4:f])[0]
                if dol.in_data(w4):
                    ti, offslot = w4, None
            if ti is None or vaddr in seen_vtables:
                f += 4
                continue
            seen_vtables.add(vaddr)
            methods = []
            for k in range(j):
                methods.append(struct.unpack(">I", data[f + k * 4:f + k * 4 + 4])[0])
            # typeinfo: name @ *(ti+0); base class info @ ti+4
            name = None
            base = None
            if ti is not None:
                np = dol.u32(ti)
                name = dol.cstr(np) if np is not None else None
                # base: either a typeinfo ptr directly, or a small list/array
                # of typeinfo ptrs (possibly {ti, offset} pairs)
                bl = dol.u32(ti + 4)
                if bl and dol.in_data(bl):
                    if is_name_str(dol.cstr(bl)):
                        base = bl  # direct typeinfo (name at bl)
                    else:
                        b0 = dol.u32(bl)
                        if b0 and dol.in_data(b0):
                            if is_name_str(dol.cstr(b0)):
                                base = b0  # list of typeinfo ptrs
                            else:
                                b1 = dol.u32(b0)
                                if b1 and dol.in_data(b1) and is_name_str(dol.cstr(b1)):
                                    base = b0  # {ti, offset} pair
            vtables.append({
                "vtable": vaddr,
                "typeinfo": ti,
                "offset_slot": offslot,
                "name": name if name else None,
                "base_typeinfo": base,
                "virtual_count": j,
                "vtable_methods": methods,
            })
            f += j * 4

    # resolve base names: typeinfo -> its own name, then base_ti -> name
    ti_name = {}
    for v in vtables:
        if v["typeinfo"] and v["name"]:
            ti_name[v["typeinfo"]] = v["name"]
    # supplement: typeinfos without vtables (abstract bases) — any data
    # location whose content is a pointer to a class-name string
    for off, addr, size in dol.data_sections():
        for f in range(off, off + size - 3, 4):
            v = struct.unpack(">I", data[f:f + 4])[0]
            if not (0x80700000 <= v < 0x80800000):
                continue
            s = dol.cstr(v)
            if not is_name_str(s):
                continue
            loc = dol.f2v(f)
            if loc is not None and loc not in ti_name:
                ti_name[loc] = s
    for v in vtables:
        b = v["base_typeinfo"]
        if b and b in ti_name:
            v["base_name"] = ti_name[b]

    # sort: named first, then by vtable address
    vtables.sort(key=lambda v: (v["name"] is None, v["vtable"]))

    OUT_PATH.parent.mkdir(parents=True, exist_ok=True)
    OUT_PATH.write_text(json.dumps({"classes": vtables}, indent=1))
    named = sum(1 for v in vtables if v["name"])
    n_methods = sum(v["virtual_count"] for v in vtables)
    print(f"vtables: {len(vtables)} ({n_methods} methods), named: {named}")
    for v in vtables[:25]:
        base = f" : {v['base_name']}" if v.get("base_name") else ""
        print(f"  {v['name'] or '???'}{base}  @{v['vtable']:#x} ({v['virtual_count']}v)")
    print(f"wrote {OUT_PATH}")


if __name__ == "__main__":
    main()
