<div align="center">

# The Next Story

**Native Windows, macOS, Linux, and Android port of *The Last Story* (Wii)**

[![Status](https://img.shields.io/badge/status-early%20development-orange)]()
[![License](https://img.shields.io/badge/license-CC0%201.0-lightgrey)](LICENSE)

</div>

> [!IMPORTANT]
> This repository does **not** contain any copyrighted game assets, retail binaries, or disc data. A legally obtained copy of *The Last Story* (`SLSEXJ`, Wii) will be required to supply game assets.

---

## Overview

**The Next Story** is a native cross-platform port effort for *The Last Story* (Nintendo Wii, `SLSEXJ`), seeded from a C/C++ decompilation of the retail Wii executable.

All Wii byte-matching, MWCC compiler, and decompilation harness tooling has been removed so this repository can focus cleanly on:

- Modern compiler portability (64-bit, endianness, standard C/C++ compatibility)
- Native cross-platform build system setup (**Windows, macOS, Linux, Android**)
- Replacing Wii hardware & SDK layers (GX graphics, AX/nw4r audio, DVD filesystem, WPAD/KPAD input, OS threading, NAND saves, networking) with native backends

---

## Target Platforms

- **Windows** (PC)
- **macOS**
- **Linux**
- **Android**

---

## Status

**Early development.** The repository currently contains the clean decompiled C/C++ source snapshot (`src/`, `include/`, `libs/`) prior to native build system and platform-layer bring-up.

---

## Settings

All enhancements are off by default, so the game plays like the Wii version. Options of the command line override environment variables, which override `tns.ini`. The game makes that file on its first run, on Windows in `%APPDATA%\TheNextStory`. `TheNextStory --help` lists the options.

| `tns.ini` | Option | Variable | Values (default first) |
| --- | --- | --- | --- |
| `disc` | `--disc` | `TNS_DISC_IMAGE` | Path of the disc image (`.rvz`, `.iso`, `.wbfs`) |
| `data_dir` | `--data-dir` | `TNS_DATA_DIR` | Folder with the files of the disc, used without a disc image |
| `res_scale` | `--res-scale` | `TNS_RES_SCALE` | `1` to `4`: internal resolution, in multiples of the window's |
| `fullscreen` | `--fullscreen`, `--windowed` | `TNS_FULLSCREEN` | `false`, `true` |
| `controller` | `--controller` | `TNS_CONTROLLER` | `classic`, `nunchuk` |
| `volume` | `--volume` | `TNS_VOLUME` | `100` down to `0` |
| `mute` | `--mute` | `TNS_MUTE` | `false`, `true` |

`--config <path>` uses another settings file. **F11** switches between window and fullscreen, **F12** saves a screenshot in the folder `screenshots` beside the default `tns.ini`.

For Android see [`platforms/android/README.md`](platforms/android/README.md).

---

## Codebase Layout

| Directory | Subsystem | Role |
| --- | --- | --- |
| [`src/`](src/) | Game & `atn` engine | Core game logic, `atn` engine, AI, events, gimmicks, characters, multiplayer, sound, and game-built `nw4r` sound files |
| [`include/`](include/) | Game headers | Shared types, macros, and game/engine headers |
| [`libs/RVL_SDK/`](libs/RVL_SDK/) | `RVL_SDK` | Nintendo Wii Revolution SDK (GX, OS, DVD, AX, WPAD, KPAD, NAND, etc.) — target for native platform shims |
| [`libs/nw4r/`](libs/nw4r/) | `nw4r` | NintendoWare for Revolution (`g3d`, `lyt`, `snd`, `ut`, `math`, `db`) |
| [`libs/nw4hbm/`](libs/nw4hbm/) | `nw4hbm` | NintendoWare HOME Menu libraries |
| [`libs/PowerPC_EABI_Support/`](libs/PowerPC_EABI_Support/) | `PowerPC_EABI_Support` | Metrowerks MSL C/C++ runtime and PowerPC EABI helpers — to be replaced by the native C/C++ runtime |
| [`libs/boost/`](libs/boost/) | `boost` | Boost headers used by the game codebase |
| [`libs/gamespy/`](libs/gamespy/) | `gamespy` | GameSpy networking middleware |

---

## License

See [LICENSE](LICENSE) for details.
