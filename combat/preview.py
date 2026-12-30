"""Render recorded Combate exchanges on a CPU without loading Unreal."""

import argparse
from collections import deque
from concurrent.futures import ThreadPoolExecutor
import html
import json
import math
import os
from pathlib import Path
import struct
import subprocess
import tarfile
import tempfile
from urllib.parse import quote
import zlib

import batch
import fit
import native

ROOT = batch.ROOT
MODELS = ROOT / '.build' / 'preview-models'
VIEWS = {'Side': (0, 10), 'Reverse': (180, 10), 'Oblique': (-42, 22), 'Overhead': (0, 86)}


def models():
    files = [MODELS / f'{p.stem}.cpu' for p in batch.RIGS]
    for rig, model in zip(batch.RIGS, files):
        if not model.is_file():
            raise ValueError(f'Missing private model {model}. Run tools/preview_models.py on the prepared Mac first.')
        with model.open('rb') as stream:
            if stream.read(8) != struct.pack('<4sI', b'CPU2', zlib.crc32(rig.read_bytes())):
                raise ValueError(f'{model} does not match {rig}')
    return files


def bundle_files():
    files = [*batch.simulation_files(), *models(), ROOT / 'combate', ROOT / 'tools/preview.cpp',
             ROOT / 'tools/preview_mesh.hpp', ROOT / 'tools/body_depth.hpp', batch.UE / 'SurfaceCheck.h', ROOT / 'combat/player.html']
    files += [ROOT / 'combat' / (name + '.py') for name in
              ('cli', 'preview', 'preview_pool', 'remote', 'fit', 'verify_move', 'moves', 'instances', 'inspect_server', 'frames', 'triage')]
    return files


def bundle(path, source=None):
    files = bundle_files()
    base = (source or ROOT).resolve()
    private = batch.UE.relative_to(ROOT)
    source_private = base / private
    if not source_private.is_dir():
        source_private = base / 'unreal/Source/FightClub/Private'
    for rig in batch.RIGS:
        if rig.read_bytes() != (base / rig.relative_to(ROOT)).read_bytes():
            raise ValueError('The source checkout requires different fighter models')
    with tarfile.open(path, 'x:gz', compresslevel=1) as archive:
        for file in files:
            name = file.relative_to(ROOT)
            if name.parts[0] in ('engine', 'unreal', 'assets') or name.as_posix() in ('tools/combat_lab.cpp', 'tools/support.py'):
                file = source_private / file.name if name.parent == private else base / name
            if not file.is_file() or file.resolve() != file:
                raise ValueError(f'Expected a regular worker file at {file}')
            archive.add(file, arcname=name, recursive=False)


def png(path, width, height, rgb):
    def chunk(tag, data):
        return struct.pack('>I', len(data)) + tag + data + struct.pack('>I', zlib.crc32(tag + data))
    header = struct.pack('>IIBBBBB', width, height, 8, 2, 0, 0, 0)
    stride = width * 3
    scan = b''.join(b'\0' + rgb[i:i+stride] for i in range(0, len(rgb), stride))
    path.write_bytes(b'\x89PNG\r\n\x1a\n' + chunk(b'IHDR', header) + chunk(b'IDAT', zlib.compress(scan, 2)) + chunk(b'IEND', b''))


def sheet(path, rows, w, h):
    count = len(rows[0])
    pixels = bytearray()
    for row in rows:
        for y in range(h):
            for frame in row:
                pixels.extend(frame[y*w*3:(y+1)*w*3])
    png(path, count*w, len(rows)*h, pixels)


def validate_reference(reference, capture, digest):
    match = next((row for row in fit.rows(reference / 'summary.csv')
                  if row['capture'] == capture.name and row['sha256'] == digest and row['mode'] == 'recorded'), None)
    if not match:
        raise ValueError('Unreal reference must contain this exact recorded capture and checksum')


