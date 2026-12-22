"""Keep replay-verified Combate tests in the private lab history."""

import argparse
import csv
import datetime
import io
import json
import math
import os
from pathlib import Path
import re
import subprocess
import sys
import tempfile

import batch
import scenarios

LAB = Path.home() / 'Library/Application Support/CombateLab'
CLIENT = LAB / 'client/agent/fight-tests.mjs'
PENDING = LAB / 'pending-fight-tests'
ENABLED = LAB / 'fight-tests-enabled'
SHA = re.compile('[0-9a-f]{64}')
METRICS = set(batch.PEAKS) | {'p1_hp', 'p2_hp', 'rear_to_lead_mm'}


def checked_inputs(t, parts):
    fields = {'name', 'player', 'rival', 'slot', 'seed', 'ticks'}
    if set(t) - {'key', 'part', 'scenario', 'drill'} != fields:
        raise ValueError('Invalid trial fields')
    data = {k: t[k] for k in fields}
    if (not re.fullmatch('[a-z][a-z0-9-]{0,63}', t['name'])
            or any(type(t[k]) is not int for k in ('part', 'player', 'rival', 'slot', 'seed', 'ticks'))
            or not 1 <= t['part'] <= parts or not 1 <= t['ticks'] <= 600
            or any(t[k] not in (0, 1) for k in ('player', 'slot', 'rival'))
            or not 0 <= t['seed'] < 2**32 or (t['name'] != 'bots' and t['seed'])
            or t['key'] != batch.trial_key(t['name'], t['seed'], t['player'], t['rival'], t['slot'])):
        raise ValueError('Invalid trial identity')
    if 'scenario' in t or t['name'].startswith('pack-'):
        scene = t['scenario']
        expect = scene.get('expect', {})
        scenarios.encode(scene, t['slot'])
        if (t['name'] != 'pack-' + scene['name'] or t['ticks'] != scene['ticks']
                or any(not re.fullmatch(r"[A-Za-z0-9 '.-]{0,64}", value)
                       for field in ('actions', 'sites') for value in expect.get(field, []))):
            raise ValueError('Invalid scenario')
        data['scenario'] = scene
    if 'drill' in t:
        spec = t['drill']
        if ('scenario' in t or t['name'] == 'bots' or not isinstance(spec, dict) or
                set(spec) != {'sha256', 'family', 'kind'} or not SHA.fullmatch(spec['sha256']) or
                spec['family'].removesuffix('-grappler') not in ('combat', 'movement', 'move') or
                spec['kind'] not in ('drill', 'strike', 'follow', 'throw', 'clinch') or
                (spec['family'].endswith('-grappler') and t['player'] != 0)):
            raise ValueError('Invalid drill fingerprint')
        data['drill'] = spec
    return data


def verified(folder):
    folder = Path(folder)
    plan = json.loads((folder / 'plan.json').read_bytes())
    if plan['format'] != 1 or not SHA.fullmatch(plan['source']) or not plan['trials']:
        raise ValueError('Expected a verified combat plan')
    run = batch.digest(batch.canonical(plan))
    seen = set()
    rows = []
    stream = io.StringIO()
    writer = None
    for t in plan['trials']:
        inputs = checked_inputs(t, plan['parts'])
        k = t['key']
        if k in seen:
            raise ValueError('Duplicate trial')
        seen.add(k)
        part = folder / f"part-{t['part']}"
        result = batch.check(part, t, run)
        summary = result['summary']
        metrics = {key: value for key, value in summary.items() if key not in ('events', 'errors')}
        if (not {'elbow_mm', 'wrist_mm', 'knee_mm', 'p1_hp', 'p2_hp'} <= metrics.keys() <= METRICS
                or any(type(v) not in (float, int) or not math.isfinite(v) for v in metrics.values())
                or not re.fullmatch('[A-Za-z0-9_.-]{1,64}', result['platform'])
                or not SHA.fullmatch(result['state'])
                or type(result['marker']) is not int or not 0 <= result['marker'] <= t['ticks']
                or any(not re.fullmatch(r"""[a-zA-Z0-9_ .,|'"+=<>\[\]()-]*""", summary[key])
                       for key in ('events', 'errors'))):
            raise ValueError(f'Invalid test measurements for {k}')
        row = dict(case=k, part=t['part'], ticks=t['ticks'], peak_tick=result['marker'],
                   platform=result['platform'], **summary, state=result['state'], capture=f'{part.name}/{k}.cmb')
        if writer is None:
            writer = csv.DictWriter(stream, row, lineterminator='\n')
            writer.writeheader()
        writer.writerow(row)
        reasons = ['verified']
        if summary['errors']:
            reasons.append('failed-expectation')
        moment = datetime.datetime.fromtimestamp((part / f'{k}.json').stat().st_mtime, datetime.timezone.utc)
        rows.append(dict(source_sha256=plan['source'], input_sha256=batch.digest(batch.canonical(inputs)),
                         plan_sha256=run, case_id=k, inputs=inputs, platform=result['platform'],
                         state_sha256=result['state'], trace_sha256=result['csv'], capture_sha256=result['cmb'],
                         peak_tick=result['marker'], metrics=metrics, events=summary['events'], errors=summary['errors'],
                         reasons=reasons, recorded_at=moment.isoformat()))
    if (folder / 'summary.csv').read_bytes() != stream.getvalue().encode():
        raise ValueError('Mismatched merged summary')
    if len(list(folder.glob('part-*/*.json'))) != len(rows):
        raise ValueError('Unexpected trial files')
    return rows


