"""Compare two batch or two fitted summary.csv files. Hashes and worker metadata are ignored."""

import argparse
import csv
from itertools import zip_longest
import json
import math
from pathlib import Path
import sys

import batch


FLAGS = 'bend snap mat crossing'.split()
BATCH = 'errors events p1_hp p2_hp elbow_mm wrist_mm flex_deg knee_mm ankle_mm ticks peak_tick'.split()
LIMBS = 'rear_elbow_mm rear_wrist_mm rear_flex_deg lead_knee_mm lead_ankle_mm'.split()
MOTION = 'elbow_turn_deg wrist_turn_deg defender_roll_tick'.split()
LEG_TURNS = ['knee_turn_deg', 'ankle_turn_deg']
GAPS = ['rear_leg_gap_mm', 'rear_to_lead_mm']
PRESS = ['throw_press_mm']
LEGACY = BATCH + LIMBS + MOTION + LEG_TURNS + GAPS + PRESS
METRICS = LEGACY + [name for name in batch.PEAKS if name not in LEGACY]
TWISTS = ['upperarm_twist_deg', 'forearm_twist_deg']
FIT = ['flagged', 'severe', 'between', *FLAGS, 'max_span_mm', 'peak_tick', 'patch_mm', 'below_mm',
       'elbow_deg', 'knee_deg', 'wrist_deg', 'ankle_deg', 'frames']
LIMIT = 8


def measurement(field, raw):
    if field in ('events', 'errors'):
        return raw
    if field == 'peak_tick' and not raw:
        return None
    try:
        value = float(raw) if field.endswith(('_hp', '_mm', '_deg')) else int(raw)
    except ValueError:
        raise ValueError(f'invalid {field} {raw!r}') from None
    if '_' in raw or not math.isfinite(value) or value < 0:
        raise ValueError(f'invalid {field} {raw!r}')
    return value


def measurements(row, kind):
    if kind == 'batch':
        fields = [field for field in METRICS if field in row or field == 'errors']
    else:
        fields = FIT + [field for field in TWISTS if field in row]
    result = {field: measurement(field, row.get(field, '')) for field in fields}
    peak = result['peak_tick']
    if kind == 'batch':
        if 'part' in row and not measurement('part', row['part']):
            raise ValueError('invalid part')
        if not 0 < result['ticks'] <= 600 or peak is None or peak > result['ticks']:
            raise ValueError('invalid ticks or peak_tick')
        if result.get('defender_roll_tick', 0) > result['ticks']:
            raise ValueError('invalid defender_roll_tick')
    else:
        if any(value > 180 for key, value in result.items() if key.endswith('_deg')):
            raise ValueError('invalid fitted angle')
        frames, flagged, between = (result[k] for k in ('frames', 'flagged', 'between'))
        first, minimum = 0, 2
        if 'first_tick' in row:
            first, minimum = measurement('first_tick', row['first_tick']), 1
            last = measurement('last_tick', row['last_tick'])
            if first + frames - 1 != last or last > 600:
                raise ValueError('invalid fitted range')
            result.update(first_tick=first, last_tick=last)
        if not minimum <= frames <= 601 or not (max(result['severe'], between) <= flagged <= frames):
            raise ValueError('inconsistent frame counts')
        issues = sum(result[k] for k in FLAGS)
        if issues < flagged or (issues and not flagged):
            raise ValueError('inconsistent flag counts')
        if (peak is not None) != bool(between) or (peak is not None and not first <= peak < first + frames):
            raise ValueError('invalid peak_tick for between-fighter crossings')
        if between > result['crossing'] or (not between and result['max_span_mm']):
            raise ValueError('inconsistent crossing count or span')
    return result


