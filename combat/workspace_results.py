"""Read saved branch results without depending on a particular checkout's simulation."""

from concurrent.futures import ThreadPoolExecutor
import csv
import io
from itertools import zip_longest
import json
import math
from pathlib import Path
import re

import batch
import scenarios

SHA = re.compile('[0-9a-f]{64}')


def validate(trial, parts):
    name = trial['name']
    if (not re.fullmatch('[a-z][a-z0-9-]{0,63}', name)
            or any(type(trial[k]) is not int for k in ('part', 'player', 'rival', 'slot', 'seed', 'ticks'))
            or not 1 <= trial['part'] <= parts or not 1 <= trial['ticks'] <= 600
            or any(trial[k] not in (0, 1) for k in ('player', 'rival', 'slot'))
            or not 0 <= trial['seed'] < 2**32 or (name != 'bots' and trial['seed'])
            or trial['key'] != batch.trial_key(name, trial['seed'], trial['player'], trial['rival'], trial['slot'])):
        raise ValueError('Invalid trial identity')
    if name.startswith('pack-') or 'scenario' in trial:
        scene = trial['scenario']
        scenarios.encode(scene, trial['slot'])
        if name != 'pack-' + scene['name'] or trial['ticks'] != scene['ticks']:
            raise ValueError('Invalid scenario identity')
    if 'drill' in trial:
        spec = trial['drill']
        if (name == 'bots' or 'scenario' in trial or set(spec) != {'sha256', 'family', 'kind'}
                or not SHA.fullmatch(spec['sha256']) or spec['family'].removesuffix('-grappler') not in ('combat', 'movement', 'move')
                or spec['kind'] not in ('drill', 'strike', 'follow', 'throw', 'clinch')
                or (spec['family'].endswith('-grappler') and trial['player'] != 0)):
            raise ValueError('Invalid drill fingerprint')


def _read(folder):
    folder = Path(folder)
    plan = json.loads((folder / 'plan.json').read_bytes())
    if (plan['format'] != 1 or not SHA.fullmatch(plan['source']) or type(plan['parts']) is not int
            or not plan['trials'] or not 1 <= plan['parts'] <= len(plan['trials'])):
        raise ValueError(f'Invalid plan in {folder}')
    run = batch.digest(batch.canonical(plan))
    cases = {}
    with (folder / 'summary.csv').open(newline='', encoding='utf-8') as stream:
        reader = csv.DictReader(stream)
        if not reader.fieldnames or len(set(reader.fieldnames)) != len(reader.fieldnames):
            raise ValueError(f'Invalid summary header in {folder}')
        for trial in plan['trials']:
            validate(trial, plan['parts'])
            key, part = trial['key'], trial['part']
            if key in cases:
                raise ValueError(f'Duplicate trial in {folder}')
            source = folder / f'part-{part}'
            result = batch.check(source, trial, run)
            if (not SHA.fullmatch(result['state']) or type(result['marker']) is not int
                    or not 0 <= result['marker'] <= trial['ticks']
                    or not re.fullmatch('[A-Za-z0-9_.-]{1,64}', result['platform'])
                    or not all(isinstance(result['summary'][k], str) for k in ('errors', 'events'))
                    or not all(math.isfinite(result['summary'][k]) for k in ('p1_hp', 'p2_hp'))):
                raise ValueError(f'Invalid result for {key}')
            row = dict(case=key, part=part, ticks=trial['ticks'], peak_tick=result['marker'],
                       platform=result['platform'], **result['summary'], state=result['state'],
                       capture=f'{source.name}/{key}.cmb')
            if next(reader, None) != {k: str(v) for k, v in row.items()}:
                raise ValueError(f'Summary differs from the verified result for {key}')
            cases[key] = result
        if next(reader, None) is not None or len(list(folder.glob('part-*/*.json'))) != len(cases):
            raise ValueError(f'Unexpected results in {folder}')
    return dict(folder=str(folder), source=plan['source'], plan=run, cases=cases,
                evidence=batch.digest(batch.canonical(cases)))


def read(folder):
    try:
        return _read(folder)
    except (AttributeError, KeyError, TypeError, csv.Error, IndexError) as exc:
        raise ValueError(f'Invalid replay evidence in {folder}: {exc}') from exc


def summary(run):
    return dict(folder=run['folder'], source=run['source'], plan=run['plan'], evidence=run['evidence'],
                verified=len(run['cases']), platforms=sorted({r['platform'] for r in run['cases'].values()}),
                failures=[k for k, r in run['cases'].items() if r['summary']['errors']])


def definition(result):
    return {k: v for k, v in result['trial'].items() if k not in ('key', 'part', 'drill')}