def private_queue():
    if PENDING.is_symlink() or PENDING.stat().st_uid != os.getuid() or PENDING.stat().st_mode & 0o077:
        raise ValueError('The pending test folder must be private')


def stage(rows):
    PENDING.mkdir(mode=0o700, parents=True, exist_ok=True)
    private_queue()
    data = batch.canonical(rows)
    target = PENDING / (batch.digest(data) + '.json')
    with tempfile.TemporaryDirectory(dir=PENDING) as tmp:
        staged = Path(tmp) / 'tests'
        with staged.open('xb') as f:
            os.fchmod(f.fileno(), 0o600)
            f.write(data)
            f.flush()
            os.fsync(f.fileno())
        staged.replace(target)
    return target


def pending():
    return sorted(PENDING.glob('*.json'), key=lambda p: p.name)


def flush():
    if not PENDING.exists():
        return 0
    import fcntl
    private_queue()
    failures = []
    with (PENDING / 'sync.lock').open('a') as lock:
        fcntl.flock(lock, fcntl.LOCK_EX)
        for path in pending():
            if path.is_symlink() or not SHA.fullmatch(path.stem):
                failures.append('Unexpected queue file')
                continue
            data = path.read_bytes()
            if batch.digest(data) != path.stem:
                failures.append(f'Checksum mismatch for {path.name}')
                continue
            result = subprocess.run(['node', CLIENT], input=data, capture_output=True, timeout=45)
            if result.returncode:
                code = re.search(rb'PlanetScale upload failed ([A-Z0-9_]{3,32})', result.stderr)
                error = code[1].decode() if code else 'NO_RECEIPT'
                failures.append(f'{path.name} ({error})')
                if error not in ('CONFLICT', 'UNSUPPORTED_DATA', '23514', '22001'):
                    break
                continue
            receipt = json.loads(result.stdout)
            if receipt['verified'] != len(json.loads(data)):
                raise ValueError('Incomplete database receipt')
            path.unlink()
            print(f"PlanetScale confirmed {receipt['verified']} fight tests, {receipt['added']} new.", file=sys.stderr)
    if failures:
        raise ValueError('PlanetScale sync pending. ' + ', '.join(failures))
    return 0


def repository(folder):
    result = subprocess.run(['git', '-C', folder, 'rev-parse', '--path-format=absolute', '--show-toplevel', '--git-common-dir'],
                            capture_output=True, text=True)
    lines = result.stdout.splitlines()
    if result.returncode or len(lines) != 2 or Path(lines[0]).resolve() != Path(folder).resolve():
        return None
    return Path(lines[1]).resolve()


def active():
    try:
        if not ENABLED.is_file() or ENABLED.is_symlink():
            return False
        enabled = ENABLED.read_text().strip()
        if enabled == str(batch.ROOT):
            return True
        shared = repository(enabled) if Path(enabled).is_absolute() else None
        return shared is not None and shared == repository(str(batch.ROOT))
    except (OSError, UnicodeError):
        print('Cannot read the Combate Lab setting. Automatic upload disabled.', file=sys.stderr)
        return False


