#!/usr/bin/env python3
"""Runs scenarios against The Next Story through its --test-rpc interface. See README.md.

    run_scenarios.py --binary <TheNextStory> --disc <game.rvz> [scenario.json ...]
    run_scenarios.py --binary <TheNextStory> --disc <game.rvz> --record new_scenario.json

Needs Python 3.9. Comparing or checking pictures also needs numpy and Pillow.
Exit code: 0 if everything passed, 1 if a scenario failed, 2 for wrong usage.
"""

import argparse
import json
import os
import re
import shutil
import socket
import subprocess
import sys
import tempfile
import time
from pathlib import Path

HERE = Path(__file__).resolve().parent

# Names end up in paths
NAME = re.compile(r"[A-Za-z0-9][A-Za-z0-9_-]*")
MAP = re.compile(r"(wd\d{3}|tw\d{2}|dg\d{3})_\d{2}")
LISTENING = re.compile(r"\[test_rpc\] listening on 127\.0\.0\.1:(\d+)")

DEFAULT_MIN_SSIM = 0.95
MAX_CHAPTER = 999999
SAVE_SLOTS = 17  # with 0, the automatic save
DEFAULT_TIMEOUT = 300  # seconds for one command, however many frames it takes

# What the player has set must not change the result
DEFAULT_CONFIG = {
    "fullscreen": "false",
    "res_scale": "1",
    "aspect": "vanilla",
    "vsync": "false",
    "controller": "classic",
    "mute": "true",
    "check_for_updates": "false",
    "coop": "off",
    "multiplayer_mode": "off",
    "wfc_server": "",
    "wfc_nand_dir": "",
}

INPUT_KEYS = {"buttons", "lstick", "rstick"}
STEP_KEYS = {
    "step": INPUT_KEYS | {"player2"},
    "wait_until": {"timeout_frames"},
    "assert": set(),
    "screenshot": {"golden", "max_black", "min_ssim", "region", "timeout_frames"},
    "set_config": set(),
    "jump": {"position", "yaw", "chapter", "timeout_frames"},
    "set_chapter": set(),
    "play_event": {"point", "timeout_frames"},
    "load_save": {"slot"},
    "new_game": set(),
    "skip_events": set(),
    "record_start": {"height", "quality", "sound"},
    "record_stop": set(),
}
SCENARIO_KEYS = {"name", "description", "config", "save", "timeout_seconds", "steps"}


class ScenarioError(Exception):
    """The scenario file is wrong."""


class ScenarioFailure(Exception):
    """The game did not do what the scenario expects."""


# ---------------------------------------------------------------------------
# The game
# ---------------------------------------------------------------------------


class RpcError(ScenarioFailure):
    def __init__(self, request, reply):
        super().__init__(f"{json.dumps(request)}: {reply.get('error')}")
        self.reply = reply


