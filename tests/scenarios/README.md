# Scenarios

A scenario plays a piece of the real game by itself, then checks the game's state and its picture.
Scenarios need a disc image, unlike the tests in `tests`.

```sh
python tests/scenarios/run_scenarios.py \
    --binary build/windows-x64-msvc-relwithdebinfo/TheNextStory.exe --disc game.rvz
```

- Without file names it runs every `*.json` in this directory. `--check` only validates them.
- It needs Python 3.9, and numpy and Pillow (`pip install numpy Pillow`) to compare pictures.
- The binary has to be built with `TNS_HAS_TEST_RPC=1`, as `TheNextStory` is. The headless one has no pictures and no RPC.
- Each run has its own settings file and an empty save directory. Your own ones are not touched.
- The game runs as fast as it can. `--realtime` gives it the speed of the Wii.
- Logs, screenshots and pictures of the differences go to `build/scenario_output/<scenario>/` (`--output`),
  which git ignores.
- Exit code: 0 if all passed, 1 if one failed, 2 for wrong usage or a broken scenario file.

**Never commit screenshots, saves or disc images to this repository.** They contain the game's copyrighted
material. Keep them in a directory outside of it.

## Writing a scenario

```json
{
  "name": "smoke_title",
  "description": "Boots to the title screen.",
  "steps": [
    {"wait_until": {"game.title_state": "logo"}, "timeout_frames": 7200},
    {"step": 8, "buttons": ["a"]},
    {"assert": {"game.title_screen": true, "copy_count": {"ge": 100}}},
    {"screenshot": "logo", "golden": true, "min_ssim": 0.95, "region": [0.25, 0.25, 0.75, 0.75]}
  ]
}
```

| Step | Meaning |
| --- | --- |
| `step` | Lets that many frames pass. `buttons`, `lstick` and `rstick` are held meanwhile. |
| `wait_until` | Lets frames pass until all conditions hold. Fails after `timeout_frames` (3600). |
| `assert` | Fails unless all conditions hold now. |
| `screenshot` | Saves the game's next picture. With `"golden": true` it is compared with `<goldens>/<scenario>/<screenshot>.png`. `min_ssim` is 0.95 by default. `region` is the part to compare, `[left, top, right, bottom]` from 0 to 1. |
| `set_config` | Changes settings while the game runs, e.g. `{"aspect": "auto"}`. |

Every step can have a `comment`. A scenario can also have:

- `config`: settings as in `tns.ini`, e.g. `{"controller": "nunchuk"}`
- `save`: a directory below `--saves` that is copied and used as the save directory
- `timeout_seconds`: how long a single step may take in real time (300)

A condition is a value, or an object with `eq`, `ne`, `lt`, `le`, `gt`, `ge`. Its name is a field of the
state, with dots for nested ones.

Advice:

- **Wait for a state instead of counting frames.** Loading takes real time, so the number of frames
  that it takes differs between runs. Count only for animations that follow a state.
- **Hold a button for about 8 frames**, then let a few pass without it.
- **Compare a region that stands still.** What moves by itself, like the scene behind the title menu, differs
  between two good runs.

### Letting an agent record one

`--record` passes JSON lines from stdin on to a running game and prints its replies. At the end of the
input, or with `quit`, it writes everything that succeeded as a scenario:

```sh
python tests/scenarios/run_scenarios.py --binary <TheNextStory> --disc game.rvz --record tests/scenarios/new_game.json
{"cmd": "wait_until", "until": {"game.title_state": "logo"}, "timeout_frames": 7200}
{"cmd": "step", "frames": 8, "buttons": ["a"]}
{"cmd": "screenshot", "path": "/tmp/title.png"}
{"cmd": "assert", "that": {"game.title_screen": true}}
{"cmd": "quit"}
```

Look at each screenshot before the next step. Afterwards remove the detours, replace long `step`s with
`wait_until`, and add `"golden": true` to the screenshots that matter. From Python, use the class
`Session` in `run_scenarios.py`, which has `export()`.

