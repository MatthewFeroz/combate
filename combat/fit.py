"""Inspect recorded exchanges in the playable Unreal build, or play one take in Studio."""

import argparse
from concurrent.futures import ThreadPoolExecutor
import csv
import frames
import hashlib
import os
from pathlib import Path
import shutil
import struct
import subprocess
import sys
import tempfile
import time
import zlib

from instances import packaged_game, saved_captures
import inspect_server

ROOT = Path(__file__).resolve().parents[1]
ENGINE = Path(os.environ.get('UE_ROOT', '/Users/Shared/Epic Games/UE_5.9')) / 'Engine'
MAC = sys.platform == 'darwin'


def invocation(args):
    if args.editor:
        editor = 'Mac/UnrealEditor.app/Contents/MacOS/UnrealEditor' if MAC else 'Win64/UnrealEditor.exe'
        binary = ENGINE / 'Binaries' / editor
        command = [binary, ROOT / 'unreal/FightClub.uproject', '-game']
    else:
        binary, _ = packaged_game(args.app)
        command = [binary]
    if not binary.is_file():
        raise ValueError('No game at ' + str(binary))
    command.extend(['-notraceserver', '-NoAnalytics', '-NoSendUnattendedBugReports', '-NoSplash', '-NoLLM'])
    if MAC:
        command.append('-ansimalloc')
    return command


def decode_capture(path):
    if path.stat().st_size > 16 * 1024**2:
        raise ValueError(f'Oversize capture {path}')
    data = path.read_bytes()
    tag, version, models, size, checksum = struct.unpack_from('<5I', data)
    if tag != 0x43584243 or not version or not 8 <= size <= 16 * 1024**2:
        raise ValueError(f'Invalid capture header {path}')
    codec = zlib.decompressobj()
    raw = codec.decompress(data[20:], size + 1)
    if len(raw) != size or not codec.eof or codec.unused_data or zlib.crc32(raw) != checksum:
        raise ValueError(f'Damaged capture {path}')
    ticks, marker = struct.unpack_from('<II', raw)
    if not 0 < ticks <= 600 or marker > ticks:
        raise ValueError(f'Invalid capture length {path}')
    return ticks, marker, version, models, raw


def duration(path):
    return decode_capture(path)[0]


def rows(path):
    with path.open(encoding='utf-8', newline='') as stream:
        yield from csv.DictReader(stream)


