# The Last Story (Wii) Decompilation

A work-in-progress decompilation of **The Last Story** (Nintendo Wii).

- **Game ID:** `SLSEXJ` (NTSC-U, North America)
- **Publisher:** Xseed Games
- **Release:** 2012-08-14
- **Build system:** [decomp-toolkit](https://github.com/encounter/decomp-toolkit) (dtk) + Ninja
- **Status:** All of the code has C/C++ source and nearly all functions match. Run `python3 configure.py progress` after a build for current numbers.

## Layout

- `orig/SLSEXJ/sys/main.dol` — Original DOL (gitignored; supply it from your own copy of the game)
- `config/SLSEXJ/` — Project configuration: `config.yml`, `symbols.txt`, `splits.txt`, `build.sha1`
- `src/`, `include/` — Decompiled C/C++ sources of the game, its engine, the network libraries and the nw4r sound files that the game builds itself
- `libs/` — Decompiled sources and headers of the other libraries: RVL SDK, nw4r, nw4hbm (the copy of nw4r in the HOME Menu), the Metrowerks libraries, Boost, GameSpy
- `tools/` — Build scripts and helpers, listed in [docs/scaffold.md](docs/scaffold.md)
- `build/` — Generated artifacts (gitignored)

## Getting started

Install Python and ninja first, see [Dependencies](docs/dependencies.md). On Windows the command is `python`, not `python3`.

Copy `main.dol` from your own disc to `orig/SLSEXJ/sys/main.dol` first. The build
cannot split or verify anything without it. Its SHA-1 must match
`config/SLSEXJ/build.sha1`.

```sh
git config core.hooksPath .githooks   # enable the lint + build pre-commit gate
python3 configure.py   # generate build.ninja (downloads toolchain on first run)
ninja                  # analyze + build; verifies against build.sha1
python3 configure.py progress   # progress report
```

To work on a function that does not match yet: change its source in `src/` and compare it
with `objdiff`, or in the terminal with `python3 tools/match_tu.py atn/ParseTree`
(`--diff <symbol>` shows the instructions). Once every function in the object matches,
configure the object as `Matching` in `configure.py` and verify with `ninja`: the check of
the SHA-1 can still fail, because the order of the data and of the weak functions counts too.

Check the files that you changed in `src/` and `include/` with
`python3 tools/lint_decomp.py --strict <files>`. `python3 tools/clean_tier.py --check` does it
for all files with matched functions; the pre-commit hook runs both.

## Toolchain (determined by byte-level fingerprinting)

- **Linker:** `GC/2.7`. Reproduces the DOL byte-exactly with
  `Runtime/__init_cpp_exceptions.cpp` linked from source: it puts `.ctors$10`,
  `.dtors$10` and `.dtors$15` into `.ctors` and `.dtors`. `GC/1.3.2` puts them
  into `extab`; the linkers of `Wii/1.0` and `Wii/1.5` crash.
- **Compilers:** the game code and the libraries come from different compilers. Most libraries carry a version string
  that ends with the build of their compiler, `(0x4302_145)` for example. The game code has none: `Wii/1.5` is the
  version whose output matches it.

  | Code | `mw_version` |
  |---|---|
  | Game and `atn` engine, and the nw4r sound files that the game builds itself | `Wii/1.5` (4.3 build 188) |
  | RVL SDK, HOME Menu, nw4r | `Wii/1.0` (4.3 build 145) |
  | DWC, GameSpy, VF | `Wii/1.3` (4.3 build 172) |
  | RevoEX (NCD, NHTTP, NWC24, SO, SSL), NdevExi2A | `GC/3.0a5.2` |
  | Bluetooth stack (BTE) | `GC/3.0a3.4` |
  | Metrowerks C/C++ libraries and runtime | `Wii/1.1` |
  | MetroTRK | `Wii/1.0a` |

- A new file belongs in the group of its library in `configure.py`, which sets the compiler and the flags. The few files
  that need another version or flag have it in their own `Object(...)` line.

## Notes

- A custom linker script template (`config/SLSEXJ/ldscript.tpl`) is required:
  the original linker defined `__ArenaLo` equal to `_db_stack_addr` (0x8089B3B0)
  without the `+0x1f` rounding that decomp-toolkit's default template applies.
- The linker version and the compiler flags in `configure.py` and `mw_comment_version: 11`
  in `config/SLSEXJ/config.yml` produce a byte-exact DOL.

## Documentation

- [decomp-toolkit docs](https://github.com/encounter/decomp-toolkit)
- [Dependencies](docs/dependencies.md) · [symbols.txt](docs/symbols.md) · [splits.txt](docs/splits.md) · [Setup of a new dtk project](docs/getting_started.md)
- [Where the names come from](docs/recovered_symbols.md) · [History of the first files, and the tools](docs/scaffold.md)
- [Notes on the compiler and the linker](docs/compiler_notes.md)
- GC/Wii Decompilation Discord: https://discord.gg/hKx3FJJgrV (see `#dtk`)
- [objdiff](https://github.com/encounter/objdiff) for local diffing
- [decomp.me](https://decomp.me) for collaborative matching