### Keeping a game open

To try things out, start the game once:

```sh
python tests/scenarios/live.py start --binary <TheNextStory> --disc game.rvz
python tests/scenarios/live.py run <<'END'
game.wait_until({"game.title_state": "logo"}, timeout_frames=7200)
game.set_config({"aspect": "auto"})
game.step(60)
game.screenshot("/tmp/wide.png")
END
python tests/scenarios/live.py stop
```

`game` is the `Session` of `run_scenarios.py`. Variables stay for the next `run`, and an error does not end the game.
`--name` gives a second game a name of its own. It ends by itself after 30 minutes without a `run`.

### Comparing a setting off and on

```python
print(compare(game, {"aspect": "vanilla"}, {"aspect": "standard"}, "/tmp/pictures", "title"))
```

`compare` in `live.py` first lets both compile their shaders, takes each picture twice, and leaves out what moves by
itself. Both sets need the same settings, or one keeps the value of the other, and pictures of the same size. Look at
them too: a number says nothing about a missing wall.

### Goldens

`--update-goldens` writes the pictures to `--goldens` instead of comparing them. Look at them before you
keep them. Graphics drivers differ, and so does the size of the window in pixels, so every platform needs a
directory of its own.

## The protocol

`TheNextStory --test-rpc <port>`, or `TNS_TEST_RPC=<port>`, listens on `127.0.0.1` only. Without it nothing
is opened. With port 0 the system chooses one, and the game prints
`[test_rpc] listening on 127.0.0.1:<port>`.

Requests and replies are JSON objects, one per line. While a client is connected **the game stands
still**, and only commands advance it. It runs on by itself once the client is gone. There is no
password: every program on the computer can connect, and screenshots go to any path. So only use it for
tests.

| Request | Reply comes |
| --- | --- |
| `{"cmd": "state"}` | at once |
| `{"cmd": "step", "frames": 8, "buttons": ["a"], "lstick": [0, 1], "rstick": [0, 0]}` | after these frames |
| `{"cmd": "wait_until", "until": {"game.title_menu": true}, "timeout_frames": 3600}` | when it holds, or with an error |
| `{"cmd": "screenshot", "path": "/tmp/out.png", "timeout_frames": 600}` | when the file is written |
| `{"cmd": "set_config", "key": "aspect", "value": "auto"}` | at once |
| `{"cmd": "quit"}` | at once; then the game ends with exit code 0 |

Buttons: `a b x y plus minus home l r zl zr up down left right`. Sticks are `[x, y]` from -1 to 1, with y up.
Input adds to that of real controllers. A screenshot is the game's own picture, without the settings
window. Relative paths are relative to the game's working directory.

```json
{"ok": true, "frame": 1908, "copy_count": 1650, "ui_open": false, "window": [1280, 720],
 "game": {"running": true, "boot_frames": 1630, "sequence": "<name>", "title_screen": true, "title_state": "menu",
          "title_menu": true, "title_choice": 0, "task": "", "loading": false, "map": "", "chapter": 0,
          "event": "", "movie": false, "in_battle": false, "members": [], "free_memory": [1024, 8192]}}
```

If `ok` is false there is an `error`. An `id` in the request comes back in the reply.

| Field of `game` | Meaning |
| --- | --- |
| `sequence` | What the game is at, e.g. its title or the play |
| `title_state` | What waits for a button: `logo` (the white screen), `push` (with the scene behind it), `menu`, or empty |
| `task` | State of the play, e.g. `play`, `event`, `camp_menu`, `tutorial`; empty outside of it |
| `map` | Named as its files, e.g. `dg004_01` |
| `event` | Number of the scene of the story that plays, or empty |
| `members` | The party on the map, the leader first, with `id`, `position`, `hp` and `hp_ratio` |
| `free_memory` | The largest free piece of MEM1 and of MEM2, in KB |

To add a field, extend `GameState` in `src/tns/test_rpc/test_rpc.hpp`, the state in `test_rpc.cpp` and `getState`
in `game_commands.cpp`.