def completed(folder):
    try:
        stage(verified(folder))
    except Exception as exc:
        print(f'Could not queue tests ({type(exc).__name__}). Keep the run and retry with ./combate history import "{folder}".', file=sys.stderr)
        return
    try:
        flush()
    except Exception as exc:
        print(f'PlanetScale pending ({type(exc).__name__}). Tests saved locally for automatic retry or ./combate history sync.', file=sys.stderr)


def report(args):
    if not active():
        raise ValueError('Combate Lab is not configured for this checkout')
    command = ['node', Path(__file__).with_name('history_read.mjs')]
    if args.include_fixed:
        command.append('--include-fixed')
    if args.input:
        if not SHA.fullmatch(args.input):
            raise ValueError('Use the 64-character input_sha256 from history failures --json')
        command.extend(['--input', args.input])
    result = subprocess.run(command, capture_output=True, timeout=30)
    if result.returncode:
        raise ValueError('Cannot read Combate Lab history. Check the private lab client and connection.')
    data = json.loads(result.stdout)
    cases = {}
    failures = data['failures']
    data['truncated'] = len(failures) > 100
    del failures[100:]
    for failure in failures:
        key = failure['case_id']
        inputs = json.loads(failure.pop('spec'))
        trial = dict(**inputs, key=key, part=1)
        if batch.digest(batch.canonical(checked_inputs(trial, 1))) != failure['input_sha256']:
            raise ValueError(f'Input fingerprint mismatch for {key}')
        if args.scan and cases.setdefault(key, inputs) != inputs:
            raise ValueError(f'Multiple versions of {key}. Select one with --input from history failures --json.')
    if args.scan and failures:
        if data['truncated']:
            print('Scanning the 100 most recent failures, open first.', file=sys.stderr)
        import remote
        return remote.main(['scan', *(['--json'] if args.json else [])], recheck=cases)
    if args.json:
        print(json.dumps(data))
        return
    print(f"{data['results']} recorded results · {data['inputs']} inputs · {data['builds']} builds")
    for row in failures:
        status = 'passed since' if row['recovered'] else 'open'
        print(f"{row['case_id']}  {row['platform']}  {row['input_sha256'][:10]}  {status}  {row['errors']}")
    if not failures:
        print('No failed expectations on the latest result per case and platform.')
    elif data['truncated']:
        print('Showing the 100 most recent failures.')


def main():
    parser = argparse.ArgumentParser(prog='combate history', description=__doc__)
    actions = parser.add_subparsers(dest='action')
    actions.add_parser('status', help='Show checkout activation and pending batch count.')
    review = actions.add_parser('failures', help='Read the latest failing cases per platform from the lab.')
    review.add_argument('--json', action='store_true')
    review.add_argument('--include-fixed', action='store_true', help='Include past failures that passed on a later build.')
    review.add_argument('--input', help='Select one exact input_sha256 when a name has multiple versions.')
    review.add_argument('--scan', action='store_true', help='Scan those inputs on private Boat workers without uploading.')
    actions.add_parser('sync', help='Retry queued uploads to the private lab.')
    actions.add_parser('check', help='Check a merged run locally without uploading.').add_argument('folder', type=Path)
    actions.add_parser('import', help='Verify a merged run and sync it to the lab.').add_argument('folder', type=Path)
    args = parser.parse_args()
    if args.action == 'failures':
        return report(args)
    if args.action == 'check':
        rows = verified(args.folder)
        print(f'{len(rows)} verified tests, {sum(bool(r["errors"]) for r in rows)} failed expectations. No upload.')
        return
    if args.action in (None, 'status'):
        print('Automatic upload', 'enabled' if active() else 'disabled', f'· {len(pending())} pending batches')
        return
    if not active():
        raise ValueError('Fight test uploads are disabled for this checkout')
    if args.action == 'import':
        stage(verified(args.folder))
    return flush()


def run(command):
    if not active():
        return command()
    merge = batch.merge
    merged = None
    failed = None

    def track(args):
        nonlocal merged, failed
        summary = args.folder / 'summary.csv'
        previous = summary.stat() if summary.is_file() else None
        try:
            result = merge(args)
        except ValueError as error:
            if summary.is_file() and (previous is None or not os.path.samestat(previous, summary.stat())):
                failed = error
                merged = args.folder
            raise
        merged = args.folder
        return result

    batch.merge = track
    try:
        result = command()
    except ValueError as error:
        if error is failed:
            completed(merged)
        raise
    finally:
        batch.merge = merge
    if merged is not None:
        completed(merged)
    return result