class Session:
    """A running game. Also for use from other Python programs:

        with Session(binary, disc) as game:
            game.wait_until({"game.title_screen": True})
            game.step(10, buttons=["a"])
            game.screenshot("/tmp/title.png")
            game.export("my_scenario.json")
    """

    def __init__(self, binary, disc=None, config=None, save=None, realtime=False,
                 timeout=DEFAULT_TIMEOUT, log_path=None):
        self.steps = []  # what export() writes
        self._socket = None
        self._process = None
        self._received = b""
        self._timeout = timeout
        self._config = {**DEFAULT_CONFIG, **(config or {})}
        self._directory = tempfile.TemporaryDirectory(prefix="tns_scenario_")
        root = Path(self._directory.name)
        self._log_path = Path(log_path) if log_path else root / "game.log"
        try:
            self._start(Path(binary).resolve(), disc, save, realtime, root)
        except BaseException:
            self.close()
            raise

    def _start(self, binary, disc, save, realtime, root):
        ini = root / "tns.ini"
        ini.write_text("".join(f"{k} = {v}\n" for k, v in self._config.items()), encoding="utf-8")
        save_dir = root / "nand"
        if save:
            shutil.copytree(save, save_dir)
        else:
            save_dir.mkdir()

        env = {k: v for k, v in os.environ.items()
               if not k.startswith("TNS_") or k == "TNS_DATA_DIR"}
        if env.get("TNS_DATA_DIR"):
            env["TNS_DATA_DIR"] = str(Path(env["TNS_DATA_DIR"]).resolve())
        env["TNS_SAVE_DIR"] = str(save_dir)
        if not realtime:
            env["TNS_FAST_FORWARD"] = "1"
        command = [str(binary), "--test-rpc", "0", "--config", str(ini)]
        if disc:
            command += ["--disc", str(Path(disc).resolve())]

        with open(self._log_path, "wb") as log:
            self._process = subprocess.Popen(command, cwd=root, env=env, stdin=subprocess.DEVNULL,
                                             stdout=log, stderr=subprocess.STDOUT)
        port = self._await_port()
        try:
            self._socket = socket.create_connection(("127.0.0.1", port), timeout=10)
        except OSError as error:
            code = self._process.poll()
            raise ScenarioFailure(
                f"could not connect to test RPC on port {port}: {error} (exit code {code})\n"
                f"{self.log_tail()}") from None
        self._socket.settimeout(self._timeout)

    def _await_port(self):
        deadline = time.monotonic() + 30
        while time.monotonic() < deadline:
            exited = self._process.poll() is not None
            match = LISTENING.search(self.read_log())
            if match and not exited:
                return int(match.group(1))
            if exited:
                hint = ""
                if "unknown option --test-rpc" in self.read_log():
                    hint = " This build has no test RPC: it needs TNS_HAS_TEST_RPC=1."
                raise ScenarioFailure(
                    f"the game ended with code {self._process.returncode}.{hint}\n{self.log_tail()}")
            time.sleep(0.02)
        raise ScenarioFailure("the game did not open its test RPC\n" + self.log_tail())

    def read_log(self):
        return self._log_path.read_text(encoding="utf-8", errors="replace")

    def log_tail(self, lines=15):
        return "\n".join("    | " + line for line in self.read_log().splitlines()[-lines:])

    def request(self, request):
        """Sends one request and returns the reply. Raises RpcError if it is not ok."""
        try:
            self._socket.sendall(json.dumps(request).encode() + b"\n")
            while b"\n" not in self._received:
                data = self._socket.recv(65536)
                if not data:
                    raise ConnectionError("connection closed")
                self._received += data
        except socket.timeout:
            raise ScenarioFailure(
                f"no reply to {json.dumps(request)} within {self._timeout} s\n{self.log_tail()}") from None
        except OSError as error:
            try:
                code = self._process.wait(5)
            except subprocess.TimeoutExpired:
                code = None
            raise ScenarioFailure(
                f"lost the game at {json.dumps(request)}: {error}, exit code {code}\n"
                f"{self.log_tail()}") from None
        line, self._received = self._received.split(b"\n", 1)
        reply = json.loads(line)
        if not reply["ok"]:
            raise RpcError(request, reply)
        return reply

    def state(self):
        return self.request({"cmd": "state"})

    def step(self, frames=1, **controls):
        """`controls` are buttons, lstick, rstick, and player2 with an object of these.

        They are held for all of the frames.
        """
        reply = self.request({"cmd": "step", "frames": frames, **controls})
        allowed = {k: v for k, v in controls.items() if k in STEP_KEYS["step"]}
        self.steps.append({"step": frames, **allowed})
        return reply

    def wait_until(self, conditions, **options):
        reply = self.request({"cmd": "wait_until", "until": conditions, **options})
        allowed = {k: v for k, v in options.items() if k in STEP_KEYS["wait_until"]}
        self.steps.append({"wait_until": conditions, **allowed})
        return reply

    def load_save(self, slot=None):
        """From the title: loads the save of that slot, or the one that the menu offers first, and waits until the
        party stands on the map. Slot 0 is the automatic save."""
        done = {"load_save": True, **({} if slot is None else {"slot": slot})}
        self._pass_title("title_load")
        self._press("a", "title_load")
        self._choose_slot(slot)
        for _ in range(10):
            menu = self.state()["game"]["menu"]
            if menu == "load_yes":
                self._press("a", menu, wait=False)
                break
            if menu not in ("load_slots", "load_no"):
                raise ScenarioFailure(f"the save did not load: the menu is at '{menu}'")
            self._press("up" if menu == "load_no" else "a", menu)
        else:
            raise ScenarioFailure(f"the save did not load: the menu is at '{menu}'")
        self._await_play()
        return self._record(done)

    def new_game(self):
        """From the title: starts a new game and skips its opening, until the party stands on the first map."""
        self._pass_title("title_new_game")
        self._press("a", "title_new_game", wait=False)
        self._await_play()
        return self._record({"new_game": True})

    def skip_events(self):
        """Skips events, movies, messages and tutorials, until the party can move. Some parts cannot be skipped."""
        self._await_play()
        return self._record({"skip_events": True})

    def _record(self, step):
        """Instead of the presses that it took. They would not fit another run."""
        self.steps.append(step)
        return self.state()

    def _send(self, command, **options):
        """For steps that belong to a larger one, which records itself."""
        return self.request({"cmd": command, **options})

    def _press(self, button, menu, wait=True):
        """Presses the button until the menu has left that place, and returns the next one."""
        for _ in range(5):
            self._send("step", frames=8, buttons=[button])
            # A press can get lost while something moves
            game = self._send("step", frames=24)["game"]
            if game["menu"] != menu:
                if not wait:
                    return game["menu"]
                return self._await_menu()
        raise ScenarioFailure(f"the button {button} does nothing in the menu '{menu}'")

    def _await_menu(self):
        until = {"game.menu": {"ne": ""}}
        return self._send("wait_until", until=until, timeout_frames=20000)["game"]["menu"]

    def _pass_title(self, entry):
        """Up to that entry of the title's menu."""
        for _ in range(20):
            menu = self._await_menu()
            if menu == entry:
                return
            if menu in ("title_logo", "title_push"):
                self._press("a", menu)
            elif menu == "title_new_game" and self.state()["game"]["title_choice"] == 0:
                raise ScenarioFailure("there is no save to load: the title offers a new game first")
            elif menu in ("title_load", "title_new_game", "title_multiplayer"):
                self._press("right", menu)
            else:
                break
        raise ScenarioFailure(f"the title is at '{menu}' instead of '{entry}'")

    def _choose_slot(self, slot):
        """Puts the cursor on that slot, or on the first with a save, beginning with the one where the cursor is."""
        if slot is None:
            # The upper row of both pages, slot 0 on the last page, and the lower row
            slots = [self._read_slot()["save_slot"], *range(1, 5), *range(9, 13), 0, *range(5, 9), *range(13, 17)]
        else:
            slots = [slot]
        for number in slots:
            if self._go_to_slot(number)["save_slot_used"]:
                return
        raise ScenarioFailure("there is no save" + ("" if slot is None else f" in slot {slot}"))

    def _read_slot(self):
        return self._send("wait_until", until={"game.menu": "load_slots"}, timeout_frames=1200)["game"]

    def _go_to_slot(self, slot):
        """Slots 1 to 16 are on two pages with two rows of four. Slot 0 is alone on the last page."""
        def is_lower(number):
            return number != 0 and (number - 1) % 8 >= 4

        for _ in range(40):
            game = self._read_slot()
            current = game["save_slot"]
            if current == slot:
                return game
            # Slot 0 can be reached from both rows, but leads to the upper one
            change_row = 0 not in (slot, current) and is_lower(slot) != is_lower(current)
            self._send("step", frames=4, buttons=["down" if change_row else "right"])
            self._send("step", frames=20)
        raise ScenarioFailure(f"the cursor does not get to slot {slot}")

    def _await_play(self):
        ready = 0  # the scripts of a map may start something a few frames after it is there
        for _ in range(400):
            game = self._send("step", frames=30)["game"]
            ready = ready + 1 if game["busy"] == "" else 0
            if ready == 2:
                return
            if game["menu"] == "load_warning":
                raise ScenarioFailure("the game cannot load this save")
            # The buttons of the classic controller
            buttons = ()
            if game["busy"] in ("event", "movie") or game["task"] == "tutorial":
                buttons = ("a", "y")  # the first shows the hint, the second skips. Without a video "a" is enough
            elif game["busy"] == "tutorial":
                buttons = ("plus",)  # the small window over the play
            elif game["busy"] in ("message", "learn_result"):
                buttons = ("a",)
            elif game["menu"] == "save_slots":
                # A press that came as the event ended has opened it, if the party stands at a save point
                buttons = ("b",)
            for button in buttons:
                self._send("step", frames=6, buttons=[button])
                if self._send("step", frames=6)["game"]["busy"] != game["busy"]:
                    break
        raise ScenarioFailure(f"the play did not start: the game is busy with '{game['busy']}'")

    def jump(self, map=None, **options):
        """Goes to a map, named like "dg008_01", and waits until the party stands on it.

        Options are position, yaw in degrees, chapter and timeout_frames. Without a position it is the place where
        the map starts. On the same map, position and yaw only move the leader. Skips the events, messages and
        tutorials that a map may start with.
        """
        if "position" in options:
            options["position"] = list(options["position"])
        try:
            reply = self.request({"cmd": "jump", **({} if map is None else {"map": map}), **options})
        except RpcError as error:
            # The game skips what it can by itself. The rest waits for a button
            if not re.search(r"waiting for: (event|movie|message|tutorial|learn_result)$", error.reply["error"]):
                raise
            self._await_play()
            reply = self.state()
            if map is not None and reply["game"]["map"] != map:
                raise ScenarioFailure(f"the story of {map} went on to {reply['game']['map']}") from None
            place = {k: v for k, v in options.items() if k in ("position", "yaw")}
            if place:
                reply = self._send("jump", **place)
        allowed = {k: v for k, v in options.items() if k in STEP_KEYS["jump"]}
        self.steps.append({"jump": reply["game"]["map"] if map is None else map, **allowed})
        return reply

    def set_chapter(self, value):
        """Act * 100000 + chapter * 1000 + step. What is on the map already stays: use jump(chapter=...) for that."""
        reply = self.request({"cmd": "set_chapter", "value": value})
        self.steps.append({"set_chapter": value})
        return reply

    def play_event(self, event, **options):
        """Plays a scene of the story, by its number or the name of its file, and waits until it starts.

        The movies are such events too. Options are point, a place of the map, and timeout_frames.
        """
        reply = self.request({"cmd": "play_event", "event": event, **options})
        allowed = {k: v for k, v in options.items() if k in STEP_KEYS["play_event"]}
        self.steps.append({"play_event": event, **allowed})
        return reply

    def get_config(self):
        """All settings by their names in tns.ini, as texts."""
        return self.request({"cmd": "get_config"})["config"]

    def set_config(self, settings):
        """Changes settings while the game runs. `settings` is like {"aspect": "auto"}."""
        reply = None
        for key, value in settings.items():
            reply = self.request({"cmd": "set_config", "key": key, "value": value})
        self.steps.append({"set_config": dict(settings)})
        return reply

    def check(self, conditions):
        """Raises ScenarioFailure unless the state meets the conditions."""
        state = self.state()
        check_conditions(state, conditions)
        self.steps.append({"assert": conditions})
        return state

    def _make_name(self, kind, path):
        """For a step of this kind, from its file. No two have the same."""
        base = re.sub(r"[^A-Za-z0-9_-]+", "_", path.stem).lstrip("_-") or kind
        used = {step[kind] for step in self.steps if kind in step}
        name = base
        suffix = 2
        while name in used:
            name = f"{base}_{suffix}"
            suffix += 1
        return name

    def screenshot(self, path, **options):
        path = Path(path).resolve()
        reply = self.request({"cmd": "screenshot", "path": str(path), **options})
        name = self._make_name("screenshot", path)
        allowed = {k: (list(v) if isinstance(v, tuple) else v)
                   for k, v in options.items() if k in STEP_KEYS["screenshot"]}
        self.steps.append({"screenshot": name, **allowed})
        return reply

    def start_recording(self, path, **options):
        """Records the picture into an MP4 file. Options are height, quality ("normal" or "high") and sound.

        Without sound the video has the speed of the Wii however fast the game runs, and leaves out the
        time between two commands. With sound it shows what a player would see, so use realtime=True.
        """
        path = Path(path).resolve()
        reply = self.request({"cmd": "record_start", "path": str(path), **options})
        name = self._make_name("record_start", path)
        allowed = {k: v for k, v in options.items() if k in STEP_KEYS["record_start"]}
        self.steps.append({"record_start": name, **allowed})
        return reply

    def stop_recording(self):
        """Returns once the file is complete. Its path, seconds, pictures and lost are in ["recording"]."""
        try:
            reply = self.request({"cmd": "record_stop"})
        except RpcError:
            # There is no video, so its start does not belong into a scenario either
            starts = [i for i, step in enumerate(self.steps) if "record_start" in step]
            stops = [i for i, step in enumerate(self.steps) if "record_stop" in step]
            if len(starts) > len(stops):
                del self.steps[starts[-1]]
            raise
        self.steps.append({"record_stop": True})
        return reply

    def export(self, path, name=None, description=""):
        """Writes all that was done so far as a scenario."""
        default_name = re.sub(r"[^A-Za-z0-9_-]+", "_", Path(path).stem).lstrip("_-") or "scenario"
        scenario = {"name": name or default_name,
                    "description": description, "steps": self.steps}
        changed = {k: v for k, v in self._config.items() if DEFAULT_CONFIG.get(k) != v}
        if changed:
            scenario["config"] = changed
        validate(scenario)
        # A line for each step
        head = {k: v for k, v in scenario.items() if k != "steps"}
        text = json.dumps(head, indent=2)[:-2] + ',\n  "steps": [\n    '
        text += ",\n    ".join(json.dumps(step) for step in self.steps) + "\n  ]\n}\n"
        Path(path).write_text(text, encoding="utf-8")

    def quit(self):
        """Ends the game. Raises ScenarioFailure if it does not end cleanly."""
        self.request({"cmd": "quit"})
        try:
            code = self._process.wait(30)
        except subprocess.TimeoutExpired:
            raise ScenarioFailure("the game did not end after quit\n" + self.log_tail()) from None
        if code != 0:
            raise ScenarioFailure(f"the game ended with code {code}\n{self.log_tail()}")

    def close(self):
        if self._socket is not None:
            self._socket.close()
            self._socket = None
        if self._process is not None and self._process.poll() is None:
            self._process.kill()
            self._process.wait()
        self._directory.cleanup()

    def __enter__(self):
        return self

    def __exit__(self, *_):
        self.close()


