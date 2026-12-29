#!/usr/bin/env python3
"""Keeps one game open and runs pieces of Python in it, so that a new try does not need a new start.

    python tests/scenarios/live.py start --binary <TheNextStory> --disc game.rvz [--save <directory>]
    python tests/scenarios/live.py run <<'END'
    game.step(8, buttons=["a"])
    game.screenshot("title.png")
    END
    python tests/scenarios/live.py stop

`run` takes the code from stdin and prints what it prints. `game` is the Session of run_scenarios.py, and `compare`
is below. Variables and functions stay for the next `run`. An error ends the piece of code, not the game.

With --save the game loads the save and is ready on its map, otherwise it waits in the title.
The game ends by itself after 30 minutes without a `run`.
"""

import argparse
import contextlib
import hmac
import io
import json
import os
import queue
import secrets
import socket
import subprocess
import sys
import tempfile
import threading
import time
import traceback
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE))

from run_scenarios import NAME, RpcError, ScenarioFailure, Session  # noqa: E402

IDLE_SECONDS = 30 * 60
START_SECONDS = 180
STOP_SECONDS = 30


def get_directory():
    """For a file per game, only for this user: it has the token, and whoever has that can run code."""
    if os.name == "nt":
        directory = Path(tempfile.gettempdir()) / "tns-live"  # in the profile of the user
        directory.mkdir(exist_ok=True)
        return directory
    directory = Path("/tmp") / f"tns-live-{os.getuid()}"
    directory.mkdir(mode=0o700, exist_ok=True)
    info = directory.lstat()
    if directory.is_symlink() or info.st_uid != os.getuid() or info.st_mode & 0o077:
        sys.exit(f"{directory} has to be a directory that only you can use")
    return directory


def compare(game, settings_off, settings_on, directory, name="compare", settle=8, warm_up=60):
    """Takes pictures of the same place with two sets of settings, and measures only what the settings change.

    Each set is taken twice. What differs between two pictures of the same set, like grass or a character that
    breathes, moves by itself and is left out. Writes <name>_off.png, <name>_on.png and <name>_diff.png (ten times
    as strong), and returns the shares in percent: `still`, and of these the pixels that changed by more than 4 and
    16 of 255.
    """
    import numpy as np
    from PIL import Image

    directory = Path(directory)
    directory.mkdir(parents=True, exist_ok=True)

    def take(settings, suffix):
        game.set_config(settings)
        game.step(settle)
        path = directory / f"{name}_{suffix}.png"
        game.screenshot(path)
        with Image.open(path) as image:
            return np.asarray(image.convert("RGB")).astype(int)

    def differ(a, b):
        return np.abs(a - b).max(axis=2)

    # Shaders and textures that only one of them needs
    for settings in (settings_on, settings_off):
        game.set_config(settings)
        game.step(warm_up)
    off_again, off = take(settings_off, "off_again"), take(settings_off, "off")
    on, on_again = take(settings_on, "on"), take(settings_on, "on_again")
    if max(off.max(), on.max()) < 16:
        raise ScenarioFailure("the pictures are black, so they say nothing")
    still = (differ(off_again, off) <= 2) & (differ(on, on_again) <= 2)
    change = differ(off, on) * still
    Image.fromarray(np.clip(change * 10, 0, 255).astype("uint8")).save(directory / f"{name}_diff.png")
    for suffix in ("off_again", "on_again"):
        (directory / f"{name}_{suffix}.png").unlink()
    count = max(int(still.sum()), 1)
    return {"still": round(100 * float(still.mean()), 1),
            "over_4": round(100 * int((change > 4).sum()) / count, 2),
            "over_16": round(100 * int((change > 16).sum()) / count, 2)}


# ---------------------------------------------------------------------------
# The connection: one request, then one reply, each up to the end of its direction
# ---------------------------------------------------------------------------


def read_all(connection):
    data = b""
    while part := connection.recv(65536):
        data += part
    return data.decode()