def trace(run, key):
    result = run['cases'][key]
    part = result['trial']['part']
    path = Path(run['folder']) / f'part-{part}' / (key + '.csv')
    data = path.read_bytes()
    if batch.digest(data) != result['csv']:
        raise ValueError(f'Trace changed during comparison in {path}')
    rows = csv.DictReader(io.StringIO(data.decode()))
    required = {'gap_m', 'tick', 'player', 'action', 'input', 'event'}
    if not rows.fieldnames or not required.issubset(rows.fieldnames):
        raise ValueError(f'Missing trace columns in {path}')
    frames = list(rows)
    if (len(frames) != 2 * result['trial']['ticks'] or not math.isfinite(float(frames[0]['gap_m']))
            or any(r['tick'] != str(i // 2 + 1) or None in r or None in r.values() for i, r in enumerate(frames))):
        raise ValueError(f'Incomplete trace in {path}')
    return frames


def trace_changes(before, after, key):
    left, right = trace(before, key), trace(after, key)
    first = buttons = None
    for i, (a, b) in enumerate(zip_longest(left, right, fillvalue={})):
        if first is None and a != b:
            first = i // 2 + 1
        if buttons is None and a.get('input') != b.get('input'):
            buttons = i // 2 + 1

    def events(rows):
        return [(r['player'], r['action'], r['event']) for r in rows if r['event']]

    return dict(first_tick_gap_m=[float(rows[0]['gap_m']) for rows in (left, right)],
                first_changed_tick=first, first_input_change_tick=buttons, outcome_changed=events(left) != events(right))


def difference(before, after):
    left, right = before['cases'], after['cases']
    changes = {}
    for key in sorted(left.keys() & right.keys()):
        a, b = left[key], right[key]
        x, y = a['trial'].get('drill'), b['trial'].get('drill')
        fields = {k: [a['summary'].get(k), b['summary'].get(k)]
                  for k in sorted(a['summary'].keys() | b['summary'].keys())
                  if a['summary'].get(k) != b['summary'].get(k)}
        if a['marker'] != b['marker']:
            fields['peak_tick'] = [a['marker'], b['marker']]
        identical = a['state'] == b['state'] and a['csv'] == b['csv'] and not fields
        if a['platform'] != b['platform']:
            reason = 'different_platform'
        elif definition(a) != definition(b) or (x and y and x != y):
            reason = 'different_definition'
        elif identical:
            continue
        elif a['trial']['name'] != 'bots' and 'scenario' not in a['trial'] and not (x and y):
            reason = 'unconfirmed_drill'
        else:
            reason = 'same_definition'
        changes[key] = dict(reason=reason, fields=fields, state_changed=a['state'] != b['state'],
                            trace_changed=a['csv'] != b['csv'], **trace_changes(before, after, key))
    return dict(before=summary(before), after=summary(after),
                added=sorted(right.keys() - left.keys()), missing=sorted(left.keys() - right.keys()),
                unchanged=len(left.keys() & right.keys()) - len(changes), changes=changes)


def detail(row):
    fields = row['fields']
    for name in ('errors', 'events', 'p1_hp', 'p2_hp', *fields):
        if name in fields:
            x, y = ('none' if value in ('', None) else value for value in fields[name])
            return f'{name} {x} → {y}'
    if row['trace_changed']:
        return 'trace changed'
    return 'state changed' if row['state_changed'] else 'same replay'


def describe(diff):
    print(f"{diff['unchanged']} unchanged, {len(diff['added'])} added, {len(diff['missing'])} missing.")
    for reason, label in [('same_definition', 'Changed results with matching test definitions'),
                          ('different_definition', 'Changed test definitions'),
                          ('unconfirmed_drill', 'Changed results without matching drill fingerprints'),
                          ('different_platform', 'Different platforms')]:
        rows = [(k, row) for k, row in diff['changes'].items() if row['reason'] == reason]
        if not rows:
            continue
        events = sum('events' in row['fields'] for _, row in rows)
        outcomes = sum(row['outcome_changed'] for _, row in rows)
        gaps = sum(a != b for a, b in (row['first_tick_gap_m'] for _, row in rows))
        inputs = sum(row['first_input_change_tick'] is not None for _, row in rows)
        print(f'{label}: {len(rows)} · {outcomes} outcomes · {events} event logs changed · '
              f'{gaps} different first-tick gaps · {inputs} input changes')
        for key, row in sorted(rows, key=lambda pair: ('errors' not in pair[1]['fields'],
                                                       not pair[1]['outcome_changed'], 'events' not in pair[1]['fields'], pair[0]))[:4]:
            a, b = row['first_tick_gap_m']
            gap = f'  {a:g} → {b:g} m' if a != b else ''
            tick = row['first_changed_tick']
            when = f'  first difference at tick {tick}' if tick else ''
            button = row['first_input_change_tick']
            timing = f'  input changed at tick {button}' if button else ''
            print(f'  {key}{gap}{when}{timing}  {detail(row)}')


def compare_runs(args):
    with ThreadPoolExecutor(max_workers=2) as pool:
        diff = difference(*pool.map(read, [args.before, args.after]))
    if args.json:
        print(json.dumps(diff, allow_nan=False))
    else:
        for side in ('before', 'after'):
            result = diff[side]
            print(f"{result['source'][:12]}  {result['verified']} verified, {len(result['failures'])} failures")
        describe(diff)
        if diff['changes'] or diff['added'] or diff['missing']:
            print('Use --json for all cases and measurements.')
    return int(bool(diff['after']['failures']))
