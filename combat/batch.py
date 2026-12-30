"""Scan native Combate exchanges or record and verify a batch of Studio captures."""

import argparse
import csv
import hashlib
import io
import itertools
import native
import scenarios
import json
import math
import os
from pathlib import Path
import platform
import shutil
import struct
import subprocess
import sys
import tempfile
import time
import zlib
from concurrent.futures import ThreadPoolExecutor, as_completed

ROOT = Path(__file__).resolve().parents[1]
UE = ROOT / 'unreal/Source/Combate/Private'
RIGS = [ROOT / 'assets' / (s + '.rig') for s in ('grappler', 'striker')]
SURFACES = [p.with_suffix('.surface') for p in RIGS]
SOURCES = [ROOT / 'tools/combat_lab.cpp', UE / 'CombatSession.cpp', UE / 'ExchangeFormat.cpp', UE / 'FightSimulation.cpp']
SUPPORT = ROOT / 'tools/support.py'
GAPS = ('rear_leg_gap_mm', 'rear_to_lead_mm')
PEAKS = ('elbow_mm', 'wrist_mm', 'flex_deg', 'knee_mm', 'ankle_mm',
         'rear_elbow_mm', 'rear_wrist_mm', 'rear_flex_deg', 'lead_knee_mm', 'lead_ankle_mm',
         'elbow_turn_deg', 'wrist_turn_deg', 'defender_roll_tick', 'knee_turn_deg', 'ankle_turn_deg',
         'recovery_over_deg', 'trunk_turn_deg', 'throw_press_mm') + GAPS


def digest(value):
    return hashlib.sha256(value).hexdigest()


def canonical(obj):
    return json.dumps(obj, sort_keys=True, allow_nan=False, separators=(',', ':')).encode()


def simulation_files():
    engine = ROOT / 'engine'
    files = SOURCES + RIGS + SURFACES + [SUPPORT, Path(__file__).resolve(), Path(scenarios.__file__).resolve(),
                                        Path(native.__file__).resolve()]
    files.extend(UE / p for p in ('CombatDrill.h', 'CombatSession.h', 'ExchangeFormat.h'))
    files.extend(engine / (p + '.cpp') for p in ('Body', 'Contact', 'Deform', 'Fall', 'Fight', 'Footwork',
                                                 'Game', 'Impact', 'Motion', 'Pose', 'Ragdoll', 'Rise', 'Rollback', 'SupportMesh',
                                                 'Throw'))
    files.extend(engine / (p + '.hpp') for p in ('Anatomy', 'Contact', 'Controls', 'Deform', 'Fight', 'Fitted', 'Game',
                                                 'Inspection', 'JabContact', 'Math', 'Motion', 'Ragdoll', 'Rollback',
                                                 'Studio', 'Tuning'))
    files.append(engine / 'LegProfiles.inl')
    files.append(engine / 'ThrowKeys.inl')
    return files


def signature(models=None):
    files = simulation_files()
    hashes = {}
    for p in files:
        data = models[RIGS.index(p)] if models and p in RIGS else p.read_bytes()
        if p not in RIGS + SURFACES:
            data = data.replace(b'\r\n', b'\n')
        hashes[p.relative_to(ROOT).as_posix()] = digest(data)
    return digest(canonical(hashes))


def write(path, data):
    path.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=path.parent) as tmp:
        staged = Path(tmp) / 'part'
        staged.write_bytes(data)
        staged.replace(path)


def build(source):
    binary = native.build(ROOT, source)
    if source != signature():
        raise ValueError('Simulation changed during compilation')
    return binary


def catalog(binary):
    lines = subprocess.check_output([binary, '--catalog'], cwd=ROOT, text=True).splitlines()
    return parse_catalog(lines)


def parse_catalog(lines):
    version, capacity = map(int, lines[0].split())
    cases = {}
    for line in lines[1:]:
        name, ticks, family, kind, script = line.split()
        if name in cases:
            raise ValueError(f'Duplicate drill {name}')
        cases[name] = (int(ticks), dict(family=family, kind=kind, sha256=digest(script.encode())))
    return version, capacity, cases


