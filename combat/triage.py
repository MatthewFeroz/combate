"""Rank consecutive findings from a Combate fit report for manual replay review."""

import argparse
from collections import Counter, defaultdict
from contextlib import contextmanager
import csv
import hashlib
import json
import math
from pathlib import Path
import re
import shlex

UNITS = {'snap': 'deg', 'bend': 'deg', 'mat': 'mm below', 'crossing': 'mm span'}
ANGLES = 'elbow_deg knee_deg wrist_deg ankle_deg'.split()
TWISTS = ['upperarm_twist_deg', 'forearm_twist_deg']
ZONE = re.compile(r'P[12] (?:head|torso|[LR] (?:arm|forearm|hand|thigh|shin|foot))')
JOINT = re.compile(r'P[12] [LR] (?:elbow|knee|wrist|ankle|arm twist|forearm twist)')
GUIDE = ('Heuristic order by severity, kind (snap, bend, mat, crossing), severe frames, total frames and peak. '
         'Folds come last. Span alone cannot establish depth or injury.')


@contextmanager
def report_reader(path):
    with path.open(encoding='utf-8-sig', newline='') as stream:
        reader = csv.DictReader(stream, strict=True)
        try:
            yield reader
        except csv.Error as error:
            raise ValueError(f'{path} line {reader.reader.line_num} — {error}') from error


def rows(path, labels, counts, measures):
    counts, measures = counts.split(), measures.split()
    fields = labels.split() + counts + measures
    with report_reader(path) as reader:
        if 'capture' in fields and 'mode' in (reader.fieldnames or []):
            fields.append('mode')
        if 'capture' in fields and 'first_tick' in (reader.fieldnames or []):
            fields.extend(['first_tick', 'last_tick'])
            counts.extend(['first_tick', 'last_tick'])
        pads = ['heel_weight', 'forefoot_weight']
        if 'sole_mm' in measures and set(pads).issubset(reader.fieldnames or []):
            fields.extend(pads)
            measures.extend(pads)
        if 'capture' in fields and set(TWISTS).issubset(reader.fieldnames or []):
            fields.extend(TWISTS)
            measures.extend(TWISTS)
        if sorted(reader.fieldnames or []) != sorted(fields):
            raise ValueError(f'Unexpected fit columns in {path}')
        for row in reader:
            try:
                if None in row or None in row.values():
                    raise ValueError('Wrong number of columns')
                for key in counts:
                    row[key] = int(row[key])
                    if row[key] < 0:
                        raise ValueError(f'Negative {key}')
                for key in measures:
                    row[key] = float(row[key])
                    if not math.isfinite(row[key]):
                        raise ValueError(f'Nonfinite {key}')
            except ValueError as error:
                raise ValueError(f'{path} line {reader.line_num} — {error}') from error
            yield row