# ---------------------------------------------------------------------------
# Conditions, with the same meaning as in test_rpc.cpp
# ---------------------------------------------------------------------------

OPERATORS = {
    "eq": lambda a, b: is_same(a, b),
    "ne": lambda a, b: not is_same(a, b),
    "lt": lambda a, b: a < b,
    "le": lambda a, b: a <= b,
    "gt": lambda a, b: a > b,
    "ge": lambda a, b: a >= b,
}


def is_same(a, b):
    # In Python True == 1
    return isinstance(a, bool) == isinstance(b, bool) and a == b


def find_value(state, path):
    value = state
    for part in path.split("."):
        if isinstance(value, list) and part.isdigit() and int(part) < len(value):
            value = value[int(part)]
        elif isinstance(value, dict) and part in value:
            value = value[part]
        else:
            raise ScenarioFailure(f"the state has no '{path}'")
    return value


def check_conditions(state, conditions):
    failed = []
    for path, condition in conditions.items():
        value = find_value(state, path)
        tests = condition if isinstance(condition, dict) else {"eq": condition}
        for operator, operand in tests.items():
            try:
                met = OPERATORS[operator](value, operand)
            except TypeError:
                raise ScenarioFailure(f"cannot compare {path} with '{operator}'") from None
            if not met:
                failed.append(f"{path} is {json.dumps(value)}, not {operator} {json.dumps(operand)}")
    if failed:
        raise ScenarioFailure("; ".join(failed))


