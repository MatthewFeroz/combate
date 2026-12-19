"""Render a consecutive range of gameplay frames from a drill or saved exchange."""

from pathlib import Path
import shutil
import tempfile

CAMERA = {"orbit": (-180, 180), "tilt": (-46, 75), "range": (.32, 2.6), "lift": (-1.3, .57)}


def options(parser, inspect=False):
    parser.add_argument('--frames', metavar='FOLDER', type=Path, help='save offscreen PNG frames in a new folder')
    parser.add_argument('--ticks', type=int, nargs=2, metavar=('FIRST', 'LAST'),
                        help='inclusive tick range for ' + ('inspection or ' if inspect else '') + '--frames, tick 0 is the initial pose')
    for key, (lo, hi) in CAMERA.items():
        parser.add_argument('--' + key, type=float, metavar=f'{lo}…{hi}')


def validate(parser, args, inspect=False):
    if args.ticks and not (args.frames or inspect):
        parser.error('--ticks requires --frames for playback')
    if args.ticks and not 0 <= args.ticks[0] <= args.ticks[1] <= 600:
        parser.error('--ticks needs an ordered tick range from 0 to 600')
    if args.frames and (args.frames.exists() or args.frames.is_symlink()):
        parser.error('choose a new directory for --frames')
    if args.frames and args.loop:
        parser.error('--frames and --loop are separate playback modes')
    for key, (lo, hi) in CAMERA.items():
        value = getattr(args, key)
        if value is not None and not lo <= value <= hi:
            parser.error(f'--{key} must be between {lo} and {hi}')


def camera(args):
    values = {k: getattr(args, k) for k in CAMERA if getattr(args, k) is not None}
    if values:
        values.setdefault('orbit', 0)
    return [f'-Fight{k.title()}={v:g}' for k, v in values.items()]


def stage(args, directory, command, stack=None):
    command.extend(camera(args))
    if not args.frames:
        return None
    if stack is None:
        target = directory / 'Frames'
        if not getattr(args, 'dry_run', False):
            target.mkdir()
    else:
        target = Path(stack.enter_context(tempfile.TemporaryDirectory(prefix='frames-', dir=directory)))
    command.extend([f'-FightFrames={target.as_posix()}', '-RenderOffscreen', '-unattended', '-NoSound'])
    if args.ticks:
        command.extend([f'-FirstTick={args.ticks[0]}', f'-LastTick={args.ticks[1]}'])
    return target


def collect(args, path):
    report = path / 'take.txt'
    if not report.is_file():
        raise ValueError('the game did not finish exporting frames. Check the drill name, tick range and build')
    first, last = map(int, report.read_text(encoding='utf-8-sig').split())
    if not 0 <= first <= last <= 600 or (args.ticks and [first, last] != args.ticks):
        raise ValueError('unexpected frame range')
    expected = {f'{n:04}.png' for n in range(first, last+1)}
    if expected != {p.name for p in path.glob('*.png') if p.stat().st_size}:
        raise ValueError('missing or unexpected gameplay frames')
    shutil.copytree(path, args.frames)
    print(f'{len(expected)} frames, ticks {first}–{last} in {args.frames}')
