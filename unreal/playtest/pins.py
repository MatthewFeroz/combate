"""Compare the fitted torso clothing during the held part of two pin replays."""
import argparse
import csv
import math
from pathlib import Path
from statistics import median as middle
import sys


def read(path):
    with path.open(newline='', encoding='utf-8-sig') as stream:
        yield from csv.DictReader(stream)


def samples(path):
    result, frames = {}, {}
    for row in read(path):
        tick = int(row['tick'])
        parts = frames.setdefault(tick, {})
        key = (row['slot'], row['layer'])
        if key in parts or key[0] not in ('1', '2') or key[1] not in ('skin', 'kit'):
            raise ValueError(f'{path.name} invalid row at tick {tick}')
        state = (int(row['frame']), row['pin_owner'], float(row['pressure']))
        if not 0 <= state[2] <= 1 or state[1] not in ('0', '1', '2'):
            raise ValueError(f'{path.name} invalid pressure or owner at tick {tick}')
        parts[key] = (state, row['fighter'])
        fields = [row[key] for key in ('pin_samples', 'pin_overlaps', 'min_gap_mm', 'median_gap_mm')]
        if not any(fields):
            continue
        count, overlaps = map(int, fields[:2])
        minimum, median = map(float, fields[2:])
        if not (row['layer'] == 'kit' and row['pin_owner'] == row['slot'] and row['slot'] in ('1', '2')
                and 0 <= overlaps <= count <= 400 and count > 0 and math.isfinite(minimum)
                and math.isfinite(median) and minimum <= median and tick not in result):
            raise ValueError(f'{path.name} invalid contact at tick {tick}')
        if (minimum < 0 and not overlaps) or (minimum > 0 and overlaps):
            raise ValueError(f'{path.name} inconsistent gap at tick {tick}')
        hand = row.get('frame_hand', '')
        gap = None
        if hand or row.get('frame_gap_mm'):
            gap = float(row['frame_gap_mm'])
            if (hand not in ('L', 'R') or row['frame_material'] not in ('skin', 'kit') or
                    row['frame_target'] not in ('torso', 'L arm', 'R arm') or not math.isfinite(gap) or gap < 0):
                raise ValueError(f'{path.name} invalid framing hand at tick {tick}')
        result[tick] = (state, count, overlaps, minimum, median, hand, gap)
    if not result:
        raise ValueError(f'{path.name} no settled pin samples')
    if list(frames) != list(range(min(frames), max(frames)+1)) or len(result) != max(result)-min(result)+1:
        raise ValueError(f'{path.name} expected one continuous hold')
    if len({(v[0][1], v[5]) for v in result.values()}) != 1:
        raise ValueError(f'{path.name} inconsistent framing hand or owner')
    for tick, parts in frames.items():
        if (len(parts) != 4 or len({p[0] for p in parts.values()}) != 1 or
                any(parts[s, 'skin'] != parts[s, 'kit'] for s in ('1', '2'))):
            raise ValueError(f'{path.name} inconsistent fighters or state at tick {tick}')
    return result, frames


def measure(path, rows):
    stem = path.name.removesuffix('.torso.csv')
    spans, crossings = {}, set()
    first = next(iter(rows.values()))
    owner, hand = first[0][1], first[5]
    bottom = f'P{3-int(owner)} {hand} hand'
    targets = {f'P{owner} {z}' for z in ('torso', 'L arm', 'R arm')}
    for row in read(path.with_name(stem + '.issues.csv')):
        tick = int(row['tick'])
        if tick not in rows or row['kind'] != 'crossing':
            continue
        pair = {row['from'], row['to']}
        if bottom in pair and targets.intersection(pair) and row['material'] != 'kit':
            crossings.add(tick)
        if pair == {'P1 torso', 'P2 torso'}:
            span = float(row['measure'])
            if not math.isfinite(span) or span < 0 or row['unit'] != 'mm span':
                raise ValueError(f'{path.name} invalid torso trace at tick {tick}')
            spans[tick] = max(spans.get(tick, 0), span)
    count = sum(v[1] for v in rows.values())
    hits = sum(v[2] for v in rows.values())
    minimum, worst = min((v[3], t) for t, v in rows.items())
    gaps = [v[6] for v in rows.values()] if hand else []
    return dict(ticks=len(rows), samples=count, overlaps=hits, overlap_pct=round(100*hits/count, 3),
                minimum_mm=minimum, worst_tick=worst, lowest_median_mm=min(v[4] for v in rows.values()),
                torso_crossing_ticks=len(spans), longest_trace_mm=max(spans.values(), default=0),
                frame_hand=hand, frame_median_mm=round(middle(gaps), 4) if gaps else '',
                frame_max_mm=max(gaps, default=''), frame_crossing_ticks=len(crossings) if hand else '')


def compare(before, after):
    def files(root):
        return {p.name: p for p in root.glob('*.torso.csv')}
    old, new = files(before), files(after)
    if not old or old.keys() != new.keys():
        raise ValueError('Expected matching nonempty sets of pin reports')
    for name in sorted(old):
        first, base = samples(old[name])
        second, current = samples(new[name])
        if first.keys() != second.keys() or base != current or any(first[t][5] != second[t][5] for t in first):
            raise ValueError(f'{name} pin ticks, fighters, hand, owner or pressure changed')
        for build, path, frames in [('before', old[name], first), ('after', new[name], second)]:
            yield dict(capture=name.removesuffix('.torso.csv'), build=build, **measure(path, frames))


if __name__ == '__main__':
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('before', type=Path)
    parser.add_argument('after', type=Path)
    args = parser.parse_args()
    try:
        rows = list(compare(args.before, args.after))
    except (ValueError, OSError, KeyError, TypeError) as exc:
        parser.error(str(exc))
    writer = csv.DictWriter(sys.stdout, list(rows[0]), lineterminator='\n')
    writer.writeheader()
    writer.writerows(rows)