# ---------------------------------------------------------------------------
# Pictures
# ---------------------------------------------------------------------------


def import_image_modules():
    try:
        import numpy
        from PIL import Image
    except ImportError as error:
        raise ScenarioFailure(f"comparing or checking pictures (golden, max_black) needs numpy and Pillow: {error}") from None
    return numpy, Image


def box_mean(np, image, size):
    """The mean of each size x size window that lies in the picture."""
    total = np.pad(image, ((1, 0), (1, 0))).cumsum(0).cumsum(1)
    return (total[size:, size:] - total[:-size, size:] - total[size:, :-size]
            + total[:-size, :-size]) / (size * size)


def compute_ssim(np, a, b, size=7):
    """The mean and the map of the structural similarity of two gray pictures from 0 to 255."""
    c1, c2 = (0.01 * 255) ** 2, (0.03 * 255) ** 2
    mean_a, mean_b = box_mean(np, a, size), box_mean(np, b, size)
    var_a = box_mean(np, a * a, size) - mean_a ** 2
    var_b = box_mean(np, b * b, size) - mean_b ** 2
    covariance = box_mean(np, a * b, size) - mean_a * mean_b
    result = ((2 * mean_a * mean_b + c1) * (2 * covariance + c2)
              / ((mean_a ** 2 + mean_b ** 2 + c1) * (var_a + var_b + c2)))
    return float(result.mean()), result


