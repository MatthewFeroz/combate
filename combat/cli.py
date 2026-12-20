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
  studio      Start in Fight Studio. Press Tab or F8 in a match to save the last exchange.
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
  test        Record and verify identical replays. Optional output folder.
  plan        Divide trials into portable parts. Use work and merge to finish a run.
  work        Process one part of a plan. Use --part N and -j N for local concurrency.
  merge       Check completed parts and write one summary.
  history     Find and rerun failing cases, validate tests or sync the private lab.
  inspect     Measure fitted bodies for the latest capture, a file, or a trial directory.
  triage      Rank related findings from an inspection and locate the worst frame.
  compare     Compare two trial or inspection reports.
  movement    Measure fitted motion or run the native movement probe.
  measure     Measure contact markers using the Unreal editor.

Build and maintain
  workspace   Start parallel Unreal branches, check conflicts, combine and apply reviewed changes.
  doctor      Check the checkout, assets, installed game and Desktop shortcuts.
  build       Build native tests, the Unreal module (module) or the full editor project (editor).
  framecheck  Check measured move cards and recorded media.
  build-check Decide whether a Mac gameplay check needs a build. Never launches one.
  package     Stage a low-priority Mac build. Leaves the installed game unchanged.

Use 'combate COMMAND --help' for options."""


def captures():
    from instances import saved_captures
    parser = argparse.ArgumentParser(description='List local Studio captures.')
    parser.add_argument('--instance', metavar='NAME')
    parser.add_argument('--json', action='store_true')
    args = parser.parse_args()
    saved = saved_captures(args.instance)
    if args.json:
        print(json.dumps([str(path) for path in saved]))
    elif saved:
        print(*saved, sep='\n')
    else:
        print('No exchanges saved here yet. Press Tab or F8 during a match.')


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
    if action in ('triage', 'compare', 'workspace'):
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
