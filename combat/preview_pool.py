"""Verify and preview moves in parallel, locally or on private Boat workers."""

import argparse
from concurrent.futures import ThreadPoolExecutor
import json
import os
from pathlib import Path
import re
import secrets
import shutil
import subprocess
import sys
import tarfile
import tempfile

import batch
import native
import preview
import remote
import verify_move


def options(modes):
    cli = modes.add_parser('render', help='Send a private model kit and render moves on Linux')
    arguments(cli)
    cli.set_defaults(boat=True, strict=True, workers=2)


def arguments(cli):
    cli.add_argument('folder', type=Path)
    cli.add_argument('moves', nargs='+')
    cli.add_argument('--workers', type=int, choices=range(1, 9), default=8,
                     help='Maximum parallel moves, capped at two locally')
    cli.add_argument('--all-angles', action='store_true')
    cli.add_argument('--mirrors', action='store_true')
    cli.add_argument('--focus-jump', action='store_true', help='Preview each move’s largest reported joint jump')
    cli.add_argument('--dry-run', action='store_true', help='List the inputs without reserving machines')
    cli.set_defaults(jobs=2, strict=False)


def main():
    cli = argparse.ArgumentParser(description=__doc__)
    arguments(cli)
    cli.add_argument('--boat', action='store_true',
                     help='Send the private kit to available included Boat workers, otherwise run locally')
    return dispatch(cli.parse_args())


def prepare(args):
    preview.models()
    if args.folder.exists():
        raise ValueError('Choose a new preview directory')
    args.source = batch.signature()
    catalog = batch.catalog(batch.build(args.source))[2]
    args.moves = list(dict.fromkeys(verify_move.resolve_drills(m, catalog, [], False)[0] for m in args.moves))
    if any(not re.fullmatch('[a-z0-9-]+', m) for m in args.moves):
        raise ValueError('Invalid move name')
    args.workers = min(args.workers, len(args.moves))