def compare_pictures(actual_path, golden_path, diff_path, min_ssim, region=(0, 0, 1, 1)):
    np, Image = import_image_modules()
    with Image.open(actual_path) as image:
        actual = np.asarray(image.convert("L"), dtype=np.float64)
    with Image.open(golden_path) as image:
        golden = np.asarray(image.convert("L"), dtype=np.float64)
    if actual.shape != golden.shape:
        raise ScenarioFailure(
            f"the picture is {actual.shape[1]}x{actual.shape[0]}, but {golden_path} is "
            f"{golden.shape[1]}x{golden.shape[0]}")
    height, width = golden.shape
    left, top, right, bottom = region
    crop = (slice(round(top * height), round(bottom * height)),
            slice(round(left * width), round(right * width)))
    if min(golden[crop].shape) < 7:
        raise ScenarioFailure(f"the region {list(region)} is smaller than 7 pixels")
    ssim, ssim_map = compute_ssim(np, actual[crop], golden[crop])
    if ssim < min_ssim:
        # Bright where they differ
        diff = (255 * (1 - ssim_map.clip(0, 1))).astype(np.uint8)
        Image.fromarray(diff).save(diff_path)
        raise ScenarioFailure(f"SSIM {ssim:.4f} < {min_ssim} for {actual_path}; see {diff_path}")
    return ssim


def compute_black(path, region=(0, 0, 1, 1)):
    """How much of the region is black, from 0 to 1: what nothing is drawn on."""
    np, Image = import_image_modules()
    with Image.open(path) as image:
        picture = np.asarray(image.convert("RGB"))
    height, width = picture.shape[:2]
    left, top, right, bottom = region
    crop = picture[round(top * height):round(bottom * height), round(left * width):round(right * width)]
    if crop.size == 0:
        raise ScenarioFailure(f"the region {list(region)} is empty")
    return float((crop.max(axis=2) == 0).mean())


# ---------------------------------------------------------------------------
# Scenarios
# ---------------------------------------------------------------------------


def expect(condition, message):
    if not condition:
        raise ScenarioError(message)


def is_name(value):
    return isinstance(value, str) and NAME.fullmatch(value) is not None


def is_number(value):
    return isinstance(value, (int, float)) and not isinstance(value, bool)


def is_frame_count(value):
    return isinstance(value, int) and not isinstance(value, bool) and value > 0


def is_whole(value, least, most):
    return isinstance(value, int) and not isinstance(value, bool) and least <= value <= most


