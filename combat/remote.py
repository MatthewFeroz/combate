"""Run combat checks on private, disposable Boat Linux machines."""

import argparse
import csv
from concurrent.futures import ThreadPoolExecutor
import datetime
import json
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

CACHE = batch.ROOT / '.build/boat'
SESSION = CACHE / 'session.json'
CATALOG = CACHE / 'catalog.json'
HERE = Path(__file__).resolve()
WORK = '/home/user/combate-trials'
PYTHON = 'py=$(command -v python3.15 || command -v python3)'
ACTIVE = ('ready', 'running', 'idle')


def boat(*args, timeout=90):
    exe = shutil.which('boat')
    if not exe:
        raise ValueError('Boat CLI not found. See https://boat.dev/install')
    proc = subprocess.run([exe, '--no-update', '--json', *args], stdin=subprocess.DEVNULL,
                          capture_output=True, text=True, timeout=timeout)
    if proc.returncode:
        message = proc.stderr.strip()
        try:
            error = json.loads(proc.stdout)
            message = error.get('stderr') or error.get('message') or message
        except (ValueError, AttributeError):
            pass
        diagnostic = re.search(r'(?m)^(?:.*?:\d+(?::\d+)?: (?:fatal )?error:|Scan failed for )', message)
        detail = message[diagnostic.start():][:1200] if diagnostic else message[-1200:]
        raise ValueError(f'Boat {args[0]} failed — {detail or "check boat status"}')
    return proc.stdout


def parallel(items, fn):
    with ThreadPoolExecutor(max_workers=len(items)) as pool:
        return list(pool.map(fn, items))