def check_definition(trial, roster):
    _, capacity, cases = roster
    name = trial['name']
    if name.startswith('pack-'):
        scenarios.encode(trial['scenario'], trial['slot'])
        if trial['player'] not in scenarios.players(trial['scenario']):
            raise ValueError(f"{name} requires the {trial['scenario']['fighter'].title()}")
        return
    expected = (capacity, None) if name == 'bots' else cases.get(name)
    if not expected or (trial['ticks'], trial.get('drill')) != expected:
        raise ValueError(f"{trial['key']} has changed or has no matching input fingerprint")
    if expected[1] and expected[1]['family'].endswith('-grappler') and trial['player'] != 0:
        raise ValueError(f'{name} requires the Grappler')


def trial_key(name, seed, player, rival, slot):
    return f'{name}-{seed}-{player+1}{rival+1}-p{slot+1}'


def select_trials(args, roster):
    version, capacity, catalogued = roster
    if getattr(args, 'recheck', None):
        trials = []
        for key, inputs in args.recheck.items():
            trial = dict(inputs, key=key)
            check_definition(trial, roster)
            trials.append(trial)
        return version, trials
    custom = scenarios.load(args.pack or [])
    scenes = {'pack-' + name for name in getattr(args, 'scenario', None) or []}
    if scenes:
        if scenes - custom.keys():
            raise ValueError(f'No matching scenario in --pack for {sorted(scenes - custom.keys())}')
        custom = {name: data for name, data in custom.items() if name in scenes}
    cases = set(getattr(args, 'case', None) or [])
    requested_moves = set(getattr(args, 'move', None) or [])
    exercises = {n: n[5:].rsplit('-', 1)[0] for n, (_, spec) in catalogued.items()
                 if spec['family'] in ('move', 'move-grappler')}
    available = set(exercises.values())
    if 'all' in requested_moves:
        requested_moves.remove('all')
        requested_moves.update(available)
    if requested_moves - available:
        raise ValueError(f'Unknown move. Choose from {", ".join(sorted(available))}')
    names = list(dict.fromkeys(args.drill or []))
    if not names and (args.suite or not requested_moves):
        suite = args.suite or ('none' if custom else 'all')
        names = [n for n, (_, spec) in catalogued.items() if n not in exercises and suite in ('all', spec['family'].removesuffix('-grappler'))]
    names += [n for n, move in exercises.items() if move in requested_moves and n not in names]
    missing = set(names) - catalogued.keys()
    if missing:
        raise ValueError(f'Unknown drill(s) {sorted(missing)}')
    if args.bots < 0 or args.seed < 0 or args.seed + args.bots > 2**32:
        raise ValueError('Bot count must be nonnegative and seeds must fit in 32 bits')
    requested = [(n, 0, catalogued[n][0]) for n in names]
    requested += [(n, 0, scene["ticks"]) for n, scene in custom.items()]
    requested += [('bots', args.seed + i, capacity) for i in range(args.bots)]
    trials = []
    for name, seed, duration in requested:
        grappler = name in catalogued and catalogued[name][1]['family'].endswith('-grappler')
        players = (0,) if grappler else scenarios.players(custom.get(name, {}))
        for player, slot in itertools.product(players, (0, 1)):
            for other in ([1-player, player] if args.mirrors or cases else [1-player]):
                key = trial_key(name, seed, player, other, slot)
                if cases and key not in cases:
                    continue
                trials.append(dict(key=key, name=name, seed=seed, ticks=duration, player=player, slot=slot, rival=other))
                if name in custom:
                    trials[-1]['scenario'] = custom[name]
                elif name in catalogued:
                    trials[-1]['drill'] = catalogued[name][1]
    missing = cases - {trial['key'] for trial in trials}
    if missing:
        raise ValueError(f'Case outside the selected drills, packs or seeds: {sorted(missing)}')
    if not trials:
        raise ValueError('Choose at least one trial')
    return version, trials