def compare(reference, capture, folder):
    def key(row):
        return row['tick'], row['slot'], row['side']
    ref = {key(row): row for row in fit.rows(reference / (capture.stem + '.frames.csv'))}
    samples = list(fit.rows(folder / 'frames.csv'))
    if any(key(row) not in ref or row['frame'] != ref[key(row)]['frame'] for row in samples):
        raise ValueError('Unreal reference is missing matching ticks')
    errors = [abs(float(r['sole_mm']) - float(ref[key(r)]['sole_mm'])) for r in samples]
    ticks = {r['tick'] for r in samples}
    def contacts(file):
        return {int(r['tick']) for r in fit.rows(file) if r['tick'] in ticks and r.get('kind', 'crossing') == 'crossing'
                and r['from'].split()[0] != r['to'].split()[0]}
    cpu = contacts(folder / 'crossings.csv')
    unreal = contacts(reference / (capture.stem + '.issues.csv'))
    measured = {}
    if (folder / 'gear-errors.csv').exists():
        gear = list(fit.rows(folder / 'gear-errors.csv'))
        count = sum(int(row['vertices']) for row in gear)
        measured = dict(gear_samples=count, gear_mean_mm=sum(int(r['vertices'])*float(r['mean_mm']) for r in gear)/count,
                        gear_max_mm=max(float(r['max_mm']) for r in gear))
    return dict(**measured, sole_samples=len(errors), sole_mean_error_mm=sum(errors)/len(errors), sole_max_error_mm=max(errors),
                both_crossing=sorted(cpu & unreal), cpu_only=sorted(cpu - unreal), unreal_only=sorted(unreal - cpu))