def validate(scenario):
    """The buttons and the names in conditions are left to the game, which knows them."""
    expect(isinstance(scenario, dict), "a scenario has to be an object")
    unknown = set(scenario) - SCENARIO_KEYS
    expect(not unknown, f"unknown keys {sorted(unknown)}")
    expect(is_name(scenario.get("name")), "name may only have letters, digits, _ and -")
    expect(isinstance(scenario.get("config", {}), dict), "config has to be an object")
    expect(is_number(scenario.get("timeout_seconds", 1)) and scenario.get("timeout_seconds", 1) > 0,
           "timeout_seconds has to be a positive number")
    save = scenario.get("save")
    expect(save is None or (isinstance(save, str) and save and not Path(save).is_absolute()
                            and ".." not in Path(save).parts),
           "save has to be a path below the --saves directory")
    steps = scenario.get("steps")
    expect(isinstance(steps, list) and steps, "steps has to be a list that is not empty")

    screenshots = set()
    videos = set()
    recording = False
    for number, step in enumerate(steps, 1):
        where = f"step {number}"
        expect(isinstance(step, dict), f"{where} has to be an object")
        kinds = [kind for kind in STEP_KEYS if kind in step]
        expect(len(kinds) == 1, f"{where} needs one of {', '.join(STEP_KEYS)}")
        kind = kinds[0]
        unknown = set(step) - STEP_KEYS[kind] - {kind, "comment"}
        expect(not unknown, f"{where}: unknown keys {sorted(unknown)}")
        value = step[kind]
        expect(is_frame_count(step.get("timeout_frames", 1)), f"{where}: bad timeout_frames")
        if kind == "step":
            expect(is_frame_count(value), f"{where}: step has to be a number of frames")
        elif kind == "screenshot":
            expect(is_name(value), f"{where}: bad name of a screenshot")
            expect(value not in screenshots, f"{where}: there already is a screenshot {value}")
            screenshots.add(value)
            expect(isinstance(step.get("golden", False), bool), f"{where}: golden is true or false")
            expect(is_number(step.get("min_ssim", 1)), f"{where}: bad min_ssim")
            black = step.get("max_black", 1)
            expect(is_number(black) and 0 <= black <= 1, f"{where}: max_black has to be from 0 to 1")
            region = step.get("region", [0, 0, 1, 1])
            expect(isinstance(region, list) and len(region) == 4 and all(map(is_number, region))
                   and 0 <= region[0] < region[2] <= 1 and 0 <= region[1] < region[3] <= 1,
                   f"{where}: region has to be [left, top, right, bottom], from 0 to 1")
        elif kind == "record_start":
            expect(is_name(value), f"{where}: bad name of a video")
            expect(value not in videos, f"{where}: there already is a video {value}")
            expect(not recording, f"{where}: the last video has not ended")
            videos.add(value)
            recording = True
            expect(is_whole(step.get("height", 720), 64, 2304),
                   f"{where}: height has to be a whole number from 64 to 2304")
            expect(step.get("quality", "high") in ("normal", "high"), f"{where}: quality is normal or high")
            expect(isinstance(step.get("sound", False), bool), f"{where}: sound is true or false")
        elif kind == "record_stop":
            expect(value is True, f"{where}: record_stop has to be true")
            expect(recording, f"{where}: there is no video to stop")
            recording = False
        elif kind == "jump":
            expect(isinstance(value, str) and MAP.fullmatch(value), f"{where}: jump needs a map like dg008_01")
            position = step.get("position", [0, 0, 0])
            expect(isinstance(position, list) and len(position) == 3 and all(map(is_number, position)),
                   f"{where}: position has to be [x, y, z]")
            expect(is_number(step.get("yaw", 0)), f"{where}: bad yaw")
            expect(is_whole(step.get("chapter", 1), 1, MAX_CHAPTER), f"{where}: bad chapter")
        elif kind == "set_chapter":
            expect(is_whole(value, 1, MAX_CHAPTER),
                   f"{where}: set_chapter has to be a whole number from 1 to {MAX_CHAPTER}")
        elif kind == "play_event":
            expect(is_whole(value, 1, 99999) or (isinstance(value, str) and value),
                   f"{where}: play_event needs the number or the name of an event")
            expect(is_whole(step.get("point", 0), 0, MAX_CHAPTER), f"{where}: bad point")
        elif kind in ("load_save", "new_game", "skip_events"):
            expect(value is True, f"{where}: {kind} has to be true")
            expect(is_whole(step.get("slot", 0), 0, SAVE_SLOTS - 1),
                   f"{where}: slot has to be a whole number from 0 to {SAVE_SLOTS - 1}")
        elif kind == "set_config":
            expect(isinstance(value, dict) and value
                   and all(isinstance(setting, str) for setting in value.values()),
                   f"{where}: set_config needs settings, whose values are strings")
        else:
            expect(isinstance(value, dict) and value, f"{where}: {kind} needs conditions")
            for condition in value.values():
                if isinstance(condition, dict):
                    expect(condition and set(condition) <= set(OPERATORS),
                           f"{where}: the operators are {', '.join(OPERATORS)}")
    expect(not recording, "the last video has no record_stop")


