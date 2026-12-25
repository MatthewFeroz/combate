#!/usr/bin/env python3.15
import argparse
import frames
from contextlib import ExitStack
import errno
import math
import os
from pathlib import Path
import plistlib
import re
import shlex
from string import Template
import subprocess
import sys
import tempfile
import time

ROOT = Path(__file__).resolve().parents[1]
SANDBOX = Path.home() / "Library/Containers/com.YourCompany.FightClub/Data"
EPIC = SANDBOX / "Library/Application Support/Epic"
WINDOWS = os.name == "nt"
DATA = Path(os.environ.get("LOCALAPPDATA", Path.home() / "AppData/Local")) if WINDOWS else EPIC


def game_app(folder=ROOT / 'dist/Current'):
    suffix = '.exe' if WINDOWS else '.app'
    app = folder / ('Combate' + suffix)
    legacy = folder / ('FightClub' + suffix)
    return legacy if not app.exists() and legacy.exists() else app


def packaged_game(path):
    path = path.expanduser().resolve()
    if sys.platform != 'darwin':
        return path, SANDBOX
    app = path if path.suffix == '.app' else next((p for p in path.parents if p.suffix == '.app'), None)
    if not app:
        return path, SANDBOX
    info = app / 'Contents/Info.plist'
    if not info.is_file():
        return (app / 'Contents/MacOS' / app.stem if path == app else path), SANDBOX
    data = plistlib.loads(info.read_bytes())
    payload = data.get('CombatePayload') if path == app else None
    if payload in ('com.matthewferoz.combate.playtest', 'com.matthewferoz.combate.playtest.loop1220',
                   'com.matthewferoz.combate.playtest.loop1220b', 'com.matthewferoz.combate.playtest.loop1220c',
                   'com.matthewferoz.combate.playtest.loop1220d', 'com.matthewferoz.combate.playtest.loop1220e',
                   'com.matthewferoz.combate.playtest.loop1220f', 'com.matthewferoz.combate.playtest.loop1220g',
                   'com.matthewferoz.combate.playtest.rollup1220'):
        path = app = app / 'Contents/Helpers/Combate.app'
        data = plistlib.loads((app / 'Contents/Info.plist').read_bytes())
        if data.get('CFBundleIdentifier') != payload or app.resolve() != app:
            raise ValueError(f'Invalid playtest helper at {app}')
    name = data.get('CFBundleExecutable')
    identity = data.get('CFBundleIdentifier')
    if (not isinstance(identity, str) or not re.fullmatch(r'[A-Za-z0-9_.-]+', identity)
            or identity in ('.', '..') or not isinstance(name, str)
            or name in ('', '.', '..') or Path(name).name != name):
        raise ValueError(f'Invalid Mac bundle metadata at {app}')
    binary = app / 'Contents/MacOS' / name if path == app else path
    return binary, Path.home() / 'Library/Containers' / identity / 'Data'


def instance_dir(name):
    if not re.fullmatch(r"[A-Za-z0-9][A-Za-z0-9_-]{0,63}", name):
        raise ValueError("instance names need 1–64 letters, digits, hyphens or underscores, starting with a letter or digit")
    return DATA / "Combate/Instances" / name


def capture_folder(instance=None):
    if instance is not None:
        return instance_dir(instance) / "Saved/Captures"
    settings = DATA if WINDOWS else EPIC / "Settings"
    return settings / "Combate/Captures"


def saved_captures(instance=None, app=None):
    if instance is not None and app and packaged_game(app)[1] != SANDBOX:
        raise ValueError('Omit --instance to read this app’s separate capture library.')
    directories = [capture_folder(instance)]
    if instance is None and not WINDOWS:
        directories.append(EPIC / "Combate/Captures")
        if app is not None and sys.platform == 'darwin':
            epic = packaged_game(app)[1] / 'Library/Application Support/Epic'
            directories = [epic / 'Settings/Combate/Captures', epic / 'Combate/Captures']
    files = [p for d in directories for p in d.glob("*.cmb") if p.is_file()]
    return sorted(files, key=lambda p: (p.stat().st_mtime_ns, p.name), reverse=True)


