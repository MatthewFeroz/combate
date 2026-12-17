import argparse
import csv
import math
import os
from pathlib import Path
import shlex
import subprocess
import sys
import tempfile
import time

from launch import build_editor, descriptor, engine_root, project, windows

root = project.parent
build = root / '.build'
probes = [None, 'lead-leg', 'rear-leg', 'lead-hand', 'rear-hand']
events = 'quiet miss hit block crush counter break landing knockout grab pin release'.split()


def selection():
    parser = argparse.ArgumentParser(description='Replay the game inputs and measure fitted MetaHuman support.')
    parser.add_argument('drills', nargs='+')
    parser.add_argument('--fighter', choices=['grappler', 'striker'], help='Fighter starting the drill')
    parser.add_argument('--slot', choices=[1, 2], type=int, help='Player starting the drill')
    parser.add_argument('--subject', choices=['attacker', 'defender'], help='Measure one role instead of both')
    parser.add_argument('--surface', choices=probes[1:], help='Compare the attacking limb with the fitted opponent')
    parser.add_argument('--ticks', type=int, nargs=2, default=[0, 600], metavar=('FIRST', 'LAST'))
    parser.add_argument('--output', type=Path, default=build / 'movement.csv')
    return parser


def read_rows(path):
    with path.open(newline='', encoding='utf-8') as source:
        return list(csv.DictReader(source))


def measure(folder, editor, args):
    first, last = args.ticks
    if not 0 <= first <= last <= 600:
        raise ValueError('Choose an inclusive interval between ticks 0 and 600.')
    if args.surface and (args.subject or not editor):
        raise ValueError('--surface requires both players and the fitted editor.')
    start = time.monotonic()
    subprocess.run(['make', '-s', '.build/movement'], cwd=root, check=True)
    compiled = time.monotonic()
    poses, fit = folder / 'pending.bin', folder / 'fit.csv'
    command = [build / 'movement', poses, str(first), str(last),
               str([None, 'grappler', 'striker'].index(args.fighter)), str(args.slot or 0),
               str([None, 'attacker', 'defender'].index(args.subject)), str(probes.index(args.surface)), *args.drills]
    with (folder / 'ticks.csv').open('wb') as stream:
        subprocess.run(command, stdout=stream, cwd=root, check=True)
    rows = read_rows(folder / 'ticks.csv')
    if not rows:
        raise RuntimeError('Empty input trace.')
    simulated = time.monotonic()
    if editor:
        fit.unlink(missing_ok=True)
        poses.rename(folder / 'poses.bin')
        while not fit.is_file():
            if editor.poll() is not None or time.monotonic() - simulated > 300:
                raise RuntimeError('Unreal did not return a fit. Check the editor log.')
            time.sleep(.015)
        fitted = read_rows(fit)
        if len(fitted) != len(rows):
            raise RuntimeError('Incomplete fitted replay.')
        previous = {}
        for tick, sample in zip(rows, fitted):
            if (tick['series'] != sample['series'] or tick['tick'] != sample['tick'] or
                    int(tick['player']) != int(sample['player']) + 1):
                raise RuntimeError('Mismatched fitted replay.')
            del sample['player']
            tick.update(sample)
            key = tick['series'], tick['player']
            examine(tick, previous.get(key, {}))
            previous[key] = tick
    done = time.monotonic()
    rows = [r for r in rows if int(r['tick']) >= first]
    args.output.parent.mkdir(exist_ok=True, parents=True)
    with args.output.open('w', newline='', encoding='utf-8') as stream:
        table = csv.DictWriter(stream, fieldnames=rows[0].keys())
        table.writeheader()
        table.writerows(rows)
    print(f'{len(rows)} poses   build {compiled-start:.2f}s   simulate {simulated-compiled:.2f}s   '
          f'fit {done-simulated:.2f}s   {args.output}')
    for series, player in dict.fromkeys((r['series'], r['player']) for r in rows):
        group = [r for r in rows if r['series'] == series and r['player'] == player]
        info = group[0]
        print(f"{info['drill']}  P{player} {['Grappler','Striker'][int(info['fighter'])-1]}  ", end='')
        if editor:
            peak = max(group, key=lambda r: r['slide_mm'])
            print(f"peak planted travel {peak['slide_mm']:.2f} mm at {peak['tick']}  ", end='')
            for side in ('lead', 'rear'):
                flex = side + '_elbow_deg'
                step = side + '_elbow_step_mm'
                bent = max(group, key=lambda r: r[flex])
                fast = max(group, key=lambda r: r[step])
                print(f"{side} elbow {bent[flex]:.1f}° at {bent['tick']}, "
                      f"{fast[step]:.1f} mm at {fast['tick']}  ", end='')
            for flag in dict.fromkeys(flag for r in group for flag in r['check'].split()):
                ticks = [int(r['tick']) for r in group if flag in r['check'].split()]
                print(f'{flag} {intervals(ticks)}  ', end='')
            if args.surface and player != info['attacker']:
                contacts = [int(r['tick']) for r in group if int(r['intersections'])]
                closest = min((float(r['surface_gap_mm']) for r in group if r['surface_gap_mm'] != '>150'), default=None)
                print(f"gap {closest if closest is not None else '>150'} mm  crossings {intervals(contacts) or 'none'}  ", end='')
        print(' '.join(f"{events[int(r['event'])]} at {r['tick']}" for r in group if r['event'] != '0'), flush=True)


