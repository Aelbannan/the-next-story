# Scaffold files & naming pipeline

This is how the project got its first class names, files and stubs. **It is history, not a step of the build**: the
sources, `configure.py` and `config/SLSEXJ/splits.txt` have been edited by hand since. The scripts that did it are
deleted, because their work is done and some of them would overwrite the edits; they are in the history of the repository.

## Current state

- `config/SLSEXJ/splits.txt` names a file for all of the code and data; dtk generates no unit itself any more.
- The generated `auto_*.cpp` and `auto_*.h` files are deleted, and so is the list of `auto_*` units at the end of
  `configure.py`. Nothing needs them.
- Game code is built with `Wii/1.5`, the libraries with the compilers that their version strings name. See the groups
  in `configure.py`.
- Run `python configure.py progress` after a build for the current numbers. The build is byte-exact (`build.sha1`).

## The tools

| Tool | What it does |
|---|---|
| `tools/match_tu.py` | compiles one file and compares its functions |
| `tools/lint_decomp.py`, `tools/clean_tier.py` | check the style of the source; the pre-commit hook runs both |
| `tools/recover_rtti.py` | vtables, type names and virtual methods from the DOL -> `build/SLSEXJ/rtti.json` |
| `tools/find_splits.py` | borders between the original files, from the constants, strings and static initialisers. Only reads, apart from the files that `--json` and `--files` name; needs a build and `recover_rtti.py` |

The build itself uses `project.py`, `ninja_syntax.py`, `download_tool.py`, `transform_dep.py`, `decompctx.py`,
`changes_fmt.py` and `mwld_wrap.py`.

## Adding or changing a file

1. Give the file its ranges in `config/SLSEXJ/splits.txt` (see [splits.txt](splits.md)).
2. Add an `Object(NonMatching, ...)` line to the right group in `configure.py`.
3. Compare the functions with objdiff or `tools/match_tu.py`. When the whole object matches, change the line to `Object(Matching, ...)` and
   check the SHA-1 with `ninja`.
4. Look for the names of its classes and functions in `lastworld_tools_symbols.txt`;
   [recovered_symbols.md](recovered_symbols.md) describes the evidence.

## Where the names come from

- The type names of the RTTI are in the DOL itself. They are proven.
- Method names come from the symbol tables of `LastWorld_tools.rso`, a module on the disc that was built from the same
  engine. A name is proven where the module has the vtable of the same class; otherwise the module only gives a set of
  possible names, and the function decides.
- The return types in the first headers were guesses from the names (`Get*`, `Is*`, `Set*`). A type that no matched
  function uses can still be such a guess.