def partition(args, source, roster):
    return assign_parts(args.parts, source, *select_trials(args, roster))


def assign_parts(parts, source, version, trials):
    if not 1 <= parts <= len(trials):
        raise ValueError('Choose one or more trials and at most one part per trial')
    loads = [0] * parts
    for t in sorted(trials, key=lambda t: -t['ticks']):
        worker = loads.index(min(loads))
        loads[worker] += t['ticks']
        t['part'] = worker + 1
    return dict(format=1, source=source, schema=version, parts=parts, trials=trials)


def save_plan(folder, manifest):
    path = folder / 'plan.json'
    data = canonical(manifest) + b'\n'
    if path.exists() and path.read_bytes() != data:
        raise ValueError('A different plan exists here. Choose a new output directory.')
    write(path, data)
    trials = manifest['trials']
    print(f"{len(trials)} trials, {sum(t['ticks'] for t in trials):,} ticks, {manifest['parts']} part(s) in {path}",
          flush=True)


def plan(args):
    source = signature()
    save_plan(args.folder, partition(args, source, catalog(build(source))))


def read_plan(folder):
    data = json.loads((folder / 'plan.json').read_bytes())
    if data['format'] != 1 or data['source'] != signature():
        raise ValueError('Worker and plan use different code or fighters')
    keys = [t['key'] for t in data['trials']]
    if not keys or len(set(keys)) != len(keys) or any(not k.replace('-', '').isalnum() for k in keys):
        raise ValueError('Missing, duplicate or invalid trial IDs')
    for trial in data['trials']:
        name, seed, player, rival, slot, part = (trial[k] for k in ('name', 'seed', 'player', 'rival', 'slot', 'part'))
        if name.startswith('pack-') or 'scenario' in trial:
            spec = trial['scenario']
            scenarios.encode(spec, slot)
            if name != 'pack-' + spec['name'] or spec['ticks'] != trial['ticks']:
                raise ValueError('Invalid scenario identity')
        if (not 1 <= part <= data['parts'] or any(i not in (0, 1) for i in (player, rival, slot)) or
                not 0 <= seed < 2**32 or (name != 'bots' and seed) or
                trial['key'] != trial_key(name, seed, player, rival, slot)):
            raise ValueError(f"Invalid trial identity {trial['key']}")
    return data, digest(canonical(data))


def expectations(trial, contacts, peaks):
    kind = trial.get('drill', {}).get('kind', 'drill')
    if kind == 'drill':
        return scenarios.evaluate(trial.get('scenario', {}), contacts, peaks)
    action, case = trial['name'][5:].rsplit('-', 1)
    entry = 'clinch' if kind == 'follow' else action
    actor = trial['slot']
    if case == 'interrupt':
        actor = 1 - actor
        expected = [('jab', 'counter')]
    elif case == 'miss':
        expected = [(entry, 'miss')]
    elif kind == 'strike':
        expected = [(action, 'block' if case == 'defend' else 'hit')]
    elif case == 'defend' or kind == 'clinch':
        expected = [(entry, 'grab'), (entry, 'break')]
    else:
        expected = [(entry, 'grab'), (action, 'land')]
    observed = [(c[1].lower().replace(' ', '-'), c[0]) for c in contacts]
    if expected != observed or any(c[4] != actor for c in contacts):
        return f'P{actor+1} expected {expected}, got {observed}'
    if kind == 'clinch' and case in ('defend', 'open'):
        early = contacts[1][5] - contacts[0][5] <= 18
        if early != (case == 'defend'):
            return 'Unexpected clinch escape timing'
    return ''