def read_frames(path, summary):
    frames = []
    first = summary.get('first_tick', 0)
    angles = ANGLES + [key for key in TWISTS if key in summary]
    peaks = dict.fromkeys(angles + ['patch_mm', 'below_mm'], 0.)
    count = 0
    for r in rows(path, 'side', 'tick frame freeze slot shared_vertices alerts folds',
                  ' '.join(angles + ['sole_mm', 'patch_mm'])):
        if (r['tick'], r['slot'], r['side']) != (first + count // 4, 1 + count // 2 % 2, 'LR'[count % 2]):
            raise ValueError(f'Unexpected fitted pose order in {path} at row {count + 1}')
        stamp = r['frame'], r['freeze'], r['alerts'], r['folds']
        if count % 4 == 0:
            if frames:
                frame, freeze, _, _ = frames[-1]
                if r['frame'] != frame + (freeze == 0) or (freeze and r['freeze'] != freeze - 1):
                    raise ValueError(f'Inconsistent hitstop in {path} at tick {r["tick"]}')
            frames.append(stamp)
        if stamp != frames[-1] or r['sole_mm'] >= 10000 or r['patch_mm'] < 0:
            raise ValueError(f'Invalid fitted pose in {path} at tick {r["tick"]}')
        if 'heel_weight' in r and (min(r['heel_weight'], r['forefoot_weight']) < 0 or
                                   r['heel_weight'] + r['forefoot_weight'] > 1.00011):
            raise ValueError(f'Invalid sole loading in {path} at tick {r["tick"]}')
        for key in angles:
            if not 0 <= r[key] <= 180:
                raise ValueError(f'Invalid {key} in {path} at tick {r["tick"]}')
            peaks[key] = max(peaks[key], r[key])
        peaks['below_mm'] = max(peaks['below_mm'], -r['sole_mm'])
        if r['shared_vertices']:
            peaks['patch_mm'] = max(peaks['patch_mm'], r['patch_mm'])
        count += 1
    if 'first_tick' in summary and (first + len(frames) - 1 != summary['last_tick'] or summary['last_tick'] > 600):
        raise ValueError(f'Invalid fitted range in {path}')
    minimum = 1 if 'first_tick' in summary else 2
    if not minimum <= summary['frames'] <= 601 or count != 4 * summary['frames']:
        raise ValueError(f'Incomplete fitted frames in {path}')
    for key, value in peaks.items():
        if summary[key] != value:
            raise ValueError(f'{path} disagrees with summary for {key}')
    return frames


def read_issues(path, summary, frames, folds, totals):
    first = summary.get('first_tick', 0)
    groups, counts = defaultdict(list), Counter()
    flagged, severe, between = set(), set(), set()
    span, peak_tick, previous = 0., '', -1
    for r in rows(path, 'kind from to material unit', 'tick frame severe fold regions segments', 'measure x_m y_m z_m'):
        tick, kind, fold = r['tick'], r['kind'], r['fold']
        a, b = r['from'], r['to']
        if tick < previous or not 0 <= tick-first < len(frames) or r['frame'] != frames[tick-first][0]:
            raise ValueError(f'Invalid tick or frame in {path} at tick {tick}')
        previous = tick
        if kind in ('bend', 'snap'):
            valid = JOINT.fullmatch(a) and not b and not r['material'] and not fold and r['measure'] <= 180
        else:
            valid = ZONE.fullmatch(a) and r['material'] in ('skin', 'skin+kit', 'kit')
            if kind == 'crossing':
                jacket = a.endswith((' torso', ' arm', ' forearm')) and r['material'] == 'skin+kit' and not fold
                valid = valid and ZONE.fullmatch(b) and (a != b or jacket) and (not fold or a[:2] == b[:2])
            else:
                valid = valid and b == 'floor' and not fold
        if not valid or r['unit'] != UNITS.get(kind) or r['measure'] <= 0 or fold > 1 or r['severe'] > 1:
            raise ValueError(f'Invalid {kind} finding in {path} at tick {tick}')
        counts[tick, fold] += 1
        if fold:
            totals['fold_rows'] += 1
            if not folds:
                continue
        else:
            counts[kind] += 1
            flagged.add(tick)
            if r['severe']:
                severe.add(tick)
            if kind == 'crossing' and a[:2] != b[:2]:
                between.add(tick)
                if r['measure'] > span:
                    span, peak_tick = r['measure'], str(tick)
        if kind == 'crossing' and b < a:
            a, b = b, a
        groups[kind, a, b, bool(fold)].append(r)
    for tick, (_, _, alerts, folded) in enumerate(frames, first):
        if (counts[tick, 0], counts[tick, 1]) != (alerts, folded):
            raise ValueError(f'Issue counts disagree with frame at tick {tick} in {path}')
    actual = dict(flagged=len(flagged), severe=len(severe), between=len(between), max_span_mm=span, peak_tick=peak_tick)
    actual.update({kind: counts[kind] for kind in UNITS})
    for key, value in actual.items():
        if summary[key] != value:
            raise ValueError(f'{path} disagrees with summary for {key}')
    selected = [frame for frame, _, alerts, folded in frames if alerts or (folds and folded)]
    totals['flagged_ticks'] += len(selected)
    totals['flagged_frames'] += len(set(selected))
    return groups


def runs(marks):
    start = 0
    for i in range(1, len(marks)):
        if marks[i]['frame'] > marks[i-1]['frame'] + 1:
            yield marks[start:i]
            start = i
    yield marks[start:]


def incidents(case, groups, take, mode):
    for (kind, a, b, fold), marks in groups.items():
        for run in runs(marks):
            peak = max(run, key=lambda r: r['measure'])
            item = dict(case=case, kind=kind, sides=[a, b] if kind == 'crossing' else [a], fold=fold,
                        start_tick=run[0]['tick'], end_tick=run[-1]['tick'],
                        frames=len({r['frame'] for r in run}),
                        severe_frames=len({r['frame'] for r in run if r['severe']}),
                        peak_tick=peak['tick'], peak=peak['measure'], unit=peak['unit'], material=peak['material'])
            item['mode'] = mode
            if take:
                option = ' --resimulate' if mode == 'resimulated' else ''
                item['replay'] = f'./combate replay {shlex.quote(str(take))}{option} --tick {peak["tick"]}'
            yield item


def priority(item):
    severe = item['severe_frames']
    return (item['fold'], not severe, tuple(UNITS).index(item['kind']), -severe, -item['frames'],
            -item['peak'], item['case'], item['start_tick'], item['sides'])


def triage(report, takes, folds, limit, crossings=None, min_frames=1, leg_crossings=False):
    summary = report / 'summary.csv' if report.is_dir() else report
    files = defaultdict(list)
    if takes:
        for pattern in ('*.cmb', 'part-*/*.cmb'):
            for path in takes.glob(pattern):
                files[path.name].append(path)
    cases, items = set(), []
    totals = dict(cases=0, ticks=0, flagged_ticks=0, flagged_frames=0, fold_rows=0,
                  include_folds=folds, takes_verified=bool(takes))
    for row in rows(summary, 'capture sha256 peak_tick', 'frames flagged severe between bend snap mat crossing',
                    'max_span_mm patch_mm below_mm elbow_deg knee_deg wrist_deg ankle_deg'):
        name = row['capture']
        mode = row.get('mode', 'recorded')
        if mode not in ('recorded', 'resimulated'):
            raise ValueError(f'Unknown playback mode in {summary} — {mode!r}')
        if (not re.fullmatch(r'[^/\\:\x00-\x1f]+\.cmb', name) or name.casefold() in cases
                or not re.fullmatch('[0-9a-f]{64}', row['sha256'])):
            raise ValueError(f'Invalid or duplicate capture or digest in {summary} — {name!r}')
        cases.add(name.casefold())
        case = name[:-4]
        take = None
        if takes:
            if len(files[name]) != 1 or not files[name][0].is_file():
                raise ValueError(f'Expected one {name} in {takes} or its part directories')
            take = files[name][0].resolve()
            if take.stat().st_size > 16 * 1024**2 or hashlib.sha256(take.read_bytes()).hexdigest() != row['sha256']:
                raise ValueError(f'Capture SHA-256 mismatch for {take}. Run fit again.')
        frames = read_frames(summary.parent / (case + '.frames.csv'), row)
        groups = read_issues(summary.parent / (case + '.issues.csv'), row, frames, folds, totals)
        items.extend(incidents(case, groups, take, mode))
        totals['cases'] += 1
        totals['ticks'] += len(frames)
    if not cases:
        raise ValueError(f'No captures in {summary}')
    for suffix in ('.issues.csv', '.frames.csv'):
        for path in summary.parent.glob('*' + suffix):
            if (path.name[:-len(suffix)] + '.cmb').casefold() not in cases:
                raise ValueError(f'{path} missing from {summary}')
    if leg_crossings:
        items = [i for i in items if i['kind'] == 'crossing'
                 and all(zone.endswith((' thigh', ' shin', ' foot')) for zone in i['sides'])]
    if crossings:
        items = [i for i in items if i['kind'] == 'crossing'
                 and (i['sides'][0][:2] == i['sides'][1][:2]) == (crossings == 'self')]
    items = [item for item in items if item['frames'] >= min_frames]
    items.sort(key=priority)
    return dict(**totals, total_incidents=len(items), incidents=items[:limit], guide=GUIDE)


def main():
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument('fit_report', metavar='FIT_REPORT', type=Path, help='Fit output directory or its summary.csv')
    cli.add_argument('--json', action='store_true', help='Emit all ranked incidents as JSON unless limited')
    cli.add_argument('--limit', metavar='N', type=int, help='Number of incidents to show (default 10 in text)')
    cli.add_argument('--folds', action='store_true', help='Include local folds after other findings')
    cli.add_argument('--takes', metavar='DIRECTORY', type=Path, help='Verify and link captures here or in part-*')
    cli.add_argument('--crossings', choices=('self', 'between'), help='Show only crossings on one body or across fighters')
    cli.add_argument('--leg-crossings', action='store_true', help='Only intersections with a thigh, shin or foot on both sides')
    cli.add_argument('--fail-if-found', action='store_true', help='Exit 1 if any incident matches the filters')
    cli.add_argument('--min-frames', type=int, default=1, help='Fewest distinct simulation frames in one incident')
    args = cli.parse_args()
    if args.min_frames < 1:
        cli.error('--min-frames must be positive')
    if args.limit is not None and args.limit < 1:
        cli.error('--limit must be positive')
    data = triage(args.fit_report, args.takes, args.folds, args.limit if args.json else args.limit or 10,
                  args.crossings, args.min_frames, args.leg_crossings)
    status = int(args.fail_if_found and data['total_incidents'] > 0)
    if args.json:
        print(json.dumps(data, allow_nan=False))
        return status
    print(f"{data['cases']} capture{'s' if data['cases'] != 1 else ''} · "
          f"{data['flagged_ticks']}/{data['ticks']} flagged ticks "
          f"({data['flagged_frames']} distinct frames) · {data['fold_rows']:,} fold rows "
          f"{'included' if args.folds else 'hidden'} · takes {'verified' if args.takes else 'unverified'}")
    if not data['incidents']:
        print('No incidents under the selected filter.')
        return status
    print(f"Showing {len(data['incidents'])}/{data['total_incidents']} incidents. {GUIDE}")
    for i, item in enumerate(data['incidents'], 1):
        kind = ('fold ' if item['fold'] else '') + item['kind']
        start, end = item['start_tick'], item['end_tick']
        when = f'tick {start}' if start == end else f'ticks {start}–{end}'
        unit = {'mat': 'mm below floor', 'snap': 'deg in one tick'}.get(item['kind'], item['unit'])
        material = f" ({item['material']})" if item['material'] else ''
        severity = f"{item['severe_frames']}/{item['frames']} frames severe"
        if item['frames'] == 1:
            severity = '1 severe frame' if item['severe_frames'] else '1 flagged frame'
        peak = f"peak {item['peak']} {unit}{material}"
        if start != end:
            peak += f" at tick {item['peak_tick']}"
        print(f"{i:2}. {item['case']} {when} · {kind} {' / '.join(item['sides'])} · {severity} · {peak}")
        if 'replay' in item:
            print('    ' + item['replay'])
    return status


if __name__ == '__main__':
    try:
        raise SystemExit(main())
    except (OSError, ValueError, csv.Error) as error:
        raise SystemExit(f'Combate triage failed — {error}')
