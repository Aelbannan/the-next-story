#!/usr/bin/env python3
"""Wrapper around mwldeppc.exe for links with many objects.

It was written because mwldeppc.exe failed once the response file exceeded ~500
.o files (under wibo it hung instead). When there are more than THRESHOLD
objects, this wrapper merges adjacent split objects that hold only .text using
powerpc-eabi-ld -r, strips the concatenated .comment/.note.split sections, and
runs `dtk elf fixup` so mwld receives clean Metrowerks metadata.

Nearly all objects are compiled from source now, and those are never merged. On
Windows, GC/2.7 links all 1110 objects without this wrapper to the same DOL; the
same under wibo is not tested.
"""

from __future__ import annotations

import struct
import subprocess
import sys
from pathlib import Path

ALLOWED_TEXT_ONLY = {
    "",
    ".text",
    ".rela.text",
    ".symtab",
    ".strtab",
    ".shstrtab",
    ".comment",
    ".note.split",
}
THRESHOLD = 450


def is_text_only(path: Path) -> bool:
    d = path.read_bytes()
    if len(d) < 52 or d[:4] != b"\x7fELF":
        return False
    e_shoff, _, _, _, _, e_shentsize, e_shnum, e_shstrndx = struct.unpack_from(">IIHHHHHH", d, 32)
    shstr_off = struct.unpack_from(">I", d, e_shoff + e_shstrndx * e_shentsize + 16)[0]
    for i in range(e_shnum):
        noff = shstr_off + struct.unpack_from(">I", d, e_shoff + i * e_shentsize)[0]
        end = d.find(b"\x00", noff)
        name = d[noff:end].decode("latin1")
        if name not in ALLOWED_TEXT_ONLY:
            return False
    return True


def text_align(path: Path) -> int:
    d = path.read_bytes()
    e_shoff, _, _, _, _, e_shentsize, e_shnum, _ = struct.unpack_from(">IIHHHHHH", d, 32)
    align = 1
    for i in range(e_shnum):
        sh = struct.unpack_from(">10I", d, e_shoff + i * e_shentsize)
        if sh[1] == 1 and sh[2] & 0x4:  # SHT_PROGBITS, SHF_EXECINSTR
            align = max(align, sh[8])
    return align


def main() -> int:
    # Expected invocation:
    #   mwld_wrap.py [<wibo|wine>] <mwld> <ld> <objcopy> <dtk> -- <mwld args...>
    sep = sys.argv.index("--")
    *mwld, ld, objcopy, dtk = sys.argv[1:sep]
    mwld_args = sys.argv[sep + 1 :]

    rsp_idx = next((i for i, a in enumerate(mwld_args) if a.startswith("@")), None)
    if rsp_idx is None:
        return subprocess.run([*mwld, *mwld_args]).returncode

    rsp_path = Path(mwld_args[rsp_idx][1:])
    objs = [l.strip() for l in rsp_path.read_text(encoding="utf-8").splitlines() if l.strip()]
    if len(objs) <= THRESHOLD:
        return subprocess.run([*mwld, *mwld_args]).returncode

    chunk_dir = rsp_path.parent / "mwld_chunks"
    chunk_dir.mkdir(parents=True, exist_ok=True)
    final_objs = []
    run = []
    cid = 0

    def flush() -> None:
        nonlocal run, cid
        if not run:
            return
        if len(run) == 1:
            final_objs.append(run[0])
        else:
            out_o = chunk_dir / f"t_{cid}.o"
            cid += 1
            subprocess.run([ld, "-r", "-o", str(out_o), *run], check=True)
            subprocess.run([objcopy, "-R", ".comment", "-R", ".note.split", str(out_o)], check=True)
            subprocess.run([dtk, "elf", "fixup", str(out_o), str(out_o)], check=True)
            final_objs.append(str(out_o))
        run = []

    run_align = 0
    for o in objs:
        # Only the split objects of the original are merged. Compiled objects must
        # stay apart, or mwld cannot strip their unused functions.
        if "obj" in Path(o).parts and is_text_only(Path(o)):
            # `ld -r` lays out members relative to the start of the merged
            # section, so that start must be at least as aligned as every member.
            align = text_align(Path(o))
            if run and align > run_align:
                flush()
            if not run:
                run_align = align
            run.append(o)
        else:
            flush()
            final_objs.append(o)
    flush()

    merged_rsp = chunk_dir / (rsp_path.name + ".merged")
    merged_rsp.write_text("\n".join(final_objs) + "\n", encoding="utf-8")
    new_args = list(mwld_args)
    new_args[rsp_idx] = f"@{merged_rsp}"
    return subprocess.run([*mwld, *new_args]).returncode


if __name__ == "__main__":
    raise SystemExit(main())