def summarize(trial, trace, jump_fields=()):
    best = 0.0
    jump = None
    text = trace.decode()
    lower = text.lower()
    check_specials = 'nan' in lower or 'inf' in lower
    records = csv.DictReader(io.StringIO(text))
    events, contacts = [], []
    peaks = dict.fromkeys(PEAKS, 0)
    peaks.update(dict.fromkeys(GAPS, math.inf))
    measures = [(name, min if name in GAPS else max) for name in peaks]
    hp = [0., 0.]
    count = 0
    for i, r in enumerate(records):
        tick = i // 2 + 1
        slot = trial['slot'] ^ (i % 2)
        if (r['drill'] != trial['name'] or int(r['fighter']) != trial['player'] + 1 or
                int(r['slot']) != trial['slot'] + 1 or int(r['tick']) != tick or int(r['player']) != slot + 1):
            raise ValueError(f'Out-of-order player or tick at row {i + 1}')
        if None in r or None in r.values() or (
                check_specials and any(v.lower().strip('+-') in ('nan', 'inf', 'infinity') for v in r.values())):
            raise ValueError(f'Invalid values at tick {tick}')
        for name, reduce in measures:
            value = float(r[name])
            if not math.isfinite(value):
                raise ValueError(f'Invalid measurement at tick {tick}')
            if name == 'defender_roll_tick':
                if value and (value != tick or slot == trial['slot']):
                    raise ValueError(f'Invalid roll tick at row {i + 1}')
                value = int(value)
            peaks[name] = reduce(peaks[name], value)
        for field in jump_fields:
            if peaks[field] > best:
                best = peaks[field]
                jump = dict(case=trial['key'], tick=tick, player=slot+1, move=r['move'], field=field,
                            mm=round(best, 2), shoulder_mm=round(float(r['shoulder_mm']), 2),
                            pelvis_mm=round(float(r['pelvis_mm']), 2), event=r['event'])
        hp[slot] = float(r['health'])
        if r['event']:
            contacts.append((r['event'], r['action'], r['site'], float(r['damage']), slot, tick))
            events.append(f"{tick} P{slot+1} {r['action']} {r['event']} {r['site']}".strip())
        count += 1
    if count != 2 * trial['ticks']:
        raise ValueError(f'Incomplete trace, {count} rows')
    errors = expectations(trial, contacts, peaks)
    return dict(errors=errors, events=' | '.join(events), p1_hp=hp[0], p2_hp=hp[1], **peaks), jump


def scan_row(trial, lines):
    events, contacts, hits = [], [], []
    for line in lines:
        fields = line.split('\t')
        if fields[0] == 'E':
            _, tick, player, action, kind, site, amount, *advantage = fields
            contacts.append((kind, action, site, float(amount), int(player)-1, int(tick)))
            events.append(f'{tick} P{player} {action} {kind} {site}'.strip())
            hits.append(dict(tick=int(tick), player=int(player), move=action, result=kind,
                             damage=float(amount), advantage=int(advantage[0]) if advantage else None))
            continue
        tag, name, ticks, marker, p1, p2, *values = fields
        if tag != 'S' or name != trial['name'] or int(ticks) != trial['ticks'] or len(values) != len(PEAKS):
            break
        peaks = dict(zip(PEAKS, map(float, values)))
        roll = peaks['defender_roll_tick']
        if not roll.is_integer() or not 0 <= roll <= trial['ticks']:
            raise ValueError(f"Invalid roll tick for {trial['key']}")
        peaks['defender_roll_tick'] = int(roll)
        errors = expectations(trial, contacts, peaks)
        return dict(case=trial['key'], ticks=int(ticks), peak_tick=int(marker), errors=errors,
                    events=' | '.join(events), contacts=hits, p1_hp=float(p1), p2_hp=float(p2), **peaks)
    raise ValueError(f"Incomplete scan for {trial['key']}")


def commands(trials):
    requests = []
    for trial in trials:
        if 'edit' in trial:
            requests.append('edit ' + ' '.join(map(str, trial['edit'])) + '\n')
        requests.append(' '.join(str(trial[k]) for k in ('name', 'player', 'slot', 'rival', 'seed')) + '\n')
        if 'scenario' in trial:
            requests.append(scenarios.encode(trial['scenario'], trial['slot']))
    return ''.join(requests)