def read(folder):
    path = folder / 'summary.csv'
    cases = {}
    with path.open(encoding='utf-8-sig', newline='') as stream:
        reader = csv.reader(stream, strict=True)
        try:
            header = next(reader, [])
            columns = set(header)
            if len(columns) != len(header):
                raise ValueError('duplicate column names')
            base = set(BATCH) | {'case', 'part', 'platform', 'state', 'capture'}
            move = set(LEGACY) | {'case'}
            current = set(BATCH) | set(batch.PEAKS) | {'case'}
            batches = (base, base | set(LIMBS), base | set(LIMBS + MOTION),
                       base | set(LIMBS + MOTION + GAPS[:1]), base | set(LIMBS + MOTION + GAPS),
                       base | set(LIMBS + MOTION + LEG_TURNS + GAPS),
                       base | set(LEGACY), base | set(batch.PEAKS))
            fitted = set(FIT) | {'capture', 'sha256'}
            interval = {'first_tick', 'last_tick'}
            if columns == current or columns | set(PRESS) == move or columns | {'errors'} in batches:
                kind, key = 'batch', 'case'
            elif columns - {'mode'} in (fitted, fitted | interval, fitted | set(TWISTS), fitted | interval | set(TWISTS)):
                kind, key = 'fit', 'capture'
            else:
                raise ValueError('expected a batch or fitted summary header')
            seen = set()
            for values in reader:
                if len(values) != len(header):
                    raise ValueError('wrong column count')
                row = dict(zip(header, values))
                for name, value in row.items():
                    optional = name in ('events', 'errors', 'peak_tick')
                    if not value.isprintable() or (not optional and not value.strip()):
                        raise ValueError(f'invalid {name}')
                if kind == 'fit' and row.get('mode', 'recorded') not in ('recorded', 'resimulated'):
                    raise ValueError('invalid playback mode')
                case = row[key]
                if case != case.strip() or '/' in case or '\\' in case:
                    raise ValueError(f'invalid {key} {case!r}')
                if case.casefold() in seen:
                    raise ValueError(f'duplicate {key} {case!r}')
                seen.add(case.casefold())
                cases[case] = measurements(row, kind)
            if not cases:
                raise ValueError('no results')
        except (csv.Error, ValueError, OverflowError) as exc:
            raise ValueError(f'{path} line {reader.line_num}: {exc}') from exc
    return kind, cases


def compare(before, after):
    kind, old = read(before)
    other, new = read(after)
    if kind != other:
        raise ValueError('cannot compare batch and fitted reports')
    changed = {}
    for case in sorted(old.keys() & new.keys()):
        if any(old[case].get(k) != new[case].get(k) for k in ('first_tick', 'last_tick')):
            raise ValueError(f'Cannot compare different inspection ranges for {case}')
        changes = {k: dict(before=v, after=new[case][k]) for k, v in old[case].items() if k in new[case] and v != new[case][k]}
        if changes:
            changed[case] = changes
    added = {k: new[k] for k in sorted(new.keys() - old.keys())}
    missing = {k: old[k] for k in sorted(old.keys() - new.keys())}
    counts = dict(before=len(old), after=len(new), changed=len(changed), new=len(added), missing=len(missing),
                  unchanged=len(old) - len(changed) - len(missing))
    return dict(format=kind, counts=counts, changed=changed, new=added, missing=missing)


def describe(field, change):
    a, b = change['before'], change['after']
    if field == 'events':
        pairs = zip_longest(a.split(' | '), b.split(' | '))
        i, a, b = next((i, x, y) for i, (x, y) in enumerate(pairs, 1) if x != y)
        field = f'first changed event #{i}'
    return f"{field} {a if a not in ('', None) else 'none'} -> {b if b not in ('', None) else 'none'}"


def details(line, items):
    for item in items:
        if len(line) + len(item) > 98:
            print(line)
            line = '  '
        line += '  ' + item
    print(line)


def report(result):
    kind, counts, changed = result['format'], result['counts'], result['changed']
    print(f"{kind}  {counts['before']} -> {counts['after']} cases  "
          f"{len(changed)} changed, {counts['new']} new, {counts['missing']} missing, {counts['unchanged']} unchanged")
    fields = METRICS if kind == 'batch' else FIT + TWISTS
    if changed:
        totals = {k: sum(k in changes for changes in changed.values()) for k in fields}
        details('Cases by field', (f'{k}={n}' for k, n in totals.items() if n))
        priority = sorted(changed, key=lambda case: fields.index(next(iter(changed[case]))))
        for case in priority[:LIMIT]:
            details('  ' + case, (describe(k, v) for k, v in changed[case].items()))
    for status in ('new', 'missing'):
        if result[status]:
            details('  ' + status, list(result[status])[:LIMIT])
    if max(counts[k] for k in ('changed', 'new', 'missing')) > LIMIT:
        print(f'Showing up to {LIMIT} per group. Use --json for all differences.')


def main(argv=None):
    cli = argparse.ArgumentParser(prog='combate compare', description=__doc__, allow_abbrev=False)
    cli.add_argument('before', type=Path)
    cli.add_argument('after', type=Path)
    cli.add_argument('--json', action='store_true', help='Print every difference as JSON')
    cli.add_argument('--strict', action='store_true', help='Exit 1 on differences. Invalid input exits 2.')
    args = cli.parse_args(argv)
    try:
        result = compare(args.before, args.after)
    except (OSError, ValueError) as exc:
        cli.error(str(exc))
    if args.json:
        print(json.dumps(result, allow_nan=False))
    else:
        report(result)
    return int(args.strict and any(result[k] for k in ('changed', 'new', 'missing')))


if __name__ == '__main__':
    sys.exit(main())