def dispatch(args):
    prepare(args)
    reason = None
    if args.boat:
        remote.CACHE.mkdir(exist_ok=True, parents=True)
        with (remote.CACHE / 'lock').open('a+b') as lock:
            native._lock(lock)
            transient = not remote.SESSION.exists()
            try:
                if transient:
                    limits = json.loads(remote.boat('limits', '--all', timeout=12))
                    minutes = 30 if args.strict else 5
                    count = min(args.workers, remote.capacity(limits, minutes))
                    if count == 0:
                        reason = f'No included Boat capacity for a {minutes}-minute worker'
                else:
                    pool = remote.machines()
                    count = min(args.workers, len(pool))
            except (ValueError, OSError, subprocess.SubprocessError) as error:
                count, reason = 0, str(error)
            if args.dry_run and (count or args.strict):
                return plan(args, 'boat', count, reason)
            if count:
                if transient:
                    pool = remote.reserve(count, minutes)
                try:
                    args.jobs = min(args.jobs, *(m['vcpu'] for m in pool))
                    return execute(args, count, pool)
                finally:
                    if transient:
                        remote.close()
            if args.strict:
                raise ValueError(reason)
    budget = max(1, (os.cpu_count() or 2) // 2)
    if 'COMBATE_NATIVE_JOBS' in os.environ:
        budget = min(budget, int(os.environ['COMBATE_NATIVE_JOBS']))
        if budget < 1:
            raise ValueError('COMBATE_NATIVE_JOBS must be positive')
    count = min(args.workers, 2, budget)
    args.jobs = budget // count
    if args.dry_run:
        return plan(args, 'local', count, reason)
    if reason:
        print(f'{reason}. Using local CPU previews.', file=sys.stderr)
    return execute(args, count)


def plan(args, backend, count, reason):
    files = [str(f.relative_to(batch.ROOT)) for f in preview.bundle_files()] if args.boat else []
    print(json.dumps(dict(moves=args.moves, backend=backend, workers=count, reason=reason, files=files), indent=2))


def preview_flags(args):
    return [flag for flag, enabled in (('--all-angles', args.all_angles), ('--mirrors', args.mirrors),
                                      ('--focus-jump', args.focus_jump)) if enabled]


def execute(args, count, pool=None):
    backend = 'boat' if pool else 'local'
    print(f'Backend: {backend}  Workers: {count}  Moves: {len(args.moves)}', file=sys.stderr, flush=True)
    folder = args.folder.resolve()
    folder.mkdir(parents=True)
    if pool:
        run(args, pool)
    else:
        def local(move):
            command = [sys.executable, batch.ROOT / 'combat/cli.py', 'verify-move', move,
                       '--record', folder / move, '--render', '--json', *preview_flags(args)]
            result = subprocess.run(command, stdout=subprocess.DEVNULL, env=dict(os.environ, COMBATE_NATIVE_JOBS=str(args.jobs)))
            if result.returncode and not (folder / move / 'verify-move.json').is_file():
                raise ValueError(f'Could not verify {move}')
            print(folder / move / 'preview/index.html', flush=True)

        with ThreadPoolExecutor(max_workers=count) as workers:
            list(workers.map(local, args.moves))
    results = []
    for move in args.moves:
        dest = folder / move
        data = json.loads((dest / 'verify-move.json').read_bytes())
        render = data['renders'][0]
        if (data['move'] != move or render['source'] != args.source or
                json.loads((dest / 'plan.json').read_bytes())['source'] != args.source):
            raise ValueError(f'Inconsistent simulation for {move}')
        results.append(dict(move=move, trials=data['summary']['trials'], failed=data['summary']['failed'],
                            player=render['player'], sheet=render['sheet'], report=str(dest / 'verify-move.json')))
    if batch.signature() != args.source:
        raise ValueError('Simulation changed during review')
    summary = dict(backend=backend, workers=count, source=args.source, results=results)
    (folder / 'review.json').write_text(json.dumps(summary, indent=2) + '\n')
    print(folder / 'review.json')
    return int(any(r['failed'] for r in results))


def receive(archive, folder, move, source):
    with tempfile.TemporaryDirectory(dir=folder) as tmp:
        stage = Path(tmp) / 'move'
        size = 0
        with tarfile.open(archive, 'r:') as files:
            for item in files:
                path = Path(item.name)
                if path.is_absolute() or '..' in path.parts or path.parts[:1] != ('move',):
                    raise ValueError('Unexpected render path')
                if item.isdir():
                    continue
                size += item.size
                if not item.isfile() or size > 1024**3 or item.size > 64 * 1024**2:
                    raise ValueError('Invalid render file')
                target = Path(tmp) / path
                target.parent.mkdir(parents=True, exist_ok=True)
                with files.extractfile(item) as src, target.open('xb') as dst:
                    shutil.copyfileobj(src, dst)
        result = json.loads((stage / 'verify-move.json').read_text())
        report = json.loads((stage / 'preview/report.json').read_text())
        name = report['capture']
        if (result['move'] != move or report['source'] != source or not re.fullmatch('[a-zA-Z0-9_-]+[.]cmb', name)
                or batch.digest((stage / 'part-1' / name).read_bytes()) != report['sha256']):
            raise ValueError('Mismatched worker result')
        dest = folder / move
        for key, file in [('player', 'index.html'), ('sheet', 'contact-sheet.png')]:
            result['renders'][0][key] = str(dest / 'preview' / file)
        (stage / 'verify-move.json').write_text(json.dumps(result, indent=2) + '\n')
        stage.rename(dest)
        print(dest / 'preview/index.html', flush=True)


def run(args, pool):
    folder = args.folder.resolve()
    flags = ''.join(' ' + flag for flag in preview_flags(args))
    with tempfile.TemporaryDirectory(dir=remote.CACHE) as tmp:
        kit = Path(tmp) / 'kit.tgz'
        preview.bundle(kit)
        boxes = pool[:args.workers]

        def worker(pair):
            i, box = pair
            machine = box['id']
            work = '/home/user/cpu-' + secrets.token_hex(10)
            remote.boat('files', 'put', machine, str(kit), work + '.tgz')
            try:
                remote.execute(machine, f'mkdir {work}; cd {work}; tar xzf {work}.tgz')
                for move in args.moves[i::len(boxes)]:
                    script = (f'cd {work}; mkdir {move}; cd {move}; '
                              f'COMBATE_NATIVE_JOBS={args.jobs} "$py" ../combat/cli.py verify-move {move} '
                              f'--record move --render{flags} >verify.log || test -f move/verify-move.json; '
                              'tar cf result.tar move')
                    remote.execute(machine, script)
                    result = Path(tmp) / f'{move}.tar'
                    remote.boat('files', 'get', machine, f'{work}/{move}/result.tar', str(result), timeout=300)
                    receive(result, folder, move, args.source)
            finally:
                remote.execute(machine, f'rm -rf {work} {work}.tgz')
        remote.parallel(list(enumerate(boxes)), worker)
