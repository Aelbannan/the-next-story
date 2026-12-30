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

All enhancements are off by default, so the game plays like the Wii version. The one exception is `async_shaders`: `--no-async-shaders` draws every object at once, as the Wii does. Options of the command line override environment variables, which override `tns.ini`. The game makes that file on its first run, on Windows in `%APPDATA%\TheNextStory`. `TheNextStory --help` lists the options.

**F1**, or the Home button of a gamepad, opens the settings window. It works with keyboard, gamepad and mouse, applies changes at once and saves them to `tns.ini`.

| `tns.ini` | Option | Variable | Values (default first) |
| --- | --- | --- | --- |
| `disc` | `--disc` | `TNS_DISC_IMAGE` | Path of the disc image (`.rvz`, `.iso`, `.wbfs`) |
| `data_dir` | `--data-dir` | `TNS_DATA_DIR` | Folder with the files of the disc, used without a disc image |
| `res_scale` | `--res-scale` | `TNS_RES_SCALE` | `1` to `4`: internal resolution, in multiples of the window's. `auto`: the largest up to about 4K |
| `aspect` | `--aspect` | `TNS_ASPECT` | `vanilla` (16:9), `auto` (that of the window), `ultrawide` (21:9), `standard` (4:3). Wider pictures show more of the world, and menus stay in the middle |
| `vsync` | `--vsync`, `--no-vsync` | `TNS_VSYNC` | `true`, `false` |
| `frame_rate` | `--frame-rate` | `TNS_FRAME_RATE` | `vanilla` (30), `60`, `uncapped`: pictures per second. The game keeps its speed, see below |
| `window_width`, `window_height` | `--window-width`, `--window-height` | `TNS_WINDOW_WIDTH`, `TNS_WINDOW_HEIGHT` | `1280`, `720`: size of the window at the start |
| `fps_overlay` | `--fps-overlay` | `TNS_FPS_OVERLAY` | `off`, `top-left`, `top-right`, `bottom-left`, `bottom-right` |
| `fullscreen` | `--fullscreen`, `--windowed` | `TNS_FULLSCREEN` | `false`, `true` |
| `async_shaders` | `--async-shaders`, `--no-async-shaders` | `TNS_ASYNC_SHADERS` | `true`: new objects can show up a moment late, without a stutter. `false`: the game waits for their shaders |
| `hud_scale` | `--hud-scale` | `TNS_HUD_SCALE` | `100`: size of the displays over the field and in battles in percent, `50` to `125`. Menus keep their size |
| `graphics_preset` | `--graphics-preset` | `TNS_GRAPHICS_PRESET` | `vanilla`, `medium`, `high`, `ultra`: sets `res_scale` and the settings from `anti_aliasing` to `draw_distance`. Each of these can still be set by itself, which wins over the preset. `custom` stands for values of no preset |
| `anti_aliasing` | `--anti-aliasing` | `TNS_ANTI_ALIASING` | `off`, `fxaa` (fast), `smaa` (sharper): smooths the edges of the world, not of the menus |
| `anisotropic_filtering` | `--anisotropic-filtering` | `TNS_ANISOTROPIC_FILTERING` | `off`, `8x`, `16x`: sharper textures at low angles |
| `ambient_occlusion` | `--ambient-occlusion` | `TNS_AMBIENT_OCCLUSION` | `off`, `standard`, `gtao` (more exact): darker corners and creases |
| `per_pixel_lighting` | `--per-pixel-lighting`, `--no-per-pixel-lighting` | `TNS_PER_PIXEL_LIGHTING` | `false`, `true`: smooth light on characters and scenery |
| `lod_distance` | `--lod-distance` | `TNS_LOD_DISTANCE` | `1.0` to `8.0`: how much further away models stay detailed |
| `draw_distance` | `--draw-distance` | `TNS_DRAW_DISTANCE` | `1.0` to `4.0`: how much further the world and the people in it are drawn |
| `glow`, `sharpening` | `--glow`, `--sharpening` | `TNS_GLOW`, `TNS_SHARPENING` | `0` to `100`: of the world, in percent |
| `picture_brightness`, `picture_contrast`, `picture_saturation` | `--picture-brightness`, ... | `TNS_PICTURE_BRIGHTNESS`, ... | `100`: colors of the world in percent, `50` to `150` |
| `texture_packs` | `--texture-packs`, `--no-texture-packs` | `TNS_TEXTURE_PACKS` | `false`, `true`: replace textures with files from a texture pack |
| `texture_pack_dir` | `--texture-pack-dir` | `TNS_TEXTURE_PACK_DIR` | Folder of the texture packs. Empty: `texture_packs` beside the default `tns.ini` |
| `controller` | `--controller` | `TNS_CONTROLLER` | `classic`, `nunchuk` |
| `button_prompts` | `--button-prompts` | `TNS_BUTTON_PROMPTS` | `original` (Wii), `auto` (the device used last), `xbox`, `playstation`, `switch`, `keyboard`: the buttons in menus, hints and tutorials |
| `coop` | `--coop` | `TNS_COOP` | `off`, `left_right` (side by side), `top_bottom`: two players in the story on a split screen, see [Co-op](#co-op) |
| `coop_player1`, `coop_player2` | `--coop-player1`, `--coop-player2` | `TNS_COOP_PLAYER1`, `TNS_COOP_PLAYER2` | `auto`, `keyboard`, `gamepad1`, `gamepad2`: what each player of `coop` plays with |
| `volume` | `--volume` | `TNS_VOLUME` | `100` down to `0` |
| `mute` | `--mute` | `TNS_MUTE` | `false`, `true` |
| `recording_height` | `--recording-height` | `TNS_RECORDING_HEIGHT` | `1080`, `720`, `1440`: lines of a video, never more than the game's picture has |
| `recording_quality` | `--recording-quality` | `TNS_RECORDING_QUALITY` | `normal`, `high`: files are twice as large |
| `multiplayer_mode` | `--mp-mode` | `TNS_MULTIPLAYER_MODE` | `off`, `lan`, `direct`, `wfc`, `wiimmfi`: multiplayer without Nintendo's servers, see [Multiplayer](#multiplayer) |
| `multiplayer_host` | `--mp-host` | `TNS_MULTIPLAYER_HOST` | IPv4 address or name of the player with the room, for `direct` |
| `multiplayer_port` | `--mp-port` | `TNS_MULTIPLAYER_PORT` | UDP port of the rooms, `1024` to `65535` (`45200`). The same for all players |
| `wfc_server` | `--wfc-server` | `TNS_WFC_SERVER` | IPv4 address or name of a server for Nintendo WFC, for `wfc`; for `wiimmfi` only to use another address than `wiimmfi.de` |
| `wfc_nand_dir` | `--wfc-nand-dir` | `TNS_WFC_NAND_DIR` | The folder `Wii` of the user's data of Dolphin, so that a server sees the same console. Only read. Without it the game makes up a console of its own |
| `check_for_updates` | `--check-for-updates`, `--no-check-for-updates` | `TNS_CHECK_FOR_UPDATES` | `false`, `true`: ask GitHub for a newer release at every start |

`--config <path>` uses another settings file. **F9** starts and stops a video of the game (MP4, in the folder `recordings` beside the default `tns.ini`; Windows and macOS), **F11** switches between window and fullscreen, **F12** saves a screenshot in the folder `screenshots` beside the default `tns.ini`.

The game always makes 30 updates a second, as on the Wii, so movement, battles, timers and events have the same speed with every `frame_rate`. `60` and `uncapped` draw more pictures between two updates, with the camera, characters, objects, effects and displays on their way from one to the next:

- `60` adds one picture halfway.
- `uncapped` adds as many as the computer can draw, each for the moment it is shown. With `vsync` the display is the limit.

What you see comes up to 1/60 second later than with `vanilla`. Movies have 30 pictures a second on the disc and keep them, and so do a few small things like rain drops, moving light and animated textures. If the computer is too slow for the additional pictures, the game leaves them out for a while and keeps its speed.

A video (**F9**) has the picture and the sound of the game, without the settings window. The volume and `mute` do not change it.

Texture packs are made of `.png` and `.dds` files that are named as in Dolphin (`tex1_<width>x<height>_<hash>_<format>.png`), in any folder below `texture_pack_dir`. The settings window turns them on and off while the game runs, and looks for new files.

Without `multiplayer_mode` the game only uses the network to look for a new version, and only if you turn on `check_for_updates` or choose **Check Now** in the tab **About** of the settings. It then asks GitHub for the latest release of this repository, and nothing is downloaded or installed. Linux needs the program `curl` for that. The Android version cannot look by itself, but opens the page with the releases. With `--test-rpc` the game never asks. `TheNextStory --version` shows the version.

Tests that play the real game are in [`tests/scenarios`](tests/scenarios/README.md).

For Android see [`platforms/android/README.md`](platforms/android/README.md).

---

## Co-op

With `coop`, or the tab **Co-op** of the settings window (**F1**), a second player joins the story on the same screen. They play an ally in place of the computer, with a camera and displays of their own: moving, fighting, guarding and diving, hiding, magic and skills work as they do for the first player. The default `off` is the game for one player, as it was.

- The screen is split as soon as an ally is there whom somebody can play. When Zael is alone, and in events, movies, dialogues, tutorials and menus, there is one picture for both, and Player 1 controls it. Afterwards the split comes back by itself.
- With `auto` two gamepads belong to Player 1 and Player 2. With a single gamepad Player 1 has the keyboard and Player 2 the gamepad. Both players use the same buttons.
- If a character falls, the player goes on with another ally until it is back. If the leader of the story falls, the first player has them, with the rules and lives of the game.
- A second player who stays too far behind is put next to the first one: after three seconds, or at once if they are very far away.
- While the screen is split, the motion blur of the game is off.

| Button (keyboard) | Both players |
| --- | --- |
| D-pad Right (Right arrow) | Play the next member of the party. The character of the other player is always left out |
| D-pad Left (Left arrow) | Choose the next skill or magic circle for the charge. With a crossbow it is still the first bolt, as in the original game |

---

## Multiplayer

The matches of the game (everybody for themselves, teams, and together against bosses) were played over servers that Nintendo has turned off. With `multiplayer_mode` up to six players play them directly with each other, on any of the supported systems. The default `off` is the game as it was: it cannot connect, and opens no sockets.

Set the mode before you choose **Nintendo Wi-Fi Connection** in the game, with the options above or in the tab **Multiplayer** of the settings window (**F1**), which also shows the state of the connection. For `lan` and `direct` all players need the same version of this port and the same `multiplayer_port`. In the title, **Multiplayer** is only there once you have a save. From there use the menus of the game:

- **Friends**: one player chooses **Host a match**. The others see the group in the list, without friend codes, and join it.
- **Random**: the first player who finds nobody opens a room by itself, and the next ones with the same rules enter it.

| Mode | Rooms |
| --- | --- |
| `lan` | All rooms in the local network, found by broadcast. Nothing else to set. |
| `direct` | The room at `multiplayer_host`: over the internet, or a VPN such as Tailscale or ZeroTier. The player with the room leaves `multiplayer_host` empty, and has to forward the UDP port `multiplayer_port` in the router or allow it in the firewall. The others need neither. |

The room ends when the player who opened it leaves. The messages between the players are not encrypted in a way that protects them, so play over the internet with people you trust, or over a VPN. There are no rankings.

### Servers for Nintendo WFC

| Mode | Server |
| --- | --- |
| `wfc` | `wfc_server`: one that players run in place of Nintendo's, such as WiiLink WFC, or your own with wfc-server or dwc_network_server_emulator. |
| `wiimmfi` | Wiimmfi (`wiimmfi.de`), or `wfc_server` if it is set. |

Here the original network code of the game runs, with the same messages as on the Wii, and the menus work as they did. With an address, or a name without a dot, every name of Nintendo's leads to this one server; with a domain `naswii.nintendowifi.net` becomes `naswii.<domain>` and so on. Whether a server knows the game and lets a console in that is none is up to its rules: read them first, some only take consoles that are registered.

The server sees a console with a MAC address, serial number and friend code. The game makes them up once and keeps them in `shared2/tns_wfc_identity.txt` beside the saves. With `wfc_nand_dir` they come from Dolphin instead, as far as they are there. Do not use the same console twice at the same time. Nothing is ever written to that folder, and certificates or keys are neither needed nor part of this port: as with the patches for the Wii, **the login goes over HTTP without encryption**. Do not use these modes in a network that you do not trust.

---

## Releases

The file [`VERSION`](VERSION) has the version of every build. To release one, commit and push the new version, then push a tag with the same version and a `v` in front, or the workflow fails:

```sh
git tag v0.2.0 && git push origin v0.2.0
```

GitHub Actions builds and tests all platforms, and publishes a release with a file for each. Running the workflow **Build** by hand with `release` checked does the same and makes the tag itself. A version like `1.0.0-rc1` becomes a prerelease, which `check_for_updates` does not report.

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

See [LICENSE](LICENSE) for details. The font of the settings window, `assets/fonts/texgyreheros-regular.otf`, is TeX Gyre Heros under the [GUST Font License](https://www.gust.org.pl/projects/e-foundry/licenses). SMAA and its tables in `extern/smaa` are under [their own license](extern/smaa/LICENSE.txt).
