import argparse
import csv
import itertools
import json
import math
from pathlib import Path
import subprocess

HERE = Path(__file__).resolve().parent
ROSTER = {'1': 'grappler', '2': 'striker'}
PEAKS = ('elbow_mm', 'flex_deg', 'knee_mm', 'pivot_deg', 'ball_mm')


def queue():
    items = json.loads((HERE / 'queue.json').read_text())
    if len({item['id'] for item in items}) != len(items):
        raise ValueError('Repeated study ID')
    active = [item for item in items if item['status'] in ('active', 'measured', 'review')]
    if len(active) > 1:
        raise ValueError('Finish the current study before starting another')
    for item in items:
        if item['status'] not in ('queued', 'active', 'measured', 'review', 'blocked', 'accepted'):
            raise ValueError(f"Unknown status for {item['id']}")
        for field in ('fighter', 'goal', 'reference', 'drills', 'next', 'accept'):
            if not item.get(field):
                raise ValueError(f"Missing {field} for {item['id']}")
    pending = active or [item for item in items if item['status'] == 'queued']
    if pending:
        study = pending[0]
        print(f"{study['id']} [{study['status']}] · {study['fighter']}\n{study['goal']}\n{study['next']}")
        print('Drills  ' + ', '.join(study['drills']))
    else:
        print('No study ready. Check blocked work and evidence before adding another.')
    return {name for item in items for name in item['drills']}


def summarize(key, rows):
    name, fighter, slot = key
    events = [row for row in rows if row['event']]
    if not events or any(row['winner'] != '-1' for row in rows):
        raise ValueError(f'{key} needs a complete exchange without a round ending')
    last = int(events[-1]['tick'])
    def describe(row):
        role = 'A' if row['player'] == slot else 'D'
        return '/'.join([row['tick'], role, row['action'], row['event'], row['site'], row['freeze']])
    summary = dict(drill=name, fighter=ROSTER[fighter], slot=slot, events=' | '.join(map(describe, events)))
    for role, side in [('A', rows[::2]), ('D', rows[1::2])]:
        for tick, row in enumerate(side, 1):
            if int(row['tick']) != tick or (row['player'] == slot) != (role == 'A'):
                raise ValueError(f'{key} missing or out-of-order tick {tick}')
            if None in row or any(v is None or v.lower() in ('nan', '-nan', 'inf', '-inf') for v in row.values()):
                raise ValueError(f'{key} invalid measurement on tick {tick}')
        ready = next((int(r['tick']) + 1 for r in side if int(r['tick']) >= last and r['jab_next'] == '1'), None)
        if not ready:
            raise ValueError(f'{key} {role} cannot start a fresh jab after the final event. Check recovery and duration.')
        summary[role + '_jab'] = ready
        summary[role + '_hp'] = round(float(side[-1]['health']), 2)
        summary[role + '_stamina'] = round(min(float(r['stamina']) for r in side), 2)
        for metric in PEAKS:
            peak = max((float(r[metric]) for r in side if metric != 'ball_mm' or r['plant'] == '1'), default=0)
            summary[role + '_' + metric] = round(peak, 2)
    return summary


def index(rows):
    records = {}
    for row in rows:
        key = row['drill'], row['fighter'], row['slot']
        if key in records:
            raise ValueError(f'Duplicate trial {key}')
        records[key] = row
    return records


def differences(reference, measured):
    with reference.open(newline='') as stream:
        baseline = index(csv.DictReader(stream))
    for key in sorted(baseline.keys() ^ measured.keys()):
        yield f"{key} {'new' if key in measured else 'missing'} trial"
    for key in sorted(baseline.keys() & measured.keys()):
        old, new = baseline[key], measured[key]
        for field, value in new.items():
            original = old[field]
            if field in ('events', 'A_jab', 'D_jab'):
                changed = original != str(value)
            elif field[1:2] == '_':
                previous = float(original)
                if not math.isfinite(previous):
                    raise ValueError(f'{key} invalid baseline for {field}')
                if field[2:] in PEAKS:
                    changed = value > previous + 0.1
                else:
                    changed = abs(value - previous) > 0.02
            else:
                continue
            if changed:
                yield f"{' '.join(key)} {field}  {original} → {value}"


def main():
    parser = argparse.ArgumentParser(description='Run Fight Club exchanges or show the current study.')
    parser.add_argument('--build', type=Path, default=Path('.build'))
    parser.add_argument('--next', action='store_true', help='Show the current study without running playback')
    parser.add_argument('--compare', type=Path, default=HERE / 'baseline.csv')
    args = parser.parse_args()
    drills = queue()
    if args.next:
        return
    out = args.build / 'combat'
    out.mkdir(exist_ok=True, parents=True)
    ticks = out / 'ticks.csv'
    with ticks.open('w') as stream:
        subprocess.run([args.build / 'combat_lab'], stdout=stream, check=True)
    with ticks.open(newline='') as stream:
        groups = itertools.groupby(csv.DictReader(stream), lambda r: (r['drill'], r['fighter'], r['slot']))
        measured = index(summarize(key, list(rows)) for key, rows in groups)
    expected = set(itertools.product(drills, ROSTER.values(), ('1', '2')))
    if expected != measured.keys():
        raise ValueError(f'Queue and drill definitions differ at {sorted(expected ^ measured.keys())}')
    with (out / 'summary.csv').open('w', newline='') as stream:
        writer = csv.DictWriter(stream, next(iter(measured.values())).keys(), lineterminator='\n')
        writer.writeheader()
        writer.writerows(measured.values())
    print(f'{len(drills)} drills, {len(measured)} trials. See {out}/summary.csv and {ticks}.')
    changes = list(differences(args.compare, measured))
    if changes:
        raise SystemExit('\n'.join(changes + [f'{len(changes)} differences need review.']))
    print('Outcome, control and motion checks passed. Review rendered motion separately.')


if __name__ == '__main__':
    try:
        main()
    except (OSError, KeyError, ValueError, subprocess.CalledProcessError) as error:
        raise SystemExit(f'combat lab failed — {error}')