def sample_binary():
    launcher = ROOT / "dist/Review/Combate Sample.app/Contents/MacOS/Combate"
    paths = {"PWD": str(ROOT), "HOME": str(Path.home())}
    for line in launcher.read_text().splitlines():
        entry = re.match(r"(?:(\w+)=|(cd|exec)\s+)(.+)", line.strip())
        if not entry:
            continue
        token = shlex.split(entry[3])[0]
        token = re.sub(r"\$\{0:A((?::h)+)\}", lambda m: str(launcher.parents[m[1].count(":") - 1]), token)
        value = Template(token).safe_substitute(paths)
        if "$" in value:
            continue
        path = Path(paths["PWD"]) / Path(value).expanduser()
        if value.endswith((".app/Contents/MacOS/Combate", "Combate.app", ".app/Contents/MacOS/FightClub", "FightClub.app")):
            return path
        if entry[2] == "cd":
            paths["PWD"] = str(path)
        elif entry[1]:
            paths[entry[1]] = value
    raise ValueError(f"could not locate the sample build in {launcher}, use --app")


def lock_instance(directory, stack):
    directory.mkdir(parents=True, exist_ok=True)
    lock = stack.enter_context((directory / ".lock").open("a+b"))
    try:
        if WINDOWS:
            import msvcrt
            lock.seek(0)
            msvcrt.locking(lock.fileno(), msvcrt.LK_NBLCK, 1)
            return ()
        import fcntl
        fcntl.flock(lock, fcntl.LOCK_EX | fcntl.LOCK_NB)
        return (lock.fileno(),)
    except OSError as error:
        if error.errno in (errno.EAGAIN, errno.EACCES):
            raise ValueError(f"instance {directory.name!r} is already running") from error
        raise


def launch(args):
    game = args.app or game_app()
    if args.editor:
        engine = Path(os.environ.get("UE_ROOT", "/Users/Shared/Epic Games/UE_5.9")) / "Engine/Binaries"
        game = engine / ("Win64/UnrealEditor.exe" if WINDOWS else "Mac/UnrealEditor.app/Contents/MacOS/UnrealEditor")
    if args.sample:
        if WINDOWS or args.instance is not None:
            raise ValueError("--sample supports unnamed Mac sessions only")
        game = sample_binary()
    sandbox = SANDBOX
    if not args.editor:
        game, sandbox = packaged_game(game)
        if sandbox != SANDBOX and args.instance is not None:
            raise ValueError('Named instances use the development sandbox. Omit --instance for this app.')
        if game.name.endswith('-Mac-Shipping') and args.seconds is not None:
            raise ValueError('Unreal Shipping ignores --seconds. Use --frames for a bounded run.')
    game = game.expanduser().resolve()
    if not args.dry_run and not game.is_file():
        raise ValueError(f"no game binary at {game}, use --app")
    command = [str(game)]
    if args.editor:
        command += [str(ROOT / "unreal/Combate.uproject"), "-game", "-NoSplash", "-nop4"]
    if not WINDOWS:
        command += ["-ansimalloc", "-NoLLM"]
    command += ["-notraceserver", "-NoAnalytics", "-NoSendUnattendedBugReports"]
    with ExitStack() as stack:
        inherited = ()
        if args.instance is not None:
            directory = instance_dir(args.instance)
            if not args.dry_run:
                inherited = lock_instance(directory, stack)
            command.append("-IsolatedCaptures")
        elif args.dry_run:
            directory = Path("<temporary>")
        else:
            tmp = sandbox / "tmp"
            parent = tmp if not WINDOWS and tmp.is_dir() else None
            directory = Path(stack.enter_context(tempfile.TemporaryDirectory(prefix="combate.", dir=parent)))
        command += [f"-UserDir={directory.as_posix()}/", "-windowed", "-ResX=1440", "-ResY=810"]
        if args.studio:
            command.append("-FightStudio")
        if args.drill:
            command.append(f"-FightDrill={args.drill}")
            if args.fighter == "striker":
                command.append("-FightSwap")
            if args.slot == 2:
                command.append("-FightP2")
            if args.mirror:
                command.append("-FightMirror")
            if args.loop:
                command.append("-FightLoop")
        target = frames.stage(args, directory, command, stack if args.frames and not args.dry_run else None)
        if args.mute and not target:
            command.append("-nosound")
        if args.offscreen and not target:
            command += ["-RenderOffscreen", "-unattended"]
        if args.seconds is not None:
            command.append(f"-seconds={args.seconds:g}")
        if args.dry_run:
            print(subprocess.list2cmdline(command) if WINDOWS else shlex.join(command))
            return 0
        started = time.monotonic()
        status = subprocess.call(command, cwd=ROOT, pass_fds=inherited, timeout=600 if target else None)
        if not WINDOWS and not target and status in (-11, 139) and time.monotonic() - started < 2:
            print("Unreal crashed during startup. Retrying once.", file=sys.stderr)
            status = subprocess.call(command, cwd=ROOT, pass_fds=inherited)
        if target and status == 0:
            frames.collect(args, target)
        return status if status >= 0 else 128 - status


