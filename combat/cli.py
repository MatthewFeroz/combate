"""Combate development commands for local play, simulation and inspection."""

import argparse
import json
from pathlib import Path
import subprocess
import sys

ROOT = Path(__file__).resolve().parents[1]
USAGE = """usage: combate [--no-upload] COMMAND [options]

Use --no-upload before test, merge, boat test or boat check to keep results out of lab history.

Play and capture
  play        Run the current game or a drill. Use --instance NAME for independent saves.
  studio      Start in Fight Studio. Press Tab in a match to save the last exchange.
  captures    List saved exchanges, newest first. Add --instance NAME or --json.
  replay      Open the latest exchange or a .cmb in Studio. Add --tick N or --resimulate.

Measure and review
  drills          List native drills, durations and families. Add --json for agents.
  render          Render a .cmb or prepare a private Linux worker kit without Unreal.
  verify-move     Check a move in memory. Add --record DIR for a CPU player and sheet.
  review          Verify and render moves in parallel. Add --boat to prefer private Linux workers.
  inspect-server  Manage a resident headless Unreal inspect worker (<1s fitted checks).
  boat            Split Linux tests across machines. Use 'boat check DIR' for a full search.
  scan        Measure trials in memory. No capture or replay verification.
  spar        Try clinches and Sasae against the live CPU decision code.
  test        Record and verify identical replays. Optional output folder.
  plan        Divide trials into portable parts. Use work and merge to finish a run.
  work        Process one part of a plan. Use --part N and -j N for local concurrency.
  merge       Check completed parts and write one summary.
  history     Find and rerun failing cases, validate tests or sync the private lab.
  inspect     Measure fitted bodies for the latest capture, a file, or a trial directory.
  triage      Rank related findings from an inspection and locate the worst frame.
  compare     Compare two trial or inspection reports.
  moves       List the move edits saved in Fight Studio. Add --write to put them in the source.
  movement    Measure fitted motion or run the native movement probe.
  measure     Measure contact markers using the Unreal editor.

Build and maintain
  workspace   Start parallel Unreal branches, check conflicts, combine and apply reviewed changes.
  doctor      Check the checkout, assets, installed game and Desktop shortcuts.
  build       Build native tests, the Unreal module (module) or the full editor project (editor).
  framecheck  Check measured move cards and recorded media.
  build-check Decide whether a Mac gameplay check needs a build. Never launches one.
  release     Test, package, version and publish the game from main. Add --candidate, --list or --rollback VERSION.
  package     Stage a low-priority Mac build. Leaves the installed game unchanged.

Use 'combate COMMAND --help' for options."""


def captures():
    from instances import saved_captures
    parser = argparse.ArgumentParser(description='List local Studio captures.')
    parser.add_argument('--instance', metavar='NAME')
    parser.add_argument('--app', type=Path, help='Find the capture library of a specific Mac app')
    parser.add_argument('--json', action='store_true')
    args = parser.parse_args()
    saved = saved_captures(args.instance, args.app)
    if args.json:
        print(json.dumps([str(path) for path in saved]))
    elif saved:
        print(*saved, sep='\n')
    else:
        print('No exchanges saved here yet. Press Tab during a match.')


def build_or_list(command):
    parser = argparse.ArgumentParser(description='Build the simulator or inspect its drill catalog.')
    if command == 'build':
        parser.add_argument('target', nargs='?', default='native', choices=('native', 'editor', 'module'))
    else:
        parser.add_argument('--json', action='store_true')
    args = parser.parse_args()
    if command == 'build' and args.target in ('editor', 'module'):
        return python_script('unreal/launch.py', '--module-only' if args.target == 'module' else '--build-only')
    import batch
    binary = batch.build(batch.signature())
    if command == 'build':
        print(binary)
        return
    _, _, drills = batch.catalog(binary)
    if args.json:
        print(json.dumps([dict(name=n, ticks=t, **spec) for n, (t, spec) in drills.items()]))
    else:
        for name, (ticks, spec) in drills.items():
            print(f"{name:24} {ticks:3} ticks  {spec['family']}")


