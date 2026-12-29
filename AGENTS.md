# Agent Guidelines

## Guidelines

- **Keep vanilla behavior intact behind toggles**: Build new features and improvements behind a toggle whenever possible, so players who want to experience the vanilla game can do so.
- **Fix clearly wrong identifiers**: If you come across a variable, function, or class name that is clearly wrong or misleading, rename it to something accurate.
- **Cross-model review before committing**: Before committing new work, run a council review with two agents from a different model family than the implementation agents (e.g. `deepseek` and `neon` when implemented by Claude) and fix confirmed issues before committing.
- **Follow MonadoPC**: This port has the architecture of its sister project MonadoPC (*Xenoblade Chronicles*). `libs/RVL_SDK` and `libs/nw4r` have the same origin there, so look for an existing fix before you write one.

## Building

`cmake --preset compile-check` and `cmake --build --preset compile-check -- -k 0` compile every game and middleware file without Aurora and without linking. On Windows, run them in an x64 developer prompt of Visual Studio. `cmake/files.cmake` lists all source files: add new ones there.

## Portability

- **Pointers have 64 bits.** Never cast one to `u32`, `long` or `int`: use `uintptr_t`. `u32` and `s32` always have 32 bits. MSVC only warns about such casts by default, but the build makes them errors, as Clang does.
- **The disc is big-endian, all hosts are little-endian.** Read data of the disc through `tns::BE<T>` or `tns::be_load` of `include/tns/endian.hpp`. Its offsets have 32 bits, so a structure with pointers must not be laid over file data.
- **No PowerPC assembly.** `compat.h` has portable versions of the intrinsics of the Wii compiler (`__cntlzw`, `__rlwinm`, `__lwbrx`, ...). Write everything else in C++.
- **Alignment goes in front**: `ALIGN(32) u8 buffer[64];` and `struct ALIGN(32) Name {`. MSVC does not accept `ALIGN` behind a declaration.
- **`include/std/` forwards to the native library.** The copy of the Wii library in these headers is only for reference. `include/tns_platform/` stands in for headers of the Wii compiler that hosts do not have.