def render(capture, folder, *, all_angles=False, width=768, ticks=None, reference=None, camera=None, before=None, focus=None):
    files = models()
    try:
        last, marker, version, roster, raw = fit.decode_capture(capture)
    except (struct.error, zlib.error) as exc:
        raise ValueError('Damaged capture') from exc
    if len(raw) % 4 or roster != zlib.crc32(b''.join(r.read_bytes() for r in batch.RIGS)):
        raise ValueError('Capture does not match this roster')
    selected = sorted(set(ticks)) if ticks is not None else list(range(last + 1))
    if not selected or selected[0] < 0 or selected[-1] > last:
        raise ValueError(f'Choose ticks from 0 through {last}')
    if width % 16 or not 320 <= width <= 1920:
        raise ValueError('Width must be a multiple of 16 from 320 to 1920')
    views = VIEWS if all_angles else {'Custom': camera} if camera else {'Side': VIEWS['Side']}
    height = width * 9 // 16
    source = batch.signature()
    binary = native.build(ROOT, source, 'preview.cpp')
    command = [binary, *batch.RIGS, *files, str(len(raw)//4), str(version), str(width), ' '.join(map(str, selected)),
               *(str(deg) for pair in views.values() for deg in pair)]
    folder = folder.resolve()
    if folder.exists():
        raise ValueError(f'Choose a new output directory, {folder} already exists')
    folder.parent.mkdir(parents=True, exist_ok=True)
    digest = batch.digest(capture.read_bytes())
    previous = None
    if before:
        baseline = json.loads((before / 'report.json').read_text())
        if baseline['capture'] != capture.name or baseline['views'] != json.loads(json.dumps(views)) or baseline['ticks'] != selected:
            raise ValueError('Comparison requires the same trial name, views and ticks in both previews')
        previous = quote(Path(os.path.relpath(before.resolve(), folder)).as_posix()) + '/'
    if reference:
        validate_reference(reference, capture, digest)
    with tempfile.TemporaryDirectory(dir=folder.parent) as tmp:
        stage = Path(tmp) / 'render'
        stage.mkdir()
        for view in views:
            (stage / view).mkdir()
        with tempfile.TemporaryFile() as payload:
            payload.write(raw)
            if reference and (gear := reference / (capture.stem + '.garment')).is_file():
                matrices = {(t, slot): struct.pack('<2I', fighter, len(data)//64) + data
                            for t, slot, fighter, data in fit.garment_poses(gear)}
                for t in selected:
                    for slot in (1, 2):
                        if (t, slot) not in matrices:
                            raise ValueError(f'Missing garment reference at tick {t} for slot {slot}')
                        payload.write(matrices[t, slot])
            payload.seek(0)
            workers = max(1, int(os.environ.get('COMBATE_NATIVE_JOBS', (os.cpu_count() or 2) // 2)))
            writes = deque()
            with (ThreadPoolExecutor(workers) as pool,
                  subprocess.Popen(command, cwd=stage, stdin=payload, stdout=subprocess.PIPE) as process):
                timings = iter(map(int, process.stdout.readline().split()))
                stops = {tick: freeze for tick, freeze in zip(timings, timings) if tick in selected}
                events = list(stops)
                anchor = next((tick for tick in events if stops[tick]), events[0] if events else marker)
                release = anchor + stops.get(anchor, 0)
                keys = {selected[0], selected[-1]}
                for moment in [anchor, release+5, release+13, *events, anchor-2, anchor//2]:
                    if len(keys) == 6:
                        break
                    keys.add(min(selected, key=lambda t: abs(t-moment)))
                    if focus:
                        tick = focus['tick']
                        keys.update(t for t in (tick - 1, tick, tick + 1) if t in selected)
                        break
                while len(keys) < min(6, len(selected)):
                    keys.add(max(selected, key=lambda t: min(abs(t-k) for k in keys)))
                keys = sorted(keys)
                images = {v: [] for v in views}
                for tick in selected:
                    for view in views:
                        frame = process.stdout.read(width * height * 3)
                        if len(frame) != width * height * 3:
                            raise ValueError(f'Render stopped at tick {tick}')
                        if tick in keys:
                            images[view].append(frame)
                        writes.append(pool.submit(png, stage / view / f'{tick:04}.png', width, height, frame))
                        if len(writes) > 2 * workers:
                            writes.popleft().result()
                for write in writes:
                    write.result()
                if process.stdout.read(1) or process.wait():
                    raise ValueError('Unexpected renderer output')
        if all_angles:
            rows = list(images.values())
        else:
            pictures = next(iter(images.values()))
            columns = 3 if len(keys) == 6 else len(keys)
            rows = [pictures[i:i+columns] for i in range(0, len(keys), columns)]
        sheet(stage / 'contact-sheet.png', rows, width, height)
        report = dict(capture=capture.name, sha256=digest, source=source, ticks=selected, views=views, events=events,
                      keyframes=keys, width=width, fps=60, model='CPU preview, approximate skin, cloth and face')
        if focus:
            report['focus'] = focus
        if reference:
            report['comparison'] = compare(reference, capture, stage)
        (stage / 'report.json').write_text(json.dumps(report, indent=2) + '\n')
        template = (ROOT / 'combat/player.html').read_text()
        playback = {k: report[k] for k in ('ticks', 'views', 'events', 'fps')}
        playback['previous'] = previous
        if focus:
            playback['focus'] = focus
        player = template.replace('EXCHANGE_DATA', json.dumps(playback))
        (stage / 'index.html').write_text(player.replace('EXCHANGE_TITLE', html.escape(capture.stem)))
        stage.rename(folder)
    return dict(report, player=str(folder / 'index.html'), sheet=str(folder / 'contact-sheet.png'))


def main():
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument('capture', type=Path, nargs='?')
    cli.add_argument('--output', type=Path)
    cli.add_argument('--bundle', type=Path, metavar='FILE', help='Write a private Linux worker kit with both models')
    cli.add_argument('--source', type=Path, help='Use the simulation and replay format from this checkout for --bundle')
    cli.add_argument('--width', type=int, default=768)
    cli.add_argument('--ticks', type=lambda s: [int(n) for n in s.split(',')])
    cli.add_argument('--before', type=Path, help='Show a matching earlier preview directory alongside this one')
    cli.add_argument('--reference', type=Path, help='Unreal fitted report directory for the identical capture')
    group = cli.add_mutually_exclusive_group()
    group.add_argument('--all-angles', action='store_true')
    group.add_argument('--camera', type=float, nargs=2, metavar=('ORBIT', 'TILT'))
    args = cli.parse_args()
    if args.bundle:
        if args.capture or args.output:
            cli.error('--bundle is a separate export operation')
        bundle(args.bundle, args.source)
        print(f'Private worker kit saved to {args.bundle}')
        return
    if args.source:
        cli.error('--source requires --bundle')
    if not args.capture or not args.output:
        cli.error('Provide a capture and --output DIR')
    if args.camera and (not all(map(math.isfinite, args.camera)) or not 1 <= args.camera[1] <= 90 or abs(args.camera[0]) > 360):
        cli.error('Use an orbit of -360 to 360 and a tilt of 1 to 90 degrees')
    report = render(args.capture, args.output, width=args.width, ticks=args.ticks, reference=args.reference,
                    all_angles=args.all_angles, camera=args.camera, before=args.before)
    print(f"CPU preview: {report['player']}\nContact sheet: {report['sheet']}")
    if 'comparison' in report:
        print(json.dumps(report['comparison'], indent=2))