def intervals(ticks):
    starts = [t for i, t in enumerate(ticks) if not i or t != ticks[i-1]+1]
    ends = [t for i, t in enumerate(ticks) if i+1 == len(ticks) or t != ticks[i+1]-1]
    return ','.join(str(a) if a == b else f'{a}-{b}' for a, b in zip(starts, ends))


def examine(row, previous):
    def value(name):
        v = float(row[name])
        if not math.isfinite(v) or abs(v) > 1e6:
            raise ValueError(f'Invalid {name} at tick {row["tick"]}')
        return v

    flags = []
    for side in ('lead', 'rear'):
        def point(joint):
            return [value(f'{side}_{joint}_{a}_mm') for a in 'xyz']

        elbow = point('elbow')
        upper = [b-a for a, b in zip(point('shoulder'), elbow)]
        lower = [b-a for a, b in zip(elbow, point('wrist'))]
        cosine = sum(a*b for a, b in zip(upper, lower)) / (math.hypot(*upper)*math.hypot(*lower))
        flex = math.degrees(math.acos(max(-1., min(1., cosine))))
        row[side + '_elbow_deg'] = round(flex, 3)
        step = math.dist(elbow, [float(previous[f'{side}_elbow_{a}_mm']) for a in 'xyz']) if previous else 0.
        row[side + '_elbow_step_mm'] = round(step, 3)
        if flex > 145 or step > 150:
            flags.append(side + '-elbow')
    lead, rear, hand = (value(part + '_mm') for part in ['lead_sole', 'rear_sole', 'rear_hand'])
    dx, dz = (value(f'lead_ankle_{a}_mm') - value(f'rear_ankle_{a}_mm') for a in 'xz')
    x, z = value('forward_x'), value('forward_z')
    row['fitted_width_mm'] = round((dx*z-dz*x)*(1 if row['fighter'] == '1' else -1), 3)
    row['fitted_depth_mm'] = round(dx*x+dz*z, 3)
    row['slide_mm'] = 0.
    if row['hold'] != '0' or row['pinned'] != '0':
        pass
    elif row['down'] == '1':
        if .6 <= value('ground_s') <= 1.1 and value('health') > 0 and min(value('rear_palm_mm'), rear) > (8 if row['fighter'] == '2' else 5):
            flags.append('post-gap')
    elif row['move'] == 'Neutral' and row['stun'] == '0':
        if row['fitted_width_mm'] < 100 or row['fitted_depth_mm'] < 200:
            flags.append('stance')
        if min(lead, rear) > 5:
            flags.append('air')
        for side in ['lead', 'rear']:
            if row[side + '_plant'] == previous.get(side + '_plant') == '1':
                row['slide_mm'] = max(row['slide_mm'], value(side + '_sole_drift_mm'))
        if row['slide_mm'] > 3:
            flags.append('slide')
    if min(lead, rear, hand, value('lead_hand_mm')) < -3:
        flags.append('floor')
    row['check'] = ' '.join(flags)


def run():
    parser = selection()
    parser.add_argument('--engine', default=os.environ.get('UE_ROOT'))
    parser.add_argument('--interactive', action='store_true', help='Keep the fitted roster loaded between runs')
    parser.add_argument('--native', action='store_true', help='Only run the simulation')
    args = parser.parse_args()
    build.mkdir(exist_ok=True)
    with tempfile.TemporaryDirectory(prefix='fit-', dir=build) as name:
        folder = Path(name)
        editor = None
        if not args.native:
            exe = build_editor(engine_root(args.engine) / 'Engine')
            command = [exe, descriptor, '-game', '-nullrhi', '-stdout', '-FullStdOutLogOutput', '-unattended', '-NoSound', '-nosplash',
                       '-nop4', '-notraceserver', '-NoAnalytics', '-NoSendUnattendedBugReports',
                       '-ini:EditorPerProjectUserSettings:[/Script/ModelContextProtocol.ModelContextProtocolSettings]:bAutoStartServer=False',
                       f'-UserDir={folder}/', f'-FightFit={folder}', f'-FitOwner={os.getpid()}', '-ExecCmds=t.MaxFPS 30',
                       f'-abslog={build / "movement.log"}']
            if not windows:
                command.append('-ansimalloc')
            with (build / 'movement-start.log').open('wb') as startup:
                editor = subprocess.Popen(command, cwd=project, stdout=startup, stderr=subprocess.STDOUT)
        try:
            request = args
            while True:
                try:
                    measure(folder, editor, request)
                except (subprocess.CalledProcessError, ValueError) as error:
                    if not args.interactive:
                        raise
                    print(error, file=sys.stderr)
                if not args.interactive:
                    break
                while True:
                    try:
                        line = input('Drill and options, Enter to repeat, q to quit > ').strip()
                        if line == 'q':
                            return
                        if line:
                            request = selection().parse_args(shlex.split(line))
                        break
                    except EOFError:
                        return
                    except (SystemExit, ValueError):
                        pass
        finally:
            if editor:
                (folder / 'stop').touch()
                editor.wait(timeout=60)


if __name__ == '__main__':
    run()
