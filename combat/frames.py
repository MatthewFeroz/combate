"""Render a consecutive range of gameplay frames from a drill or saved exchange."""

from pathlib import Path
import shutil
import tempfile

CAMERA = {"orbit": (-180, 180), "tilt": (-46, 75), "range": (.32, 2.6), "lift": (-1.3, .57)}


def parse_frame_ticks(raw):
    if raw is None:
        return None
    if isinstance(raw, (list, tuple)):
        vals = [int(x) for x in raw]
    else:
        vals = [int(tok.strip()) for tok in str(raw).split(',') if tok.strip()]
    if not vals or any(not 0 <= t <= 600 for t in vals):
        raise ValueError('--frame-ticks needs comma-separated ticks between 0 and 600')
    return sorted(set(vals))


def options(parser, inspect=False):
    parser.add_argument('--frames', metavar='FOLDER', type=Path, help='save offscreen PNG frames in a new folder')
    parser.add_argument('--ticks', type=int, nargs=2, metavar=('FIRST', 'LAST'),
                        help='inclusive tick range for ' + ('inspection or ' if inspect else '') + '--frames, tick 0 is the initial pose')
    parser.add_argument('--frame-ticks', metavar='T1,T2,...',
                        help='sparse list of exact ticks to render with --frames (e.g. 0,8,14,22)')
    for key, (lo, hi) in CAMERA.items():
        parser.add_argument('--' + key, type=float, metavar=f'{lo}…{hi}')


def validate(parser, args, inspect=False):
    if args.ticks and not (args.frames or inspect):
        parser.error('--ticks requires --frames for playback')
    if args.ticks and not 0 <= args.ticks[0] <= args.ticks[1] <= 600:
        parser.error('--ticks needs an ordered tick range from 0 to 600')
    if getattr(args, 'frame_ticks', None):
        if not args.frames:
            parser.error('--frame-ticks requires --frames')
        try:
            args.frame_ticks = parse_frame_ticks(args.frame_ticks)
        except ValueError as err:
            parser.error(str(err))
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
    frame_ticks = getattr(args, 'frame_ticks', None)
    if frame_ticks:
        command.append('-FrameList=' + '-'.join(str(t) for t in frame_ticks))
        command.extend([f'-FirstTick={frame_ticks[0]}', f'-LastTick={frame_ticks[-1]}'])
    elif args.ticks:
        command.extend([f'-FirstTick={args.ticks[0]}', f'-LastTick={args.ticks[1]}'])
    return target


def collect(args, path):
    report = path / 'take.txt'
    if not report.is_file():
        raise ValueError('the game did not finish exporting frames. Check the drill name, tick range and build')
    tokens = report.read_text(encoding='utf-8-sig').split()
    frame_ticks = getattr(args, 'frame_ticks', None)
    if tokens and tokens[0] == 'list':
        listed = [int(t) for t in tokens[1:]]
        if not listed or any(not 0 <= t <= 600 for t in listed):
            raise ValueError('unexpected sparse frame list')
        expected = {f'{n:04}.png' for n in listed}
        label = f"ticks {','.join(str(n) for n in listed)}"
    else:
        first, last = map(int, tokens)
        if not 0 <= first <= last <= 600 or (args.ticks and [first, last] != args.ticks):
            raise ValueError('unexpected frame range')
        expected = {f'{n:04}.png' for n in range(first, last+1)}
        label = f'ticks {first}–{last}'
        # Older packaged builds ignore -FrameList and render the full range; filter if requested.
        if frame_ticks:
            keep = {f'{n:04}.png' for n in frame_ticks}
            for png in list(path.glob('*.png')):
                if png.name not in keep:
                    png.unlink()
            expected = keep
            label = f"ticks {','.join(str(n) for n in frame_ticks)}"
    if expected != {p.name for p in path.glob('*.png') if p.stat().st_size}:
        raise ValueError('missing or unexpected gameplay frames')
    shutil.copytree(path, args.frames)
    print(f'{len(expected)} frames, {label} in {args.frames}')
