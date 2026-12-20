"""Check the fitted, held poses from the local ground.json playtest."""
import argparse
import csv
import itertools
import math
from pathlib import Path
import re
import statistics
import sys


def samples(folder, stem, slot, fighter, length):
    with (folder / (stem + '.torso.csv')).open() as f:
        rows = [r for r in csv.DictReader(f) if int(r['slot']) == slot and r['layer'] == 'kit']
    if [int(r['tick']) for r in rows] != list(range(length + 1)):
        raise ValueError(f'{stem} P{slot} incomplete tick sequence')
    if any(r['fighter'] != fighter for r in rows):
        raise ValueError(f'{stem} P{slot} expected {fighter}')
    for row in rows:
        if min(int(row[k]) for k in ('front_samples', 'back_samples')) <= 0:
            raise ValueError(f'{stem} P{slot} missing garment patch')
        if not all(math.isfinite(float(row[k])) for k in ('ground_s', 'travel_mm', 'pressure')):
            raise ValueError(f'{stem} P{slot} invalid state')
        if float(row['ground_s']) < 0 and int(row['pin_owner']) != slot and float(row['travel_mm']):
            raise ValueError(f'{stem} P{slot} floor motion outside landing or pin')
    return rows


def measure(rows, first, last, top):
    def values(name):
        data = [float(row[name]) for row in rows[first:last+1]]
        if not all(map(math.isfinite, data)):
            raise ValueError(f'Invalid {name}')
        return data

    def span(seq):
        return max(seq) - min(seq)

    motion, depth = values('travel_mm'), values('depth_mm')
    front, back = values('front_y_mm'), values('back_y_mm')
    fixed, free = (front, back) if top else (back, front)
    def centered(seq):
        mean = statistics.fmean(seq)
        return [v-mean for v in seq]

    x, y = centered(motion), centered(depth)
    scale = math.hypot(*x) * math.hypot(*y)
    track = sum(a*b for a, b in zip(x, y)) / scale if scale else 0
    return dict(first=first, last=last, low_tick=first+free.index(min(free)), high_tick=first+free.index(max(free)),
                requested_mm=span(motion), depth_mm=span(depth), free_mm=span(free), support_mm=span(fixed),
                head_mm=span(values('head_y_mm')), pelvis_mm=span(values('pelvis_y_mm')),
                step_mm=max(abs(a-b) for a, b in zip(free, free[1:])), correlation=track)


def captures(folder, mode):
    with (folder / 'summary.csv').open() as f:
        files = {}
        for row in csv.DictReader(f):
            capture = row['capture']
            if capture in files or row['mode'] != mode or not re.fullmatch('[a-f0-9]{64}', row['sha256']):
                raise ValueError(f'Invalid {mode} summary for {capture}')
            files[capture] = row['sha256'], int(row['frames'])
    return files


def review(source, preview):
    recorded = captures(source, 'recorded')
    simulated = captures(preview, 'resimulated') if preview else None
    windows = {'rest-on-mat': (440, 80, 330), 'pin-pressure': (290, 92, 166), 'backward-stop': (450, 200, 450)}
    for case, (length, first, last) in windows.items():
        for a, b, attacker in itertools.product((1, 2), repeat=3):
            stem = f'pack-{case}-0-{a}{b}-p{attacker}'
            take = stem + '.cmb'
            if recorded[take][1] != length + 1:
                raise ValueError(f'{stem} expected {length + 1} fitted frames')
            if preview:
                if simulated[take] != recorded[take]:
                    raise ValueError(f'Resimulation used a different capture for {stem}')
                for ext in ('frames', 'issues', 'rig', 'torso'):
                    name = f'{stem}.{ext}.csv'
                    if (source / name).read_bytes() != (preview / name).read_bytes():
                        raise ValueError(f'Resimulation differs in {name}')
            for slot in (1, 2):
                fighter = {1: 'Grappler', 2: 'Striker'}[a if slot == attacker else b]
                rows = samples(source, stem, slot, fighter, length)
                if case != 'pin-pressure' and (slot == attacker or case == 'backward-stop' and a == 2):
                    if any(float(r['travel_mm']) or float(r['ground_s']) >= 0 for r in rows):
                        raise ValueError(f'{stem} P{slot} unexpected grounded motion in standing control')
                    continue
                top = slot == attacker
                interval = rows[first:last+1]
                if case == 'pin-pressure':
                    if any(int(r['pin_owner']) != attacker or float(r['pressure']) < .99 for r in interval):
                        raise ValueError(f'{stem} missing sustained pressure')
                    if int(rows[-1]['pin_owner']) or float(rows[-1]['ground_s']) >= 0:
                        raise ValueError(f'{stem} missing release or stand-up')
                elif case == 'backward-stop':
                    if any(float(r['ground_s']) < 1.55 for r in interval):
                        raise ValueError(f'{stem} missing settled stoppage')
                elif any(not .21 <= float(r['ground_s']) < .27 for r in interval) or float(rows[-1]['ground_s']) >= 0:
                    raise ValueError(f'{stem} missing floor hold or stand-up')
                metrics = measure(rows, first, last, top)
                travel = [float(r['travel_mm']) for r in rows]
                metrics['full_step_mm'] = max(abs(a-b) for a, b in zip(travel, travel[1:]))
                ok = (metrics['depth_mm'] > 2 and metrics['correlation'] > .95 and metrics['step_mm'] < 2
                      and metrics['full_step_mm'] < 3
                      and max(metrics[k] for k in ('head_mm', 'pelvis_mm', 'support_mm')) < 1)
                yield dict(capture=stem, slot=slot, fighter=rows[0]['fighter'], support='front' if top else 'back',
                           **{k: round(v, 4) for k, v in metrics.items()}, result='pass' if ok else 'review')


if __name__ == '__main__':
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument('recorded', type=Path)
    cli.add_argument('--preview', type=Path, help='Check every fitted report against a fresh resimulation')
    args = cli.parse_args()
    try:
        results = list(review(args.recorded, args.preview))
    except (ValueError, OSError, KeyError) as error:
        cli.error(str(error))
    output = csv.DictWriter(sys.stdout, fieldnames=list(results[0]), lineterminator='\n')
    output.writeheader()
    output.writerows(results)
    sys.exit(any(r['result'] != 'pass' for r in results))
