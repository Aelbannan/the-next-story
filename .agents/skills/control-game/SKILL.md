---
name: control-game
description: Start and steer TheNextStory (The Last Story) from a script - load a save or start a new game, jump to a map, set the chapter, play an event or a movie, press buttons, take screenshots, and compare a setting off and on. Use whenever a change has to be seen in the running game, for before and after pictures, or for reproducing a bug in the game.
---

# Controlling the game

`tests/scenarios/live.py` keeps one game open and runs Python in it, so a new try takes seconds. Details of every
command: `tests/scenarios/README.md`. Run everything from the root of the repository or worktree.

## Before you start

- **Binary:** `cmake --preset <preset>` once, then `cmake --build build/<preset> --target TheNextStory`, with one of
  `windows-x64-msvc-relwithdebinfo` (in an x64 developer prompt), `macos-arm64-relwithdebinfo` or
  `linux-x64-relwithdebinfo`. Use the build of *your* worktree. Windows cannot link while a game of it is open.
- **Disc:** a disc image of the game, which git ignores. Use `TNS_DISC_IMAGE` or ask the user where it is.
- **Save:** optional. `--save <directory>` loads the save of a copy of that directory, e.g. of `saves/nand`, where the
  game itself keeps the user's saves. Without `--save` the game starts with *no* saves, waits in the title, and
  `game.new_game()` leads to the first cave within half a minute.
- **Python** 3.9, with numpy and Pillow for `compare`.

## Steps

```sh
python tests/scenarios/live.py start --binary build/<preset>/TheNextStory --disc game.rvz --name <your-task>
# or start in a save:  ... --save saves/nand --name <your-task>

python tests/scenarios/live.py run --name <your-task> <<'END'
game.new_game()                                     # not after --save
game.jump("tw01_01", chapter=106000)                # waits until the party stands there
game.jump(position=[179.7, 60, -327.9], yaw=90)     # on the same map: moves the leader
game.step(30)
game.screenshot("/tmp/town.png")                    # on Windows a path like C:/Users/.../town.png
print(game.state()["game"]["members"][0]["position"])
END

python tests/scenarios/live.py stop --name <your-task>
```

**Look at the first screenshot before you go on**, and always stop the game at the end.

| To do | Code |
| --- | --- |
| Walk, turn the camera, press a button | `game.step(60, lstick=[0, 1])`, `game.step(30, rstick=[0.5, 0])`, `game.step(8, buttons=["a"])` |
| Load a save from the title | `game.load_save()`, or `game.load_save(slot=3)`; slot 0 is the automatic save |
| Go to another map | `game.jump("dg008_01", chapter=102000)`; options `position`, `yaw`, `chapter`, `timeout_frames` |
| Change the chapter only | `game.set_chapter(103000)`; what is on the map already stays |
| Play an event or a movie | `game.play_event(405)`; it returns when the event starts |
| Get out of events, messages and tutorials | `game.skip_events()` |
| Wait for something | `game.wait_until({"game.busy": ""}, timeout_frames=1500)` |
| Change a setting | `game.set_config({"aspect": "auto"})`; the values are strings |
| Read the settings | `game.get_config()["hud_scale"]` |
| Take a picture | `game.screenshot("/tmp/a.png")` |
| Compare a setting | `print(compare(game, {"aspect": "vanilla"}, {"aspect": "standard"}, "/tmp/pictures", "town"))` |
| Keep it as a scenario | `game.export("tests/scenarios/my_test.json")` |

## Maps

The chapter is act * 100000 + chapter * 1000 + step. It decides who and what is on a map, so give the one that belongs
to it. All of these were tried without a `position`, after which the party stands where the map starts:

| Map | Chapter | Place |
| --- | --- | --- |
| `dg004_01` | 101000 | Reptids' Cave, where a new game starts. Enemies nearby |
| `dg008_01` | 102000 | Lazulis Road, by day. Save point at `[-3.4, 20.7, -515.4]` |
| `dg009_02` | 103000 | Arena |
| `dg010_01` | 105000 | Storehouse of the bandits, on the beam |
| `tw01_01` | 106000 | Lazulis City at sunset |
| `tw03_01` | 107000 | Lazulis City at night |
| `dg005_01` | 108000 | Castle, the ball. Many people |
| `dg006_01` | 110000 | Road to the cliff |
| `dg002_01` | 201000 | Gurg ship. A long talk comes first |
| `dg019_01` | 302000 | Cryptoporticus |
| `dg007_01` | 303000 | Mansion |
| `tw02_01` | 409000 | Lazulis City at noon |
| `dg042_01` | 601000 | Reptids' Cave 5, dark, with the whole party and enemies |
| `tw04_01` | 601000 | Lazulis City after the war |
| `dg999_01` | any | Test room of the developers: the whole party, enemies and barrels |

More are in `s_stages` of `src/Sequence.cpp`, but some of these are not on the disc; the jump says so. Events: 401 is
the opening, 405 has a movie. `EVENT_` in `include/db/EventTable.h` has the numbers of some, and `game.event` shows
the one that plays.

## Usual mistakes

- **A place over a gap.** Only jump to positions that the state gave you, and check the position after the jump.
- **Repeating a jump that failed.** Its error says what it waited for. Take a screenshot and look at `game.busy`. Some
  events cannot be skipped: that of `dg003_01` in chapter 106000 wants the player to look at something first.
- **Commands while the game is busy.** `jump`, `set_chapter` and `play_event` only work while `game.busy` is empty.
- **Repeating `a`.** At a save point it opens the menu for saving, and next to a person it starts a talk.
- **Choosing the party.** There is no command: the chapter and the scripts of the map decide who comes along.
- **Measuring nonsense.** A black screen has no difference either. Check the picture before the numbers, and take the
  same picture twice to see how much moves by itself; `compare` does that.
- **Judging motion from one picture.** Take a series for water, cloth and fades.

## Be careful with the computer

- Only windows, never `fullscreen`: it takes over the user's screen.
- Never repeat graphics calls many times in a frame to measure them. That can hang the computer.
- Measure speed with one game at a time, and take turns between off and on. The Session runs as fast as it can;
  `--realtime` gives it the speed of the Wii.
- Never commit screenshots, saves or disc images. They contain the game's copyrighted material.
