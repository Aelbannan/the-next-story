#!/usr/bin/env python3
"""Runs scenarios against The Next Story through its --test-rpc interface. See README.md.

    run_scenarios.py --binary <TheNextStory> --disc <game.rvz> [scenario.json ...]
    run_scenarios.py --binary <TheNextStory> --disc <game.rvz> --record new_scenario.json

Needs Python 3.9. Comparing pictures also needs numpy and Pillow.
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
LISTENING = re.compile(r"\[test_rpc\] listening on 127\.0\.0\.1:(\d+)")

DEFAULT_MIN_SSIM = 0.95
DEFAULT_TIMEOUT = 300  # seconds for one command, however many frames it takes

# What the player has set must not change the result
DEFAULT_CONFIG = {
    "fullscreen": "false",
    "res_scale": "1",
    "aspect": "vanilla",
    "vsync": "false",
    "controller": "classic",
    "mute": "true",
}

INPUT_KEYS = {"buttons", "lstick", "rstick"}
STEP_KEYS = {
    "step": INPUT_KEYS,
    "wait_until": {"timeout_frames"},
    "assert": set(),
    "screenshot": {"golden", "min_ssim", "region", "timeout_frames"},
    "set_config": set(),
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
        """`controls` are buttons, lstick and rstick. They are held for all of the frames."""
        reply = self.request({"cmd": "step", "frames": frames, **controls})
        allowed = {k: v for k, v in controls.items() if k in STEP_KEYS["step"]}
        self.steps.append({"step": frames, **allowed})
        return reply

    def wait_until(self, conditions, **options):
        reply = self.request({"cmd": "wait_until", "until": conditions, **options})
        allowed = {k: v for k, v in options.items() if k in STEP_KEYS["wait_until"]}
        self.steps.append({"wait_until": conditions, **allowed})
        return reply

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
        if not isinstance(value, dict) or part not in value:
            raise ScenarioFailure(f"the state has no '{path}'")
        value = value[part]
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
        raise ScenarioFailure(f"comparing pictures needs numpy and Pillow: {error}") from None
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
            region = step.get("region", [0, 0, 1, 1])
            expect(isinstance(region, list) and len(region) == 4 and all(map(is_number, region))
                   and 0 <= region[0] < region[2] <= 1 and 0 <= region[1] < region[3] <= 1,
                   f"{where}: region has to be [left, top, right, bottom], from 0 to 1")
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
        controls = {k: step[k] for k in INPUT_KEYS if k in step}
        return f"frame {game.step(step['step'], **controls)['frame']}"
    if "wait_until" in step:
        options = {"timeout_frames": step["timeout_frames"]} if "timeout_frames" in step else {}
        return f"frame {game.wait_until(step['wait_until'], **options)['frame']}"
    if "assert" in step:
        return f"holds at frame {game.check(step['assert'])['frame']}"
    if "set_config" in step:
        return f"done at frame {game.set_config(step['set_config'])['frame']}"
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

    Besides the game's own commands there is {"cmd": "assert", "that": {...}}. Only what succeeds is
    recorded.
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
                    elif command == "assert":
                        reply = game.check(request.pop("that"))
                    elif command == "set_config":
                        reply = game.set_config({request["key"]: request["value"]})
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