def read_jump(trial, lines):
    fields = next(lines, '').split('\t')
    if fields == ['J']:
        return None
    if len(fields) != 9 or fields[0] != 'J':
        raise ValueError(f"Incomplete jump diagnostics for {trial['key']}")
    _, tick, player, field, mm, shoulder, pelvis, move, event = fields
    if not (1 <= int(tick) <= trial['ticks'] and player in ('1', '2') and 0 <= int(field) < len(PEAKS)):
        raise ValueError(f"Invalid jump diagnostics for {trial['key']}")
    return dict(case=trial['key'], tick=int(tick), player=int(player), field=PEAKS[int(field)],
                mm=round(float(mm), 2), shoulder_mm=round(float(shoulder), 2),
                pelvis_mm=round(float(pelvis), 2), move=move, event=event)


def scan_group(binary, trials, jumps=False):
    mode = '--scan-jumps' if jumps else '--scan'
    output = subprocess.check_output([binary, mode], cwd=ROOT, input=commands(trials), encoding='utf-8')
    lines = iter(output.splitlines())
    rows = []
    for trial in trials:
        row = scan_row(trial, lines)
        if jumps:
            row['jump'] = read_jump(trial, lines)
        rows.append(row)
    if next(lines, None) is not None:
        raise ValueError('Unexpected scan output')
    return rows