def main():
    parser = argparse.ArgumentParser(description="Launch Combate with an optional persistent, isolated session.")
    parser.add_argument("--instance", metavar="NAME", help="keep separate settings, saves and captures")
    mode = parser.add_mutually_exclusive_group()
    mode.add_argument("--studio", action="store_true")
    mode.add_argument("--drill")
    mode.add_argument("--move", help="exercise a move by name, for example sasae or lead-hook")
    parser.add_argument("--against", choices=("open", "defend", "miss", "interrupt"), help="exercise for --move (default open)")
    parser.add_argument("--mirror", action="store_true", help="use the same fighter in both slots")
    parser.add_argument("--loop", action="store_true", help="repeat the drill until a player takes over")
    frames.options(parser)
    parser.add_argument("--fighter", choices=("grappler", "striker"))
    parser.add_argument("--slot", type=int, choices=(1, 2))
    target = parser.add_mutually_exclusive_group()
    target.add_argument("--editor", action="store_true", help="run the built Unreal development module in standalone game mode")
    target.add_argument("--sample", action="store_true", help="use the pinned Mac sample without an instance")
    target.add_argument("--app", type=Path, metavar="PATH", help="Mac app bundle or game binary")
    parser.add_argument("--mute", action="store_true")
    parser.add_argument("--offscreen", action="store_true")
    parser.add_argument("--seconds", type=float, help="ask the game to exit after this many seconds")
    parser.add_argument("--dry-run", action="store_true", help="print the command without creating any files")
    args = parser.parse_args()
    if args.move is not None:
        if not re.fullmatch(r"[a-z][a-z0-9-]*", args.move):
            parser.error("use a lowercase move name with hyphens")
        args.drill = f"move-{args.move}-{args.against or 'open'}"
    elif args.against:
        parser.error("--against requires --move")
    if args.drill is not None and not re.fullmatch(r"[\w-]+", args.drill):
        parser.error("invalid drill name")
    frames.validate(parser, args)
    if args.frames and (not args.drill or args.seconds or args.sample):
        parser.error("--frames needs --drill or --move and cannot be combined with --sample or --seconds")
    if not args.drill and (args.fighter or args.slot or args.mirror or args.loop or
                           frames.camera(args)):
        parser.error("fighter, slot, mirror, loop and camera options require --drill or --move")
    if args.seconds is not None and not (math.isfinite(args.seconds) and args.seconds > 0):
        parser.error("--seconds must be a finite positive number")
    try:
        return launch(args)
    except (OSError, ValueError) as error:
        parser.error(str(error))
    except KeyboardInterrupt:
        return 130


if __name__ == "__main__":
    sys.exit(main())