def summarize(stem, take, window=None):
    first, last = window or (0, duration(take))
    fields = ['elbow_deg', 'knee_deg', 'wrist_deg', 'ankle_deg']
    peaks = dict.fromkeys(fields, 0.)
    flagged, pairs, severe = set(), set(), set()
    travel, floor, count = 0., 0., 0
    for i, row in enumerate(rows(stem.with_suffix('.frames.csv'))):
        if i == 0:
            peaks.update({key: 0. for key in ('upperarm_twist_deg', 'forearm_twist_deg') if key in row})
        if (int(row['tick']), int(row['slot']), row['side']) != (first+i//4, 1+i//2%2, 'LR'[i%2]):
            raise ValueError(f'Unexpected frame order in {take}')
        for field in peaks:
            peaks[field] = max(peaks[field], float(row[field]))
        height = float(row['sole_mm'])
        if height >= 10000:
            raise ValueError(f'Missing fitted foot in {take}')
        floor = max(floor, -height)
        if int(row['shared_vertices']):
            travel = max(travel, float(row['patch_mm']))
        count += 1
    if count != 4*(last-first+1):
        raise ValueError(f'Incomplete fitted poses in {take}')
    worst = (0., 0)
    flags = dict.fromkeys(['bend', 'snap', 'mat', 'crossing'], 0)
    for row in rows(stem.with_suffix('.issues.csv')):
        if int(row['fold']):
            continue
        tick = int(row['tick'])
        if not first <= tick <= last:
            raise ValueError(f'Invalid alert tick in {take}')
        flagged.add(tick)
        flags[row['kind']] += 1
        if int(row['severe']):
            severe.add(tick)
        if row['kind'] == 'crossing' and row['from'][:2] != row['to'][:2]:
            pairs.add(tick)
            if float(row['measure']) > worst[0]:
                worst = (float(row['measure']), tick)
    return dict(capture=take.name, sha256=hashlib.sha256(take.read_bytes()).hexdigest(), frames=last-first+1,
                flagged=len(flagged), severe=len(severe), between=len(pairs), max_span_mm=worst[0],
                peak_tick=worst[1] if pairs else '', patch_mm=travel, below_mm=floor, **peaks, **flags,
                **(dict(first_tick=first, last_tick=last) if window else {}))


def garment_poses(path):
    with path.open('rb') as stream:
        if stream.read(4) != struct.pack('<I', 1):
            raise ValueError(f'Unknown garment pose format in {path}')
        while header := stream.read(16):
            if len(header) != 16:
                raise ValueError(f'Truncated garment pose in {path}')
            tick, slot, fighter, count = struct.unpack('<4I', header)
            if slot not in (1, 2) or fighter not in (1, 2) or not 1 <= count <= 4096:
                raise ValueError(f'Invalid garment pose in {path}')
            matrices = stream.read(count * 64)
            if len(matrices) != count * 64:
                raise ValueError(f'Truncated bone transforms in {path}')
            yield tick, slot, fighter, matrices


def _collect_reports(args, sources, data, out, reports):
    summaries = []
    for index, source in enumerate(sources):
        stem = data / f'{index:05}'
        summary = summarize(stem, stem.with_suffix('.cmb'), args.ticks)
        summary['capture'] = source.name
        summary['mode'] = 'resimulated' if args.resimulate else 'recorded'
        summaries.append(summary)
        available = reports
        if '.rig.csv' in reports and stem.with_suffix('.torso.csv').is_file():
            available = reports + ['.torso.csv']
        for suffix in available[2:]:
            report = stem.with_suffix(suffix)
            if not report.is_file():
                raise ValueError(f'This game build does not provide {suffix}. Use a build with the requested inspector.')
            if suffix == '.garment':
                first = summary.get('first_tick', 0)
                keys = sorted((tick, slot) for tick, slot, _, _ in garment_poses(report))
                if keys != [(first+i, slot) for i in range(summary['frames']) for slot in (1, 2)]:
                    raise ValueError(f'Incomplete garment poses for {source.name}')
                continue
            counts = [[0, 0] for _ in range(summary['frames'])]
            for line in rows(report):
                tick, slot = int(line['tick']) - summary.get('first_tick', 0), int(line['slot'])
                if not 0 <= tick < len(counts) or slot not in (1, 2):
                    raise ValueError(f'Unexpected {suffix} tick or player in {source.name}')
                counts[tick][slot-1] += 1
            expected = {'.rig.csv': [8, 8], '.torso.csv': [2, 2]}.get(suffix, counts[0])
            if not all(expected) or any(pair != expected for pair in counts):
                raise ValueError(f'Incomplete {suffix} for {source.name}')
        for suffix in available:
            shutil.copyfile(stem.with_suffix(suffix), out / (source.stem + suffix))
    return summaries


def inspect(args, sources, out):
    reports = ['.frames.csv', '.issues.csv']
    if args.fabric:
        reports.append('.fabric.csv')
    if args.rig:
        reports.append('.rig.csv')
    if args.garment_poses:
        reports.append('.garment')
    want_frames = bool(getattr(args, 'frames', None))

    # Fast path 1: resident headless Unreal inspect worker (< 1s!) for CSV/rig/fabric inspection.
    if not args.play and not want_frames and not getattr(args, 'no_daemon', False):
        meta, sdir = inspect_server.is_matching_alive(args.editor, args.app)
        if not (meta and sdir) and args.editor:
            try:
                inspect_server.start_server(args.editor, args.app)
                meta, sdir = inspect_server.is_matching_alive(args.editor, args.app)
            except (OSError, ValueError, subprocess.SubprocessError) as err:
                print(f'Resident inspect server unavailable ({err}); using one-shot inspect.', file=sys.stderr)
                meta, sdir = None, None
        if meta and sdir:
            with tempfile.TemporaryDirectory(prefix='combate-daemon-') as tmp:
                data = Path(tmp)
                items = []
                for index, path in enumerate(sources):
                    length = duration(path)
                    if args.ticks and args.ticks[1] > length:
                        raise ValueError(f'{path.name} ends at tick {length}')
                    dst = data / f'{index:05}.cmb'
                    shutil.copyfile(path, dst)
                    items.append((dst, data / f'{index:05}'))
                first_t = args.ticks[0] if args.ticks else -1
                last_t = args.ticks[1] if args.ticks else -1
                inspect_server.dispatch(
                    sdir, int(meta['pid']), items,
                    first=first_t, last=last_t, resimulate=args.resimulate,
                    study_cloth=args.fabric, study_rig=args.rig, garment_poses=args.garment_poses,
                    timeout=150 + 90 * len(sources),
                )
                args._mode_used = 'resident-daemon'
                return _collect_reports(args, sources, data, out, reports)

    command = invocation(args)
    if args.fabric:
        command.append('-StudyCloth')
    if args.rig:
        command.append('-StudyRig')
    if args.garment_poses:
        command.append('-GarmentPoses')
    sandbox = None
    if MAC and not args.editor:
        sandbox = packaged_game(args.app)[1] / 'tmp'
        if not sandbox.is_dir():
            sandbox = None
    with tempfile.TemporaryDirectory(prefix='combate-fit-', dir=sandbox) as tmp:
        user = Path(tmp)
        data = user / 'Saved/Captures'
        data.mkdir(parents=True)
        command += [f'-UserDir={user}/', f'-abslog={user / "playback.log"}', '-NoSound', '-IsolatedCaptures']
        if args.resimulate:
            command.append('-Resimulate')
        target = None
        if args.play:
            ticks = duration(sources[0])
            if args.tick is not None:
                if not 0 <= args.tick <= ticks:
                    raise ValueError(f'Tick must be between 0 and {ticks}')
                command.append(f'-ReviewTick={args.tick}')
            if args.loop:
                command.append('-FightLoop')
            if args.ticks and args.ticks[1] > ticks:
                raise ValueError(f'The recording ends at tick {ticks}')
            target = frames.stage(args, user, command)
            shutil.copyfile(sources[0], user / 'Saved/Review.cmb')
            command.extend(['-ReviewExchange', '-windowed', '-ResX=1440', '-ResY=810'])
        elif want_frames:
            # Fast path 2: single-pass fitted CSV inspection + offscreen keyframe rendering in ONE Unreal boot!
            for index, path in enumerate(sources):
                length = duration(path)
                if args.ticks and args.ticks[1] > length:
                    raise ValueError(f'{path.name} ends at tick {length}')
                shutil.copyfile(path, data / f'{index:05}.cmb')
            shutil.copyfile(sources[0], user / 'Saved/Review.cmb')
            target = frames.stage(args, user, command)
            command.extend(['-InspectBatch', '-ReviewExchange', '-nop4', '-windowed', '-ResX=1440', '-ResY=810'])
            if args.ticks:
                command.extend([f'-InspectFirst={args.ticks[0]}', f'-InspectLast={args.ticks[1]}'])
            args._mode_used = 'single-pass+frames'
        else:
            command.extend(['-nullrhi', '-unattended', '-nop4', '-InspectBatch'])
            if args.ticks:
                command.extend([f'-InspectFirst={args.ticks[0]}', f'-InspectLast={args.ticks[1]}'])
            for index, path in enumerate(sources):
                length = duration(path)
                if args.ticks and args.ticks[1] > length:
                    raise ValueError(f'{path.name} ends at tick {length}')
                shutil.copyfile(path, data / f'{index:05}.cmb')
            args._mode_used = 'cold-nullrhi'
        log = user / 'playback.log'
        timeout = 600 if args.frames else None if args.play else 150 + 90 * len(sources)
        for attempt in range(2):
            started = time.monotonic()
            try:
                subprocess.run(command, cwd=ROOT / 'unreal', timeout=timeout, stdout=subprocess.DEVNULL, check=True)
                break
            except (subprocess.CalledProcessError, subprocess.TimeoutExpired) as exc:
                startup_codes = (1, -11, 139) if args.editor else (-11, 139)
                if (MAC and not attempt and getattr(exc, 'returncode', None) in startup_codes
                        and time.monotonic() - started < 2 and not log.exists()
                        and not any(data.glob('*.csv')) and (not args.frames or not any(target.iterdir()))):
                    print('Unreal exited before startup. Retrying once.', file=sys.stderr)
                    continue
                if log.exists():
                    print(log.read_text(errors='replace')[-1600:], file=sys.stderr)
                raise
        if args.play:
            if target:
                frames.collect(args, target)
            return
        if want_frames and target:
            frames.collect(args, target)
            # Older packaged binaries require -nullrhi for -InspectBatch; fall back seamlessly if CSVs weren't written.
            if not (data / '00000.frames.csv').is_file():
                fallback = argparse.Namespace(**vars(args))
                fallback.frames = None
                fallback.frame_ticks = None
                fallback.orbit = fallback.tilt = fallback.range = fallback.lift = None
                args._mode_used = 'two-pass-fallback'
                return inspect(fallback, sources, out)
        return _collect_reports(args, sources, data, out, reports)


def inspect_all(args, sources, dest):
    solo = args.editor or args.frames or inspect_server.is_matching_alive(args.editor, args.app)[0]
    count = 1 if solo else max(1, min(len(sources) // 4, (os.cpu_count() or 2) // 3))
    groups = [sources[i::count] for i in range(count)]
    with ThreadPoolExecutor(count) as pool:
        results = list(pool.map(lambda group: inspect(argparse.Namespace(**vars(args)), group, dest), groups))
    return [results[i % count][i // count] for i in range(len(sources))]


def main():
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument('takes', type=Path, nargs='*', help='Latest save (default), .cmb files, or trial directories')
    cli.add_argument('--instance', metavar='NAME', help='Find the latest exchange from this instance')
    cli.add_argument('--loop', action='store_true', help='Start looping playback in Studio')
    exe = cli.add_mutually_exclusive_group()
    exe.add_argument('--editor', action='store_true', help='Use a built Development editor target')
    exe.add_argument('--app', type=Path, default=ROOT / ('dist/Current/FightClub.app' if MAC else 'dist/Current/FightClub.exe'), help='Mac app or game binary')
    cli.add_argument('--play', action='store_true', help='Open a single capture in the Studio')
    cli.add_argument('--tick', type=int, help='Pause playback on this capture tick')
    cli.add_argument('--resimulate', action='store_true', help='Use current simulation code with the recorded inputs')
    cli.add_argument('--rig', action='store_true', help='Report fitted limbs and, on supported builds, torso skin and kit motion')
    cli.add_argument('--fabric', action='store_true', help='Measure garment stretch and compression by body region')
    cli.add_argument('--garment-poses', action='store_true', help='Save fitted garment bone matrices for offline tailoring')
    cli.add_argument('--output', type=Path, help='New directory for fitted results')
    cli.add_argument('--no-daemon', action='store_true', help='Bypass any running resident inspect server')
    cli.add_argument('--fail-on', choices=('bend', 'snap', 'mat', 'crossing'), action='append')
    frames.options(cli, inspect=True)
    args = cli.parse_args()
    frames.validate(cli, args, inspect=not args.play)
    if args.frames and args.tick is not None:
        cli.error('--frames cannot be combined with --tick')
    if not args.frames and frames.camera(args):
        cli.error('camera settings require --frames')
    if not args.takes or args.takes == [Path('latest')]:
        args.takes = saved_captures(args.instance, None if args.editor else args.app)[:1]
        if not args.takes:
            cli.error('No saved exchanges here. Press Tab or F8 during a match first.')
    elif args.instance is not None:
        cli.error('--instance is only for the latest exchange')
    sources = []
    for take in args.takes:
        if take.is_dir():
            for pattern in ('*.cmb', 'part-*/*.cmb'):
                sources.extend(p.resolve() for p in sorted(take.glob(pattern)))
        else:
            sources.append(take.resolve())
    if not sources or any(not p.is_file() or p.suffix != '.cmb' for p in sources):
        cli.error('Select at least one existing capture or worker part directory')
    if len(set(p.name.casefold() for p in sources)) != len(sources):
        cli.error('Repeated capture names')
    if args.play:
        if len(sources) != 1 or args.output or args.fail_on or args.fabric or args.rig or args.garment_poses:
            cli.error('--play needs one capture and no report options')
        return inspect(args, sources, None)
    if args.tick is not None or args.loop:
        cli.error('--tick and --loop require --play')
    dest = args.output
    if dest is None:
        base = ROOT / '.build/inspections'
        base.mkdir(parents=True, exist_ok=True)
        dest = Path(tempfile.mkdtemp(dir=base))
    else:
        dest.mkdir(parents=True)
    summaries = []
    for offset in range(0, len(sources), 64):
        summaries.extend(inspect_all(args, sources[offset:offset+64], dest))
        print(f'Inspected {len(summaries)}/{len(sources)} captures', flush=True)
    with (dest / 'summary.csv').open('x', newline='', encoding='utf-8') as stream:
        writer = csv.DictWriter(stream, summaries[0], lineterminator='\n')
        writer.writeheader()
        writer.writerows(summaries)
    window = f' in ticks {args.ticks[0]}–{args.ticks[1]}' if args.ticks else ''
    print(f"{sum(s['frames'] for s in summaries):,} fitted frames{window}. See {dest / 'summary.csv'}")
    failed = [s['capture'] for s in summaries if any(s[k] for k in args.fail_on or [])]
    if failed:
        raise SystemExit(f'Flagged {len(failed)} exchanges for review, including {failed[0]}')


if __name__ == '__main__':
    try:
        main()
    except (OSError, ValueError, KeyError, struct.error, zlib.error, subprocess.SubprocessError) as error:
        raise SystemExit(f'Combate fit failed — {error}')