def load_scenario(path):
    try:
        scenario = json.loads(Path(path).read_text(encoding="utf-8"))
        validate(scenario)
    except (OSError, ValueError, ScenarioError) as error:
        raise ScenarioError(f"{path}: {error}") from None
    return scenario


def take_screenshot(game, step, scenario, args, output):
    name = step["screenshot"]
    path = output / f"{name}.png"
    options = {"timeout_frames": step["timeout_frames"]} if "timeout_frames" in step else {}
    game.screenshot(path, **options)
    if "max_black" in step:
        black = compute_black(path, step.get("region", (0, 0, 1, 1)))
        if black > step["max_black"]:
            raise ScenarioFailure(f"{black:.1%} of the region of {path} are black, more than {step['max_black']:.1%}")
    if not step.get("golden"):
        return f"saved {path}"
    if args.goldens is None:
        args.skipped_goldens += 1
        return f"saved {path}, NOT COMPARED: no --goldens"
    golden = Path(args.goldens) / scenario["name"] / f"{name}.png"
    if args.update_goldens:
        golden.parent.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(path, golden)
        return f"new golden {golden}"
    if not golden.is_file():
        raise ScenarioFailure(f"there is no golden {golden}; --update-goldens makes it")
    ssim = compare_pictures(path, golden, output / f"{name}_diff.png",
                            step.get("min_ssim", DEFAULT_MIN_SSIM), step.get("region", (0, 0, 1, 1)))
    return f"SSIM {ssim:.4f}"


def run_step(game, step, scenario, args, output):
    if "step" in step:
        controls = {k: step[k] for k in STEP_KEYS["step"] if k in step}
        return f"frame {game.step(step['step'], **controls)['frame']}"
    if "wait_until" in step:
        options = {"timeout_frames": step["timeout_frames"]} if "timeout_frames" in step else {}
        return f"frame {game.wait_until(step['wait_until'], **options)['frame']}"
    if "assert" in step:
        return f"holds at frame {game.check(step['assert'])['frame']}"
    if "set_config" in step:
        return f"done at frame {game.set_config(step['set_config'])['frame']}"
    options = {k: v for k, v in step.items() if k in ("position", "yaw", "chapter", "point", "slot", "timeout_frames")}
    if "jump" in step:
        return f"there at frame {game.jump(step['jump'], **options)['frame']}"
    if "set_chapter" in step:
        return f"done at frame {game.set_chapter(step['set_chapter'])['frame']}"
    if "play_event" in step:
        return f"plays at frame {game.play_event(step['play_event'], **options)['frame']}"
    if "load_save" in step:
        return f"loaded at frame {game.load_save(**options)['frame']}"
    if "new_game" in step:
        return f"started at frame {game.new_game()['frame']}"
    if "skip_events" in step:
        return f"over at frame {game.skip_events()['frame']}"
    if "record_start" in step:
        path = output / f"{step['record_start']}.mp4"
        game.start_recording(path, **{k: step[k] for k in STEP_KEYS["record_start"] if k in step})
        return f"to {path}"
    if "record_stop" in step:
        video = game.stop_recording()["recording"]
        return f"saved {video['seconds']:.1f} s, {video['pictures']} pictures, {video['lost']} lost"
    return take_screenshot(game, step, scenario, args, output)


def run_scenario(scenario, args):
    output = Path(args.output).resolve() / scenario["name"]
    output.mkdir(parents=True, exist_ok=True)
    save = None
    if scenario.get("save"):
        if args.saves is None:
            raise ScenarioFailure("the scenario starts from a save, which needs --saves")
        save = Path(args.saves) / scenario["save"]
        if not save.is_dir():
            raise ScenarioFailure(f"there is no directory {save}")

    with Session(args.binary, args.disc, scenario.get("config"), save, args.realtime,
                 scenario.get("timeout_seconds", DEFAULT_TIMEOUT), output / "game.log") as game:
        for number, step in enumerate(scenario["steps"], 1):
            kind = next(kind for kind in STEP_KEYS if kind in step)
            label = f"{number}. {kind} {json.dumps(step[kind])}"
            try:
                print(f"  {label}: {run_step(game, step, scenario, args, output)}", flush=True)
            except RpcError as error:
                state = {k: v for k, v in error.reply.items() if k not in ("ok", "error")}
                raise ScenarioFailure(f"{label}: {error}\n    state: {json.dumps(state)}") from None
            except ScenarioFailure as error:
                raise ScenarioFailure(f"{label}: {error}") from None
        game.quit()


# ---------------------------------------------------------------------------
# Writing a scenario
# ---------------------------------------------------------------------------