def spar():
    import batch
    import csv
    from collections import Counter
    from concurrent.futures import ThreadPoolExecutor
    import os
    parser = argparse.ArgumentParser(description='Try a clinch and a Sasae from 0.80 m in both slots against the CPU.')
    parser.add_argument('--seed', type=int, default=3721)
    parser.add_argument('--samples', type=int, default=24, help='Seeds per move, lineup and slot (1–1024)')
    parser.add_argument('--csv', action='store_true', help='Print individual outcomes and event ticks')
    args = parser.parse_args()
    if not 1 <= args.samples <= 1024 or not 0 <= args.seed <= 2**32 - args.samples:
        parser.error('Choose 1–1024 samples within the unsigned 32-bit seed range')
    source = batch.signature()
    binary = batch.build(source)
    budget = int(os.environ.get('COMBATE_NATIVE_JOBS', (os.cpu_count() or 2) // 2))
    workers = min(args.samples, max(1, budget), os.cpu_count() or 1)

    def sample(index):
        first = args.samples * index // workers
        count = args.samples * (index + 1) // workers - first
        command = [binary, '--throws', str(args.seed + first), str(count)]
        output = subprocess.check_output(command, cwd=ROOT, text=True)
        header, _, data = output.partition('\n')
        if data.count('\n') != 12 * count:
            raise ValueError('Incomplete throw trial')
        return header, data

    with ThreadPoolExecutor(workers) as pool:
        parts = list(pool.map(sample, range(workers)))
    if len({header for header, _ in parts}) != 1:
        raise ValueError('Inconsistent throw trial headers')
    raw = parts[0][0] + '\n' + ''.join(data for _, data in parts)
    rows = list(csv.DictReader(raw.splitlines()))
    if len(rows) != 12*args.samples or source != batch.signature():
        raise ValueError('Incomplete throw trial or changed simulation sources')
    if args.csv:
        sys.stdout.write(raw)
        return
    print('Move         Attempts  Catches  CPU breaks  Break %  Landings  Pins')
    for move in [*dict.fromkeys(r['move'] for r in rows), 'All']:
        group = rows if move == 'All' else [r for r in rows if r['move'] == move]
        counts = [sum(int(r[key]) > 0 for r in group)
                  for key in ('catch_tick', 'break_tick', 'land_tick', 'pin_tick')]
        catches, techs, landings, pins = counts
        rate = f'{100*techs/catches:.1f}%' if catches else '—'
        print(f'{move:12} {len(group):8} {catches:8} {techs:11} {rate:>8} {landings:9} {pins:5}')
    breaks = Counter(int(r['break_tick'])-int(r['catch_tick']) for r in rows if int(r['break_tick']))
    uncaught = Counter(r['outcome'] for r in rows if not int(r['catch_tick']))
    print('Before a grip', dict(sorted(uncaught.items())))
    print('CPU breaks by delay after the catch (60 Hz ticks)', dict(sorted(breaks.items())))
    print('Seeded input trials only. Use test for verified replays.')


def python_script(script, *args):
    return subprocess.call([sys.executable, ROOT / script, *args])


def main():
    if sys.version_info < (3, 9):
        raise SystemExit('Combate needs Python 3.9 or newer.')
    no_upload = sys.argv[1:2] == ['--no-upload']
    if no_upload:
        sys.argv.pop(1)
    if len(sys.argv) == 1 or sys.argv[1] in ('--help', '-h', 'help'):
        print(USAGE)
        return
    action = sys.argv.pop(1)
    if no_upload and action not in ('test', 'run', 'merge') and not (
            action == 'boat' and sys.argv[1:2] in (['test'], ['check'])):
        raise SystemExit('--no-upload applies to test, merge, boat test or boat check.')
    sys.argv[0] = 'combate ' + action
    if action in ('build', 'drills'):
        return build_or_list(action)
    if action == 'spar':
        return spar()
    if action == 'captures':
        return captures()
    if action in ('play', 'studio'):
        import instances
        if action == 'studio':
            sys.argv.insert(1, '--studio')
        return instances.main()
    if action in ('scan', 'test', 'run', 'plan', 'work', 'merge'):
        import batch
        sys.argv[0] = 'combate'
        sys.argv.insert(1, 'run' if action == 'test' else action)
        if not no_upload and action in ('test', 'run', 'merge'):
            import fight_history
            return fight_history.run(batch.main)
        return batch.main()
    if action == 'history':
        import fight_history
        return fight_history.main()
    if action in ('inspect', 'replay'):
        import fit
        if action == 'replay':
            sys.argv.insert(1, '--play')
        return fit.main()
    if action == 'boat':
        import remote
        if not no_upload and sys.argv[1:2] in (['test'], ['check']):
            import fight_history
            return fight_history.run(remote.main)
        return remote.main()
    if action == 'build-check':
        import build_check
        return build_check.main()
    if action == 'release':
        import release
        return release.main()
    if action == 'doctor':
        return __import__(action).main()
    if action == 'verify-move':
        import verify_move
        return verify_move.main()
    if action == 'review':
        import preview_pool
        return preview_pool.main()
    if action == 'inspect-server':
        import inspect_server
        return inspect_server.main()
    if action == 'render':
        import preview
        return preview.main()
    if action in ('triage', 'compare', 'workspace', 'moves'):
        return __import__(action).main()
    if action == 'movement':
        return python_script('unreal/movement.py', *sys.argv[1:])
    if action == 'measure':
        return python_script('unreal/launch.py', '--measure', *sys.argv[1:])
    if action in ('package', 'framecheck'):
        parser = argparse.ArgumentParser(description='Stage a candidate Mac app.' if action == 'package' else
                                            'Validate the local frame guide against the simulator.')
        parser.parse_args()
        cmd = ['bash', 'unreal/package-local.sh'] if action == 'package' else ['make', 'check-frame-data', 'PYTHON=' + sys.executable]
        return subprocess.call(cmd, cwd=ROOT)
    raise SystemExit(f'Unknown command {action!r}. See combate --help.')


if __name__ == '__main__':
    try:
        sys.exit(main())
    except (OSError, ValueError, subprocess.SubprocessError) as error:
        raise SystemExit(f'Combate failed — {error}')
    except KeyboardInterrupt:
        raise SystemExit(130)