def read_info(name):
    """The port and the token of the process that has the game, and whether the game is ready. Or None."""
    try:
        return json.loads((get_directory() / f"{name}.json").read_text(encoding="utf-8"))
    except (OSError, ValueError):
        return None


def send(info, command, code=""):
    """The reply. Raises OSError if nobody is there."""
    with socket.create_connection(("127.0.0.1", info["port"]), timeout=5) as connection:
        connection.settimeout(None)  # the code may take long
        connection.sendall(json.dumps({"token": info["token"], "command": command, "code": code}).encode())
        connection.shutdown(socket.SHUT_WR)
        return read_all(connection)


def is_open(info):
    try:
        return info is not None and send(info, "ping") == "ok"
    except OSError:
        return False


class Listener:
    """Takes the requests on a thread of its own, so that `stop` also works while code runs."""

    def __init__(self, name, token):
        self.jobs = queue.Queue()  # connections and the code from them
        self.is_stopping = threading.Event()
        self.game = None
        self._token = token
        self._info = {"token": token, "ready": False}
        self._path = get_directory() / f"{name}.json"
        self._server = socket.create_server(("127.0.0.1", 0))
        self._info["port"] = self._server.getsockname()[1]
        threading.Thread(target=self._accept, daemon=True).start()
        try:
            self._write(os.O_EXCL)
        except FileExistsError:
            sys.exit(f"the game '{name}' is already open: use it, stop it, or choose another --name")

    def _write(self, flag=os.O_TRUNC):
        with open(os.open(self._path, os.O_CREAT | os.O_WRONLY | flag, 0o600), "w", encoding="utf-8") as file:
            json.dump(self._info, file)

    def set_ready(self):
        self._info["ready"] = True
        self._write()

    def close(self):
        self._path.unlink(missing_ok=True)
        self._server.close()

    def _accept(self):
        while True:
            try:
                client, _ = self._server.accept()
            except OSError:
                return
            try:
                client.settimeout(10)
                request = json.loads(read_all(client))
                if not hmac.compare_digest(str(request["token"]), self._token):
                    client.close()
                elif request["command"] == "run":
                    self.jobs.put((client, request["code"]))
                else:
                    if request["command"] == "stop":
                        self.stop()
                    client.sendall(b"ok")
                    client.close()
            except (OSError, ValueError, KeyError, TypeError):
                client.close()

    def stop(self):
        self.is_stopping.set()
        if self.game is not None and self.game._process.poll() is None:
            self.game._process.kill()  # ends code that waits for it


def serve(args):
    """The process that has the game. Returns once the game has ended, or after a long time without a `run`."""
    info = read_info(args.name)
    if info is not None and not is_open(info):
        (get_directory() / f"{args.name}.json").unlink(missing_ok=True)  # of a process that was killed
    listener = Listener(args.name, os.environ.pop("TNS_LIVE_TOKEN", "") or secrets.token_hex(16))
    try:
        config = dict(setting.split("=", 1) for setting in args.config)
        with Session(args.binary, args.disc, config, args.save, args.realtime) as game:
            listener.game = game
            if listener.is_stopping.is_set():
                return
            if args.save:
                game.load_save()
            else:
                game.wait_until({"game.title_screen": True}, timeout_frames=20000)
            names = {"game": game, "compare": compare, "Path": Path, "RpcError": RpcError}
            listener.set_ready()
            idle_since = time.monotonic()
            while (not listener.is_stopping.is_set() and game._process.poll() is None
                   and time.monotonic() - idle_since < IDLE_SECONDS):
                try:
                    client, code = listener.jobs.get(timeout=0.5)
                except queue.Empty:
                    continue
                with client:
                    try:
                        client.sendall(run_code(code, names).encode())
                    except OSError:
                        pass  # the other side is gone
                idle_since = time.monotonic()
    finally:
        listener.close()