def scan_trials(binary, source, trials, workers=None, *, jumps=False):
    workers = workers or max(1, int(os.environ.get('COMBATE_NATIVE_JOBS', (os.cpu_count() or 2) // 2)))
    rows = [None] * len(trials)
    with ThreadPoolExecutor(workers) as pool:
        groups = pool.map(lambda n: scan_group(binary, trials[n::workers], jumps), range(min(workers, len(trials))))
        for n, group in enumerate(groups):
            rows[n::workers] = group
    if signature() != source:
        raise ValueError('Simulation sources changed during the scan')
    return rows


def report(rows, as_json):
    ticks = sum(r['ticks'] for r in rows)
    failures = [r for r in rows if r['errors']]
    if as_json:
        print(json.dumps(dict(trials=len(rows), ticks=ticks, failed=len(failures), verified=False, results=rows),
                         allow_nan=False))
    else:
        print(f'{len(rows)} trials, {ticks:,} ticks, {len(failures)} failed expectations. No captures or replay checks.')
        shown = (failures or rows)[:8]
        for r in shown:
            print(f"{r['case']}  HP {r['p1_hp']:g}/{r['p2_hp']:g}  peak tick {r['peak_tick']}  {r['errors'] or r['events']}")
        if len(shown) < len(rows):
            print('Use --json for all results and peak measurements.')
    return int(bool(failures))


def scan(args):
    source = signature()
    binary = build(source)
    _, trials = select_trials(args, catalog(binary))
    return report(scan_trials(binary, source, trials), args.json)


def check(folder, trial, run):
    base = folder / trial['key']
    meta = json.loads(base.with_suffix('.json').read_bytes())
    result = meta['result']
    if meta['digest'] != digest(canonical(result)) or result['run'] != run or result['trial'] != trial:
        raise ValueError('Wrong run, trial or result checksum')
    for ext in ('cmb', 'csv'):
        if digest(base.with_suffix('.' + ext).read_bytes()) != result[ext]:
            raise ValueError(f'{ext} checksum failed')
    return result


def exercise(binary, trials, folder, run, version, models, jump_fields=()):
    jumps = {}
    with tempfile.TemporaryDirectory(dir=binary.parent) as tmp:
        tmp = Path(tmp)
        (tmp / 'assets').mkdir()
        for rig, data in zip(RIGS, models):
            (tmp / 'assets' / rig.name).write_bytes(data)
        requests = commands(trials).encode('ascii')
        for mode in ('--record-set', '--verify-set'):
            res = subprocess.run([binary, mode], cwd=tmp, input=requests, capture_output=True, timeout=90)
            if res.returncode:
                raise ValueError(f'{mode} exited {res.returncode} {res.stderr.decode(errors="replace")[-500:]}')
        traces = res.stdout.replace(b'\r\n', b'\n').split(b'\0')
        if len(traces) != len(trials) + 1 or traces[-1]:
            raise ValueError('Incomplete verification batch')
        rig_hash = zlib.crc32(b''.join(models))
        for i, trial in enumerate(trials):
            trace = traces[i]
            raw = tmp / f'take-{i}.bin'
            fields, jump = summarize(trial, trace, jump_fields)
            if jump:
                jumps[trial['key']] = jump
            payload = raw.read_bytes()
            length, marker = struct.unpack_from('<II', payload)
            if length != trial['ticks'] or marker > length or len(payload) > 16 * 1024**2:
                raise ValueError('Unexpected capture duration or size')
            header = struct.pack('<5I', 0x43584243, version, rig_hash, len(payload), zlib.crc32(payload))
            take = header + zlib.compress(payload, 1)
            result = dict(run=run, trial=trial, marker=marker, platform=platform.system()+'-'+platform.machine(),
                          state=digest(payload), csv=digest(trace), cmb=digest(take), summary=fields)
            base = folder / trial['key']
            write(base.with_suffix('.csv'), trace)
            write(base.with_suffix('.cmb'), take)
            write(base.with_suffix('.json'), canonical(dict(digest=digest(canonical(result)), result=result)) + b'\n')
    return jumps


def work(args):
    manifest, run = read_plan(args.folder)
    if not 1 <= args.part <= manifest['parts'] or args.jobs < 1 or args.retries < 0:
        raise ValueError('Check the worker number, parallelism and retry count')
    binary = build(manifest['source'])
    roster = catalog(binary)
    version = roster[0]
    if version != manifest['schema']:
        raise ValueError('Worker capture schema differs from the plan')
    models = tuple(p.read_bytes() for p in RIGS)
    if signature(models) != manifest['source']:
        raise ValueError('Fighters changed while preparing this worker')
    folder = args.folder / f'part-{args.part}'
    folder.mkdir(exist_ok=True)
    started = time.monotonic()
    selected = [t for t in manifest['trials'] if t['part'] == args.part]
    pending, failures = [], []
    for t in selected:
        check_definition(t, roster)
        try:
            check(folder, t, run)
        except (OSError, KeyError, TypeError, ValueError):
            pending.append(t)

    def process(group):
        for retry in range(args.retries + 1):
            try:
                exercise(binary, group, folder, run, version, models)
                return []
            except (OSError, ValueError, subprocess.TimeoutExpired, struct.error) as exc:
                if len(group) > 1:
                    mid = len(group) // 2
                    return process(group[:mid]) + process(group[mid:])
                key = group[0]['key']
                if retry == args.retries:
                    return [f'{key} — {exc}']
                print(f'Retrying {key} after {exc}', file=sys.stderr, flush=True)

    count = min(len(pending), max(4 * args.jobs, math.ceil(len(pending) / 16)))
    groups = [pending[i::count] for i in range(count)]
    with ThreadPoolExecutor(max_workers=args.jobs) as pool:
        futures = {pool.submit(process, group): group for group in groups}
        completed = 0
        for task in as_completed(futures):
            finished = len(futures[task])
            try:
                failures.extend(task.result())
            except Exception as exc:
                failures.extend(f"{t['key']} — {exc}" for t in futures[task])
            completed += finished
            if completed // 50 != (completed-finished) // 50:
                print(f'Part {args.part} finished {completed}/{len(pending)}', flush=True)
    for problem in failures:
        print(problem, file=sys.stderr)
    elapsed = time.monotonic() - started
    reused = len(selected) - len(pending)
    print(f'Part {args.part} ran {len(pending)} trials in {elapsed:.2f}s, reused {reused}, failed {len(failures)}')
    if failures or signature() != manifest['source']:
        raise ValueError('Incomplete worker or sources changed. Fix the error and rerun the same worker.')


def merge(args):
    manifest, run = read_plan(args.folder)
    rows, errors = [], []
    expected = {t['key']: t for t in manifest['trials']}
    for p in sorted(args.folder.glob('part-*/*.json')):
        if p.stem not in expected or p.parent.name != 'part-' + str(expected[p.stem]['part']):
            errors.append(f'Unexpected or duplicate trial {p}')
    for t in expected.values():
        folder = args.folder / f"part-{t['part']}"
        try:
            r = check(folder, t, run)
            rows.append(dict(case=t['key'], part=t['part'], ticks=t['ticks'], peak_tick=r['marker'],
                             platform=r['platform'], **r['summary'], state=r['state'],
                             capture=f"{folder.name}/{t['key']}.cmb"))
        except (OSError, ValueError, KeyError, TypeError) as exc:
            errors.append(f"{t['key']} in part {t['part']} — {exc}")
    if errors:
        raise ValueError(f'{len(errors)} missing or invalid trial(s)\n' + '\n'.join(errors[:10]))
    out = io.StringIO()
    writer = csv.DictWriter(out, rows[0], lineterminator='\n')
    writer.writeheader()
    writer.writerows(rows)
    write(args.folder / 'summary.csv', out.getvalue().encode())
    print(f"{len(rows)} exact replays, {sum(t['ticks'] for t in rows):,} ticks. See {args.folder / 'summary.csv'}")

    failures = [r for r in rows if r['errors']]
    if failures:
        detail = '\n'.join(f"{r['case']} — {r['errors']}" for r in failures[:10])
        raise ValueError(f'{len(failures)} failed expectations. Replays retained.\n{detail}')


def selection_options(p):
    p.add_argument('--suite', choices=('combat', 'movement', 'all', 'none'))
    p.add_argument('--pack', action='append', type=Path, help='Scenario JSON file or folder of packs. Repeat as needed.')
    p.add_argument('--move', action='append', help='Exercise a move against an open opponent, defense, distance and interruption. Repeat to combine or use all.')
    p.add_argument('--scenario', action='append', help='Keep a named scenario from --pack. Repeat for several.')
    p.add_argument('--case', action='append', help='Use an exact case ID from the selection, including its matchup and slot. Repeat for several.')
    p.add_argument('--drill', action='append', help='Select one drill instead of a suite. Repeat as needed.')
    p.add_argument('--mirrors', action='store_true', help='Include matches between two copies of one build')
    p.add_argument('--bots', type=int, default=0, help='Number of seeded CPU fights per matchup')
    p.add_argument('--seed', type=int, default=3721)


def trial_folder():
    base = ROOT / '.build/trials'
    base.mkdir(parents=True, exist_ok=True)
    return Path(tempfile.mkdtemp(dir=base))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    mode = parser.add_subparsers(dest='mode', required=True)
    for command in ('scan', 'run', 'plan', 'work', 'merge'):
        p = mode.add_parser(command)
        if command == 'scan':
            p.add_argument('--json', action='store_true', help='Print all scan results without writing captures')
        elif command == 'run':
            p.add_argument('folder', type=Path, nargs='?', help='Run directory, defaults to a fresh .build/trials subdirectory')
        else:
            p.add_argument('folder', type=Path, help='Run directory containing plan.json and part folders')
        if command in ('scan', 'run', 'plan'):
            selection_options(p)
        if command in ('run', 'work'):
            p.add_argument('--jobs', '-j', type=int, default=max(1, (os.cpu_count() or 2) // 2))
            p.add_argument('--retries', type=int, default=1)
        if command == 'plan':
            p.add_argument('--parts', type=int, default=1)
        elif command == 'work':
            p.add_argument('--part', type=int, required=True, help='1-based part number')
    args = parser.parse_args()
    if args.mode == 'scan':
        return scan(args)
    if args.mode == 'run':
        args.parts = args.part = 1
        args.folder = args.folder or trial_folder()
    if args.mode in ('run', 'plan'):
        plan(args)
    if args.mode in ('run', 'work'):
        work(args)
    if args.mode in ('run', 'merge'):
        merge(args)


if __name__ == '__main__':
    try:
        sys.exit(main())
    except (OSError, ValueError, KeyError, TypeError, subprocess.CalledProcessError) as err:
        raise SystemExit(f'Combate batch failed — {err}')