def capacity(limits, minutes):
    remaining = limits['creditBalanceSeconds']
    if limits.get('trialComputeCapSeconds') is not None:
        remaining = min(remaining, limits['trialComputeCapSeconds'] - limits['trialComputeUsedSeconds'])
    if not limits['canStart'] or limits.get('nextStartDollars') != 0:
        return 0
    slots = limits['maxActiveSandboxes'] - limits['activeSandboxes']
    starts = [item['remaining'] for item in limits['starts'].values() if isinstance(item, dict)]
    return max(0, min(slots, int(remaining // (minutes * 60)), *starts))


def reserve(count, minutes):
    if count > capacity(json.loads(boat('limits', '--all')), minutes):
        raise ValueError('Insufficient included Boat starts or machine time for this run')
    label = 'combate-' + secrets.token_hex(10)
    batch.write(SESSION, batch.canonical(dict(label=label, count=count)))

    def create(i):
        boat('new', '--name', f'{label}-{i}', '--label', f'job={label}', '--ttl', str(minutes*60),
             '--type', 'default', '--no-env', '--no-snapshots', '--no-monitoring', timeout=180)

    try:
        parallel(range(1, count+1), create)
        return machines()
    except BaseException:
        close()
        raise


def machines(partial=False):
    session = json.loads(SESSION.read_bytes())
    label = session['label']
    if not re.fullmatch(r'combate-[0-9a-f]{20}', label):
        raise ValueError('Unrecognized local Boat session')
    items = json.loads(boat('list', '--label', 'job=' + label))['sandboxes']
    active = []
    for item in items:
        if item['state'] in ('archived', 'stopped', 'deleted'):
            continue
        if (item['labels'].get('job') != label or item['access'] != 'owner' or item['visibility'] == 'shared' or
                item['snapshots'] or item['monitoring'] or item['holdsCreatorLogins'] or
                not re.fullmatch(label + r'-[1-9][0-9]*', item['name'])):
            raise ValueError('Unexpected machine in the Boat session. Check boat list.')
        active.append(item)
    if not partial and (len(active) != session['count'] or any(m['state'] not in ACTIVE for m in active)):
        raise ValueError('Boat session unavailable. Use combate boat status, then stop or start a fresh pool.')
    return sorted(active, key=lambda m: m['name'])


def close():
    if not SESSION.exists():
        return
    items = machines(partial=True)
    if items:
        parallel(items, lambda m: boat('delete', m['id'], '--yes'))
    SESSION.unlink()
    CATALOG.unlink(missing_ok=True)


def report_pool(items):
    if not items:
        print('No live Boat workers for this checkout.')
    for m in items:
        until = datetime.datetime.fromisoformat(m['archiveAfter'].replace('Z', '+00:00')).astimezone()
        print(f"{m['name']}  {m['state']}  {m['vcpu']} vCPU  auto-stop {until:%H:%M %Z}")


def execute(machine, script):
    result = json.loads(boat('exec', '--timeout', '540', machine, '--', 'bash', '-lc',
                             'set -eu -o pipefail; ' + PYTHON + '; ' + script, timeout=570))
    if not result['success'] or result.get('stdoutTruncated'):
        raise ValueError(f'Incomplete Boat command on {machine}')
    return result['stdout']


def inputs():
    return [*batch.simulation_files(), HERE]


def package(path):
    with tarfile.open(path, 'w:gz', compresslevel=1) as archive:
        for p in inputs():
            if p.is_symlink() or not p.is_file() or p.resolve() != p or not p.is_relative_to(batch.ROOT):
                raise ValueError(f'Expected a regular simulation input at {p}')
            archive.add(p, arcname=str(p.relative_to(batch.ROOT)), recursive=False)


def prepare(machine, archive, source):
    boat('files', 'put', machine, str(archive), '/home/user/trials.tgz')
    cmd = (f'mkdir -p {WORK}; cd {WORK}; tar xzf ../trials.tgz; '
           f'"$py" combat/remote.py catalog {source}')
    return execute(machine, cmd).splitlines()


def prepare_pool(ids, source, bundle):
    key = [ids, source, batch.digest(HERE.read_bytes())]
    if CATALOG.is_file():
        try:
            saved = json.loads(CATALOG.read_bytes())
            known, *build = saved['key']
            if build == key[1:] and isinstance(known, list) and set(ids) <= set(known):
                return batch.parse_catalog(saved['lines'])
        except (ValueError, KeyError, IndexError, AttributeError, TypeError):
            pass
        CATALOG.unlink()
    package(bundle)
    lines = parallel(ids, lambda box: prepare(box, bundle, source))
    if any(result != lines[0] for result in lines):
        raise ValueError('Workers disagree on the simulation catalog')
    catalog = batch.parse_catalog(lines[0])
    batch.write(CATALOG, batch.canonical(dict(key=key, lines=lines[0])))
    return catalog


def worker():
    mode, source, *rest = sys.argv[1:]
    if source != batch.signature():
        raise SystemExit('Simulation inputs changed in transit')
    if mode == 'catalog':
        binary = batch.build(source)
        subprocess.run([binary, '--catalog'], check=True)
        return
    part, jobs, retries = map(int, rest)
    folder = Path('out')
    manifest, run = batch.read_plan(folder)
    selected = [t for t in manifest['trials'] if t['part'] == part]
    if mode == 'scan':
        binary = batch.build(source)
        roster = batch.catalog(binary)
        for trial in selected:
            batch.check_definition(trial, roster)
        count = min(jobs, max(1, len(selected) // 32))
        chunks = [selected[i::count] for i in range(count)]
        groups = parallel(chunks, lambda chunk: batch.scan_trials(binary, source, chunk, 1))
        by_case = {row['case']: row for group in groups for row in group}
        rows = [by_case[t['key']] for t in selected]
        batch.write(folder / 'results.json', batch.canonical(dict(part=part, run=run, rows=rows)))
    elif mode == 'test':
        batch.work(argparse.Namespace(folder=folder, part=part, jobs=jobs, retries=retries))
        print(json.dumps(pack_results(folder, part, selected)))


def pack_results(folder, part, selected):
    sizes = []
    index = 0
    while index < len(selected):
        path = folder / f'results-{len(sizes)}.tar'
        with tarfile.open(path, 'w') as archive:
            while index < len(selected) and archive.offset < 32 * 1024**2:
                trial = selected[index]
                index += 1
                for ext in ('cmb', 'json', 'csv'):
                    name = trial['key'] + '.' + ext
                    archive.add(folder / f'part-{part}' / name, arcname=name, recursive=False)
        sizes.append(path.stat().st_size)
    return sizes


def download_results(machine, part, tmp, sizes):
    def download(job):
        index, size = job
        name = f'results-{index}.tar'
        for attempt in range(2):
            dest = tmp / f'part-{part}-{attempt}.{name}'
            try:
                boat('files', 'get', machine, f'{WORK}/out/{name}', str(dest), timeout=300)
                if not dest.is_file() or dest.stat().st_size != size:
                    raise ValueError('Incomplete archive')
                return dest
            except (ValueError, subprocess.TimeoutExpired) as error:
                if attempt:
                    raise ValueError(f'Failed to download part {part}, {name} ({size} bytes): {error}') from error

    with ThreadPoolExecutor(max_workers=3) as pool:
        return list(pool.map(download, enumerate(sizes)))


def receive(archives, folder, selected, run):
    expected = {t['key'] + '.' + ext for t in selected for ext in ('json', 'csv', 'cmb')}
    with tempfile.TemporaryDirectory(dir=folder.parent) as d:
        staging = Path(d)
        for archive in archives:
            with tarfile.open(archive, 'r:') as files:
                for item in files:
                    if item.name not in expected or not item.isfile() or item.size > 32 * 1024**2:
                        raise ValueError('Unexpected trial file in worker results')
                    expected.remove(item.name)
                    with files.extractfile(item) as src, (staging / item.name).open('xb') as dst:
                        shutil.copyfileobj(src, dst)
        if expected:
            raise ValueError('Worker returned an incomplete trial set')
        for t in selected:
            batch.check(staging, t, run)
        folder.mkdir(exist_ok=True)
        for path in staging.iterdir():
            path.replace(folder / path.name)


def run_part(machine, part, args, manifest, folder, tmp):
    run = batch.digest(batch.canonical(manifest))
    selected = [t for t in manifest['trials'] if t['part'] == part]
    script = f'cd {WORK}; mkdir -p out; '
    boat('files', 'put', machine, str(folder / 'plan.json'), WORK + '/plan.json')
    script += ('mv plan.json out/plan.json; '
               f'"$py" combat/remote.py {args.mode} {manifest["source"]} {part} {args.jobs} {args.retries}')
    output = execute(machine, script)
    if args.mode == 'test':
        sizes = json.loads(output.strip().rpartition('\n')[2])
        if (not isinstance(sizes, list) or not 1 <= len(sizes) <= len(selected)
                or any(type(size) is not int or size <= 0 for size in sizes)):
            raise ValueError('Invalid result archive sizes')
        archives = download_results(machine, part, tmp, sizes)
        return receive(archives, folder / f'part-{part}', selected, run)
    dest = tmp / f'part-{part}.results.json'
    boat('files', 'get', machine, WORK + '/out/results.json', str(dest), timeout=300)
    data = json.loads(dest.read_bytes())
    if (data['part'] != part or data['run'] != run or
            [(r['case'], r['ticks']) for r in data['rows']] != [(t['key'], t['ticks']) for t in selected]):
        raise ValueError(f'Mismatched scan part {part}')
    return data['rows']


def distribute(args, pool, collect=False):
    ids = [m['id'] for m in pool]
    if getattr(args, 'case', None):
        ids = ids[:len(set(args.case))]
    with tempfile.TemporaryDirectory(dir=CACHE) as directory:
        tmp = Path(directory)
        source = batch.signature()
        catalog = prepare_pool(ids, source, tmp / 'source.tgz')
        version, trials = batch.select_trials(args, catalog)
        ids = ids[:len(trials)]
        args.parts = len(ids)
        plan = batch.assign_parts(args.parts, source, version, trials)
        print(f'Running on {len(ids)} Boat Linux workers', file=sys.stderr, flush=True)
        if args.mode == 'scan':
            folder = tmp
            batch.write(folder / 'plan.json', batch.canonical(plan))
        else:
            args.folder = folder = args.folder or batch.trial_folder()
            batch.save_plan(folder, plan)
        try:
            parts = parallel(list(enumerate(ids, 1)), lambda p: run_part(p[1], p[0], args, plan, folder, tmp))
        except BaseException:
            CATALOG.unlink(missing_ok=True)
            raise
        if source != batch.signature():
            raise ValueError('Simulation changed during remote run')
        if args.mode == 'test':
            return batch.merge(args)
        rows = {row['case']: row for part in parts for row in part}
        ordered = [rows[t['key']] for t in plan['trials']]
        return ordered if collect else batch.report(ordered, args.json)


def match(args, pool):
    def record(name, run):
        options = argparse.Namespace(**{**vars(args), 'mode': 'test', 'folder': args.folder / name, 'parts': 1, 'part': 1})
        summary = options.folder / 'summary.csv'
        try:
            run(options)
        except ValueError:
            if not summary.is_file():
                raise
        with summary.open(newline='') as rows:
            return {row['case']: row['state'] for row in csv.DictReader(rows)}

    def here(options):
        batch.plan(options)
        batch.work(options)
        batch.merge(options)

    linux, local = parallel([('linux', lambda options: distribute(options, pool)), ('local', here)],
                            lambda side: record(*side))
    different = [case for case in linux if linux[case] != local.get(case)]
    print(f'{len(linux) - len(different)} of {len(linux)} trials identical on every tick here and on Linux')
    if different or linux.keys() != local.keys():
        raise ValueError(f'{len(different)} trials differ, starting with {", ".join(different[:5])}. '
                         f'See combate compare {args.folder}/linux {args.folder}/local')


def main(argv=None, *, recheck=None):
    import preview_pool
    parser = argparse.ArgumentParser(description=__doc__)
    modes = parser.add_subparsers(dest='mode', required=True)
    preview_pool.options(modes)
    start = modes.add_parser('start', help='Keep machines warm across commands')
    start.add_argument('--minutes', type=int, default=30, choices=range(5, 121), metavar='5…120')
    start.add_argument('--workers', type=int, choices=range(1, 9), default=2, metavar='1…8')
    modes.add_parser('status', help='Show just this checkout’s session')
    modes.add_parser('stop', help='Discard this checkout’s temporary workers and free the slots')
    modes.add_parser('files', help='List the exact source inputs that leave this computer')
    check = modes.add_parser('check', help='Search for movement outliers and verify the full suite plus the worst cases')
    check.add_argument('folder', type=Path, help='New results directory')
    check.add_argument('--jobs', '-j', type=int, default=3, help='Concurrent native jobs per machine')
    for action in ('scan', 'test', 'match'):
        p = modes.add_parser(action, help='Prove this computer and Linux simulate the same bits' if action == 'match' else
                             'Use the open session or two disposable Linux machines')
        batch.selection_options(p)
        p.add_argument('--jobs', '-j', type=int, default=3, help='Concurrent native jobs per machine')
        if action == 'scan':
            p.add_argument('--json', action='store_true')
            p.set_defaults(retries=0)
        else:
            p.add_argument('folder', type=Path, nargs='?' if action == 'test' else None)
            p.add_argument('--retries', type=int, default=1)
    args = parser.parse_args(argv)
    if recheck is not None:
        if args.mode != 'scan' or not recheck:
            raise ValueError('Only a scan can recheck existing test inputs')
        args.case = list(recheck)
        args.recheck = recheck
    if getattr(args, 'jobs', 1) < 1:
        parser.error('Use at least one job per machine')
    if args.mode in ('check', 'match') and args.folder.exists():
        parser.error(f'Use a new directory for a {args.mode}')
    if args.mode == 'render':
        return preview_pool.dispatch(args)
    if args.mode == 'files':
        for path in inputs():
            print(path.relative_to(batch.ROOT))
        print('Plus a plan containing selected drills, bot seeds and parsed scenario inputs.')
        return
    CACHE.mkdir(exist_ok=True, parents=True)
    with (CACHE / 'lock').open('a+b') as lock:
        native._lock(lock)
        if args.mode == 'status':
            return report_pool(machines(partial=True) if SESSION.exists() else [])
        if args.mode == 'stop':
            return close()
        if args.mode == 'start':
            if SESSION.exists() and not machines(partial=True):
                SESSION.unlink()
            return report_pool(machines() if SESSION.exists() else reserve(args.workers, args.minutes))
        transient = not SESSION.exists()
        workers = 1 if len(set(getattr(args, 'case', None) or [])) == 1 else 2
        pool = reserve(getattr(args, 'workers', workers), 30) if transient else machines()
        try:
            args.jobs = min(args.jobs, *(m['vcpu'] for m in pool))
            if args.mode == 'check':
                import campaign
                return campaign.run(args, pool, distribute)
            if args.mode == 'match':
                return match(args, pool)
            return distribute(args, pool)
        finally:
            if transient:
                close()


if __name__ == '__main__':
    worker()
