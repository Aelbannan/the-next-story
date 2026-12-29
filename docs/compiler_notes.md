# Notes on the compiler and the linker

What we learned while matching this game, for people who work on a function that does not match yet. Everything here was
seen in this project; the game code is built with `Wii/1.5` and `-inline auto -ipa file`. The points name a place in the
source as an example where there is one. The comments there have the addresses.

Most points come from the notes of the matching work and were not tested again for this page. Only two rules were, with
a small file: static members called through a getter, and arguments evaluated from right to left.

Source that matches is not yet right. The aim is the code that the authors plausibly wrote: no meaningless
temporaries, casts or dead statements that only move a register.

## Where to start

- **The same small difference in many functions** has one cause, usually a declaration in a header. `abort()` had to be
  `__declspec(noreturn)` (`libs/PowerPC_EABI_Support/include/stl/memory`); that repaired `push_back` everywhere.
- **Question the meaning of the code before its form.** A value that is stored into members that have nothing to do with
  it usually means that the original never set those members.
- **Compare with sister functions** (the same class, the `Mp` variant, the red variant of an enemy) before inventing a form.
- **Registers only:** check the types first. A state that is declared `int` instead of its enum is numbered differently, and
  so are signed and unsigned values. `DWCMatchState` and `DWCErrorType` (`include/dwc`) decide many functions of
  `src/dwc/dwc_match.c`.

## Inlining

- A **static member function called through a getter** is never inlined, while `Class::Function()` and
  `pointer->Function()` are. The getter itself is inlined and leaves no trace. Example: `GetPacketPack()` in
  `include/atn/net/Manager.h`, called as `ManagerMP::Instance()->GetPacketPack()`.
- The **limit counts per level**. A function that takes in too much inlined code keeps every call of its top level. If only
  some calls are left, there is an inline function in between that went over the limit itself.
- A function that is not marked `inline` is inlined too, if it is small (up to about 14 statements). So a call that the
  game has and we do not need not mean another flag: `-inline noauto` for a game file is the wrong answer.
- A function that is inlined leaves its **constants and strings** at the place where it was defined, not where it is used
  (`ClearDrawLists` in `src/atn/EffDraw.cpp`, inlined in `eff::DrawEffects`).
- A helper that somebody invented to make a function match can hide an error in what it calls. Try without it.
- An error in an inlined function can show in its callers only, while its own copy matches.

## Expressions and statements

- Arguments are evaluated **from right to left**: `Use(First(), Second())` calls `Second` first. If the game reads values
  in the order of a file, the source has a local for each of them.
- An **accessor and the raw member** are not the same for the compiler: the accessor leaves one more copy. Change all uses
  of one kind together.
- A setter may **read its member back**: `m[i] = p; if (m[i] != 0)`. No instruction shows it, only the registers
  (`GraphicsDevice::LoadTexObj`).
- An **address that stays in a register** although every load could take the offset means that the source uses the inner
  object twice, often in an inline member (`ModelBase::CopyMatrix`, used by `Protector::UpdateModel`).
- **Two steps instead of one expression:** a member that is set and then changed leaves no first store, but the
  constants and the order of the calculations differ.
- A **conversion from int to float** takes a place on the stack in turn. If the places are off by one, a conversion was
  removed: look for a result that nobody reads (`isInCircle` in `MiniMapTask.cpp`).
- `sinf(x)` and `(float)sin(x)` differ in when the other operand is read (`CharaTask.cpp` has the second).

## Tests that leave no instructions

The compiler joins several tests of one value. The loop around them is then not optimised, although the superfluous
test itself is gone. Three natural forms cause this:

- a test for a comment line: `*cell == L';' || *cell != L'\0'` (`PlayMessageTable::Parse`, `src/MP/Table.cpp`);
- a loop that runs to the end of a text and leaves with `break` at the first character that is no digit (`ParseInt`,
  `src/atn/StringUtil.cpp`);
- a list of numbers instead of a range: `id == A || id == B || ...` (`IsMaterial`, `src/db/TreasureBoxParam.cpp`).

In an inlined function, `if (a && b)` and two nested `if`s can also differ, without any difference in its own copy.

## Declarations

- C functions without `__attribute__((nothrow))` keep values from staying in a register over the call and loop bounds from
  moving out of the loop. The functions of the C library have it (`_MSL_CANT_THROW` in the MSL headers).
- Copy constructors and `operator=` decide whether the library copies with `memmove` or member by member. `Quaternion`,
  `Vector3`, `Vector4` and the matrices copy with paired singles in fixed registers, written in assembly in the original
  (`include/atn/Quaternion.h`).
- A wrong order of `int` and `float` parameters shows only in the order in which a caller evaluates its arguments, because
  the two kinds go into different registers.

## Constants and data

- The constants of a file stand in `.sdata2` in the order of their **first use in the source**, each value once. Compare this
  order with the game even if all functions match: it shows the order of the functions and removed code.
- An **overwritten first value** keeps its place there: `float targetDistance = 1.0e16f;` in `Em202MothersSpider.cpp`. In
  the finished game it shows only if live code of the file uses the same value, because the linker drops unused constants.
- The same value several times can come from a compound literal in an inline function: one constant for each inlined copy
  (`(GXColor){0xFF, 0xFF, 0xFF, 0xFF}` in `ModelDraw.cpp`).
- The strings of a file are one pool. A pool starts 8-aligned, the strings in it are 4-aligned: this and a value that occurs
  a second time show where one original file ends and the next begins. `tools/find_splits.py` works with it.
- In `symbols.txt` a string of a weak function is called `@STRING@<function>`. If our object writes that name and
  `symbols.txt` has an `lbl_` name, the link keeps both copies. The same is true for weak functions with a stand-in name.
- A number can look like an address. `block_relocations` in `config/SLSEXJ/config.yml` lists those of this game.

## A file that matches but does not link

All functions at 100 % are not enough for the SHA-1. The usual reasons:

1. **Weak functions in another order.** The virtual functions in a class and the members of class templates come behind the
   normal functions, often in reverse order. The order follows the first mention in the source, also in inline functions
   that leave no call. Examples with comments: `include/Em203GreaterDaemonRed.h`, `include/std/vector.h`.
2. **Vtables and type information in another order.** They stand in reverse order of the classes. Classes that share one
   original file cannot be split into several; dtk may then report a cyclic dependency.
3. **Constants or strings that ours lacks.** If no live code explains them, they come from a function that the linker
   removed. We may write such a function again from its traces, with a comment that starts `Removed by the linker.
   Reconstructed from` (`BattleTask::GetWeakenedHate`). The linker takes it out again, but it leaves the constants that
   live code uses at the right place. A trace inside the constants of one live function has another cause.
4. **A missing range** of the file in `splits.txt` for `.data`, `.rodata`, `.sdata` or `.bss`.

## What helps to find the cause

- `tools/match_tu.py UNIT --diff SYMBOL` and objdiff ignore the names of constants. Check the values too: a wrong number
  gives the same instructions.
- Compare the places on the stack: locals that lie in another block than expected belong to an inlined function.
- Change one thing for a reason that the assembly gives, then measure all functions that use the changed header. A form
  that repairs one function and breaks others is wrong.
- Mark in a comment what is not proven: names that are descriptive and forms that are inferred.