def record(args):
    """Passes requests from stdin on to the game and replies to stdout, then writes the scenario.

    Besides the game's own commands there are {"cmd": "assert", "that": {...}}, load_save, new_game and
    skip_events. Only what succeeds is recorded.
    """
    with Session(args.binary, args.disc, realtime=args.realtime) as game:
        print(json.dumps(game.state()), flush=True)
        try:
            for line in sys.stdin:
                if not line.strip():
                    continue
                try:
                    request = json.loads(line)
                    expect(isinstance(request, dict), "not an object")
                    command = request.pop("cmd", None)
                    if command == "quit":
                        break
                    if command == "step":
                        reply = game.step(request.pop("frames", 1), **request)
                    elif command == "wait_until":
                        reply = game.wait_until(request.pop("until", None), **request)
                    elif command == "screenshot":
                        reply = game.screenshot(request.pop("path"), **request)
                    elif command == "record_start":
                        reply = game.start_recording(request.pop("path"), **request)
                    elif command == "record_stop":
                        reply = game.stop_recording()
                    elif command == "assert":
                        reply = game.check(request.pop("that"))
                    elif command == "set_config":
                        reply = game.set_config({request["key"]: request["value"]})
                    elif command == "jump":
                        reply = game.jump(request.pop("map", None), **request)
                    elif command == "set_chapter":
                        reply = game.set_chapter(request.pop("value"))
                    elif command == "play_event":
                        reply = game.play_event(request.pop("event"), **request)
                    elif command == "load_save":
                        reply = game.load_save(**request)
                    elif command == "new_game":
                        reply = game.new_game()
                    elif command == "skip_events":
                        reply = game.skip_events()
                    else:
                        reply = game.request({"cmd": command, **request})
                except RpcError as error:
                    reply = error.reply
                except (ScenarioFailure, ScenarioError, ValueError, KeyError, TypeError,
                        AttributeError) as error:
                    reply = {"ok": False, "error": f"{type(error).__name__}: {error}"}
                    if game._process.poll() is not None:
                        print(json.dumps(reply), flush=True)
                        return 1
                print(json.dumps(reply), flush=True)
        finally:
            # Also after a crash: the steps up to it are what reproduces it
            if game.steps:
                game.export(args.record)
                print(f"wrote {args.record}: {len(game.steps)} steps", file=sys.stderr)
            else:
                print("nothing to record", file=sys.stderr)
        game.quit()
    return 0


def main():
    parser = argparse.ArgumentParser(description=__doc__,
                                     formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("scenarios", nargs="*", metavar="scenario.json",
                        help="default: all next to this script")
    parser.add_argument("--binary", help="the TheNextStory executable, built with TNS_HAS_TEST_RPC=1")
    parser.add_argument("--disc", default=os.environ.get("TNS_DISC_IMAGE"),
                        help="disc image; default: TNS_DISC_IMAGE")
    parser.add_argument("--goldens", help="directory with <scenario>/<screenshot>.png")
    parser.add_argument("--update-goldens", action="store_true",
                        help="replace the goldens instead of comparing with them")
    parser.add_argument("--saves", help="directory that the saves of scenarios are in")
    parser.add_argument("--output", default=str(HERE.parents[1] / "build" / "scenario_output"),
                        help="directory for logs and screenshots; default: %(default)s")
    parser.add_argument("--realtime", action="store_true",
                        help="run at the speed of the Wii instead of as fast as possible")
    parser.add_argument("--record", metavar="scenario.json",
                        help="control the game with JSON lines on stdin and write them as a scenario")
    parser.add_argument("--check", action="store_true",
                        help="only check the scenario files, without the game")
    args = parser.parse_args()
    args.skipped_goldens = 0
    if not args.check and not args.binary:
        parser.error("--binary is missing")
    if args.binary and not Path(args.binary).is_file():
        parser.error(f"there is no {args.binary}")
    if args.disc and not Path(args.disc).is_file():
        parser.error(f"there is no {args.disc}")
    if args.update_goldens and not args.goldens:
        parser.error("--update-goldens needs --goldens")
    if args.record:
        if args.scenarios:
            parser.error("--record takes no scenarios to run")
        return record(args)

    try:
        paths = args.scenarios or sorted(HERE.glob("*.json"))
        scenarios = [load_scenario(path) for path in paths]
        names = [scenario["name"] for scenario in scenarios]
        expect(scenarios, "there are no scenarios")
        expect(len(set(names)) == len(names), "two scenarios have the same name")
    except ScenarioError as error:
        print(error, file=sys.stderr)
        return 2
    if args.check:
        print(f"{len(scenarios)} scenarios are valid")
        return 0

    failed = []
    for scenario in scenarios:
        print(scenario["name"], flush=True)
        start = time.monotonic()
        try:
            run_scenario(scenario, args)
            print(f"  PASSED in {time.monotonic() - start:.1f} s", flush=True)
        except ScenarioFailure as error:
            failed.append(scenario["name"])
            print(f"  FAILED: {error}", flush=True)
    print(f"{len(scenarios) - len(failed)} of {len(scenarios)} scenarios passed"
          + (f"; failed: {', '.join(failed)}" if failed else "")
          + (f"; {args.skipped_goldens} pictures not compared" if args.skipped_goldens else ""))
    return 1 if failed else 0


if __name__ == "__main__":
    sys.exit(main())
