"""Run the selected exchanges once per distinct simulation on private Boat workers."""

import argparse
from concurrent.futures import ThreadPoolExecutor, as_completed
from contextlib import contextmanager
import csv
import json
import os
from pathlib import Path
import platform
from queue import Queue
import subprocess
import sys
import tempfile


def options(actions):
    import batch
    test = actions.add_parser('test', help='Verify branches in parallel on Boat without uploading to lab history.')
    test.add_argument('folder', type=Path, help='New folder for replays and report.json')
    test.add_argument('names', nargs='+', help='Workspaces from one snapshot. The first is the reference.')
    test.add_argument('--dry-run', action='store_true', help='Show shared runs without contacting Boat.')
    test.add_argument('--local', action='store_true', help='Use native processes on this computer instead of Boat.')
    test.add_argument('--reuse', type=Path, help='Recheck and reuse matching runs from a previous workspace test folder.')
    test.add_argument('--workers', type=int, default=2, choices=range(1, 9), metavar='1…8',
                      help='Maximum simultaneous Boat or local workers (default 2)')
    test.add_argument('-j', '--jobs', type=int, default=3, help='Native jobs per worker')
    batch.selection_options(test)
    compare = actions.add_parser('compare', help='Check two saved runs and separate changed results from changed tests.')
    compare.add_argument('before', type=Path)
    compare.add_argument('after', type=Path)
    compare.add_argument('--json', action='store_true', help='Include all differences and case IDs.')


def branch(request):
    sys.path[0] = str(Path.cwd() / 'combat')
    import batch
    import remote
    import scenarios
    args = argparse.Namespace(**request['selection'], mode='test', retries=1)
    args.pack = [Path(p) for p in args.pack]

    def stamp():
        scenes = scenarios.load(args.pack)
        missing = {'pack-' + name for name in args.scenario or []} - scenes.keys()
        if missing:
            raise ValueError(f'No matching scenario in --pack for {sorted(missing)}')
        return dict(source=batch.signature(), runner=batch.digest(remote.HERE.read_bytes()),
                    packs=batch.digest(batch.canonical(scenes)), target=request['target'])

    current = stamp()
    if 'worker' not in request:
        print(json.dumps(current))
        return
    if current != request['stamp']:
        raise ValueError('Branch inputs changed since the test plan was made')
    args.folder = Path(request['folder'])
    worker = request['worker']
    try:
        if worker is None:
            os.environ['COMBATE_NATIVE_JOBS'] = str(args.jobs)
            args.parts = args.part = 1
            batch.plan(args)
            batch.work(args)
            batch.merge(args)
        else:
            args.jobs = min(args.jobs, worker['vcpu'])
            with tempfile.TemporaryDirectory(dir=args.folder.parent) as tmp:
                remote.CACHE = Path(tmp)
                remote.CATALOG = remote.CACHE / 'catalog.json'
                build = batch.canonical([current['source'], current['runner']])
                remote.WORK += '-workspace-' + batch.digest(build)[:16]
                remote.distribute(args, [worker])
    except ValueError as exc:
        if 'failed expectations. Replays retained.' not in str(exc) or not (args.folder / 'summary.csv').is_file():
            raise
        with (args.folder / 'summary.csv').open(newline='') as stream:
            if not any(row['errors'] for row in csv.DictReader(stream)):
                raise
    if stamp() != current:
        raise ValueError('Branch inputs changed during verification')


def invoke(root, selection, target, **extra):
    command = [sys.executable, '-B', Path(__file__).resolve()]
    result = subprocess.run(command, cwd=root, input=json.dumps(dict(selection=selection, target=target, **extra)),
                            capture_output=True, text=True)
    if result.returncode:
        detail = (result.stderr or result.stdout).strip()[-1200:]
        raise ValueError(f'{root.name} — {detail}')
    if not extra:
        return json.loads(result.stdout)


@contextmanager
def workers(limit, local):
    if local or not limit:
        yield [None] * limit
        return
    import native
    import remote
    remote.CACHE.mkdir(parents=True, exist_ok=True)
    with (remote.CACHE / 'lock').open('a+b') as lock:
        native._lock(lock)
        if remote.SESSION.exists():
            yield remote.machines()[:limit]
            return
        limits = json.loads(remote.boat('limits', '--all'))
        count = min(limit, limits['maxActiveSandboxes'] - limits['activeSandboxes'])
        if count < 1:
            raise ValueError('All Boat slots are occupied. Existing sessions were left alone.')
        pool = remote.reserve(count, 30)
        try:
            yield pool
        finally:
            remote.close()


def cached(folder, selection, owners):
    import batch
    import workspace_results as results
    if folder is None:
        return {}
    try:
        previous = json.loads((folder / 'report.json').read_bytes())
        if previous['format'] != 1 or previous.pop('checksum') != batch.digest(batch.canonical(previous)):
            raise ValueError('Workspace report changed or incomplete')
        if 'workspace inputs' in previous['errors']:
            raise ValueError('Use a workspace report from stable inputs')
        if dict(previous['selection'], jobs=selection['jobs']) != selection:
            return {}
        matches = {}
        for name, saved in previous['results'].items():
            stamp = previous['inputs'][name]
            root = owners.get(batch.canonical(stamp))
            if root is not None and saved['source'] == stamp['source']:
                matches[root.name] = saved
    except (AttributeError, KeyError, TypeError) as exc:
        raise ValueError(f'Invalid workspace report in {folder}') from exc

    def recheck(saved):
        run = results.read(saved['folder'])
        if results.summary(run) != saved:
            raise ValueError(f"Saved run changed in {saved['folder']}")
        return run

    with ThreadPoolExecutor(max_workers=2) as pool:
        return dict(zip(matches, pool.map(recheck, matches.values())))