def run_code(code, names):
    """What it printed, after a first line with "ok" or "failed"."""
    output = io.StringIO()
    result = "ok"
    with contextlib.redirect_stdout(output), contextlib.redirect_stderr(output):
        try:
            exec(compile(code, "<run>", "exec"), names)
        except (Exception, SystemExit, KeyboardInterrupt):
            result = "failed"
            traceback.print_exc()
    return f"{result}\n{output.getvalue()}"


def start(args):
    if is_open(read_info(args.name)):
        sys.exit(f"the game '{args.name}' is already open: use it, stop it, or choose another --name")
    log = get_directory() / f"{args.name}.{os.getpid()}.log"
    token = secrets.token_hex(16)
    options = ({"creationflags": subprocess.CREATE_NEW_PROCESS_GROUP | subprocess.CREATE_NO_WINDOW}
               if os.name == "nt" else {"start_new_session": True})
    with open(log, "wb") as output:
        server = subprocess.Popen([sys.executable, str(Path(__file__).resolve()), "serve", *sys.argv[2:]],
                                  stdin=subprocess.DEVNULL, stdout=output, stderr=subprocess.STDOUT,
                                  env={**os.environ, "TNS_LIVE_TOKEN": token}, **options)
    is_ready = False
    try:
        deadline = time.monotonic() + START_SECONDS
        while server.poll() is None and time.monotonic() < deadline:
            info = read_info(args.name)
            if info is not None and info["token"] == token and info["ready"]:
                is_ready = True
                print(f"the game '{args.name}' is open")
                return 0
            time.sleep(0.1)
        if server.poll() is None:
            sys.exit(f"the game took longer than {START_SECONDS} seconds to start")
        sys.exit(log.read_text(encoding="utf-8", errors="replace").strip() or "the game ended")
    finally:
        if not is_ready and server.poll() is None:
            info = read_info(args.name)
            with contextlib.suppress(OSError):
                if info is not None and info["token"] == token:
                    send(info, "stop")
            try:
                server.wait(STOP_SECONDS)
            except subprocess.TimeoutExpired:
                server.kill()
        with contextlib.suppress(OSError):  # Windows keeps it while the server has it open
            log.unlink()


def stop(args):
    """Also while a `run` is still busy."""
    info = read_info(args.name)
    if not is_open(info):
        sys.exit(f"there is no open game '{args.name}'")
    send(info, "stop")
    deadline = time.monotonic() + STOP_SECONDS
    while is_open(info):
        if time.monotonic() > deadline:
            sys.exit(f"the game '{args.name}' did not end")
        time.sleep(0.1)
    print(f"the game '{args.name}' has ended")
    return 0


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    commands = parser.add_subparsers(dest="command", required=True)
    for command in ("start", "serve", "run", "stop"):
        options = commands.add_parser(command)
        options.add_argument("--name", default="game", help="for several games at once")
        if command in ("start", "serve"):
            options.add_argument("--binary", required=True)
            options.add_argument("--disc", default=os.environ.get("TNS_DISC_IMAGE"))
            options.add_argument("--save", help="save directory, of which a copy is loaded")
            options.add_argument("--config", action="append", default=[], metavar="KEY=VALUE")
            options.add_argument("--realtime", action="store_true", help="at the speed of the Wii")
    args = parser.parse_args()
    if not NAME.fullmatch(args.name) or len(args.name) > 40:
        parser.error("--name may only have letters, digits, _ and -, and up to 40 of them")
    if any("=" not in setting for setting in getattr(args, "config", [])):
        parser.error("--config needs KEY=VALUE")
    if args.command == "start":
        return start(args)
    if args.command == "serve":
        serve(args)
        return 0
    if args.command == "stop":
        return stop(args)
    code = sys.stdin.read()
    if not code.strip():
        parser.error("run needs Python code on stdin")
    info = read_info(args.name)
    try:
        reply = send(info, "run", code) if info is not None else ""
    except OSError:
        reply = ""
    if not reply:
        sys.exit(f"there is no open game '{args.name}'; `start` opens one")
    result, _, output = reply.partition("\n")
    sys.stdout.write(output)
    return 0 if result == "ok" else 1


if __name__ == "__main__":
    sys.exit(main())