def test(args, roots, conflicts):
    import batch
    import workspace_results as results
    if args.jobs < 1:
        raise ValueError('Choose at least one native job per worker')
    if args.bots < 0 or args.seed < 0 or args.seed + args.bots > 2**32:
        raise ValueError('Bot count must be nonnegative and seeds must fit in 32 bits')
    selection = {k: getattr(args, k) for k in ('suite', 'move', 'scenario', 'case', 'drill', 'mirrors', 'bots', 'seed', 'jobs')}
    selection['pack'] = [str(p) for p in args.pack or []]
    folder = args.folder.resolve()
    target = f'{platform.system()}-{platform.machine()}' if args.local else 'Boat'

    def plan():
        with ThreadPoolExecutor(max_workers=min(4, len(roots))) as pool:
            return dict(zip(roots, pool.map(lambda root: invoke(root, selection, target), roots)))

    stamps = plan()
    owners, runs = {}, {}
    for root, stamp in stamps.items():
        owner = owners.setdefault(batch.canonical(stamp), root)
        runs[root.name] = owner.name
    verified = cached(args.reuse, selection, owners)
    pending = [root for root in owners.values() if root.name not in verified]
    report = dict(format=1, reference=roots[0].name, runs=runs, selection=selection, conflicts=conflicts,
                  reused=list(verified), scheduled=[root.name for root in pending],
                  inputs={root.name: stamp for root, stamp in stamps.items()})
    if args.dry_run:
        print(json.dumps(report, indent=2))
        return
    for name, owner in runs.items():
        if name != owner:
            print(f'{name} shares the native replay run with {owner}.', flush=True)
    for name, run in verified.items():
        print(f"{name}  Rechecked {len(run['cases'])} saved replays in {run['folder']}.")
    if conflicts:
        print('Overlapping edits need resolution before combining these branches.', file=sys.stderr)
    if folder.exists():
        raise ValueError('Choose a new workspace test folder')
    available = Queue()
    errors = {}

    limit = min(args.workers, len(pending))
    execution = selection
    if args.local and limit:
        cpus = os.cpu_count() or 1
        budget = min(cpus, int(os.environ.get('COMBATE_NATIVE_JOBS', cpus)))
        if budget < 1:
            raise ValueError('COMBATE_NATIVE_JOBS must be positive')
        limit = min(limit, budget)
        execution = dict(selection, jobs=min(args.jobs, budget // limit))

    def execute(root):
        machine = available.get()
        try:
            print(f'Verifying {root.name} on {target}…', flush=True)
            worker = None if machine is None else dict(id=machine['id'], vcpu=machine['vcpu'])
            invoke(root, execution, target, worker=worker,
                   stamp=stamps[root], folder=str(folder / root.name))
        finally:
            available.put(machine)
        run = results.read(folder / root.name)
        if run['source'] != stamps[root]['source']:
            raise ValueError('Result source differs from the tested simulation')
        return run

    with workers(limit, args.local) as machines:
        if pending and not machines:
            raise ValueError('No workers available for pending branches')
        folder.mkdir(parents=True, mode=0o700)
        for machine in machines:
            available.put(machine)
        with ThreadPoolExecutor(max_workers=max(1, len(machines))) as pool:
            jobs = {pool.submit(execute, root): root.name for root in pending}
            for future in as_completed(jobs):
                name = jobs[future]
                try:
                    verified[name] = future.result()
                    info = results.summary(verified[name])
                    print(f"{name}  {info['verified']} verified, {len(info['failures'])} failed expectations.", flush=True)
                except (ValueError, OSError, subprocess.SubprocessError) as exc:
                    errors[name] = str(exc)
                    print(f'{name} failed — {exc}', file=sys.stderr)
    try:
        if stamps != plan():
            errors['workspace inputs'] = 'Workspace inputs changed. Repeat on stable sources before combining.'
    except (ValueError, OSError, subprocess.SubprocessError) as exc:
        errors['workspace inputs'] = f'Could not recheck workspace inputs — {exc}'
    if 'workspace inputs' in errors:
        print(errors['workspace inputs'], file=sys.stderr)
    report['errors'] = errors
    report['results'] = {name: results.summary(run) for name, run in verified.items()}
    report['comparisons'] = {}
    reference = roots[0].name
    for name, info in report['results'].items():
        for key in info['failures'][:3]:
            print(f"{name}  {key} — {verified[name]['cases'][key]['summary']['errors']}", file=sys.stderr)
    if reference in verified and 'workspace inputs' not in errors:
        for root in list(owners.values())[1:]:
            if root.name in verified:
                try:
                    diff = results.difference(verified[reference], verified[root.name])
                except (ValueError, OSError, csv.Error) as exc:
                    errors[f'compare {root.name}'] = str(exc)
                    print(f'Comparison failed for {root.name} — {exc}', file=sys.stderr)
                    continue
                report['comparisons'][root.name] = diff
                print(f'{reference} → {root.name}')
                results.describe(diff)
    report['checksum'] = batch.digest(batch.canonical(report))
    batch.write(folder / 'report.json', batch.canonical(report) + b'\n')
    print(f"Local results only. See {folder / 'report.json'}")
    return int(bool(errors) or any(run['failures'] for run in report['results'].values()))


if __name__ == '__main__':
    try:
        branch(json.load(sys.stdin))
    except (OSError, ValueError, subprocess.SubprocessError) as exc:
        raise SystemExit(str(exc))
