"""Test, package and publish one versioned Mac game from main."""

import argparse
from concurrent.futures import ThreadPoolExecutor
from contextlib import contextmanager
import hashlib
from pathlib import Path
import plistlib
import re
import shutil
import subprocess
import sys
import tempfile
import time

import batch
import build_check
import doctor
from instances import game_app

ROOT = Path(__file__).resolve().parents[1]
BUILD = ROOT / '.build'
SHARE = ROOT / 'unreal/share-mac.py'
CURRENT = ROOT / 'dist/Current'
DRILLS = ('recover', 'guard-reply', 'knee-limp')
GENERATED = {'unreal/Content/Arena/': ('unreal/materials.py', 'unreal/textures.py'),
             'unreal/Content/FightGear/': doctor.TAILORING}
times = []


@contextmanager
def step(name):
    print(f'{name}...', flush=True)
    started = time.monotonic()
    yield
    times.append((name, time.monotonic() - started))
    print(f'  {times[-1][1]:.1f}s', flush=True)


def run(*command, log=None):
    command = [str(c) for c in command]
    if not log:
        done = subprocess.run(command, cwd=ROOT, capture_output=True, text=True)
        if done.returncode:
            raise ValueError(f"{' '.join(command[:2])} failed. {done.stderr.strip()}")
        return done.stdout
    with log.open('w') as stream:
        if subprocess.run(command, cwd=ROOT, stdout=stream, stderr=subprocess.STDOUT).returncode:
            tail = '\n'.join(log.read_text(errors='replace').splitlines()[-25:])
            where = f' Full log in {log}' if log.parent == BUILD else ''
            raise ValueError(f'{Path(command[1]).name} failed on {log.stem}.{where}\n{tail}')


def git(*args):
    return run('git', *args).strip()


def info(app):
    path = app / 'Contents/Info.plist'
    return plistlib.loads(path.read_bytes()) if path.is_file() else {}


def remote():
    refs = dict(reversed(line.split('\t')) for line in
                git('ls-remote', '--refs', 'origin', 'refs/heads/main', 'refs/tags/v*').splitlines())
    return refs.pop('refs/heads/main', None), [name.removeprefix('refs/tags/v') for name in refs]


def published(folder):
    path = folder / 'versions'
    return [line.split() for line in path.read_text().splitlines()] if path.is_file() else []


def next_version(minor, tagged, folder):
    names = {*tagged, *(tag.removeprefix('v') for tag in git('tag', '--list', 'v*').split()),
             *(entry[0] for entry in published(folder))}
    numbers = [tuple(map(int, name.split('.'))) for name in names if re.fullmatch(r'\d+\.\d+\.\d+', name)]
    major, middle, last = max(numbers, default=(0, 1, 0))
    return f'{major}.{middle + 1}.0' if minor else f'{major}.{middle}.{last + 1}'


def check():
    parser = argparse.ArgumentParser()
    batch.selection_options(parser)
    args = parser.parse_args(['--suite', 'all', '--pack', str(ROOT / 'combat/packs'), '--mirrors'])
    source = batch.signature()
    binary = batch.build(source)
    _, trials = batch.select_trials(args, batch.catalog(binary))
    rows = batch.scan_trials(binary, source, trials)
    failed = sorted((row['case'], row['errors']) for row in rows if row['errors'])
    print(f'  {len(rows)} checks, {len(failed)} failed')
    for case, problem in failed:
        print(f'  FAILED {case}  {problem}')
    return failed


def generator_changed(commit, script):
    if not git('ls-tree', '--name-only', commit, '--', script):
        return True
    before = git('show', f'{commit}:{script}')
    renamed = before.replace("'Intermediate' / 'FightClub'", "'Intermediate' / 'Combate'").replace(
        "'Intermediate/FightClub'", "'Intermediate/Combate'")
    return renamed == before or renamed != git('show', f'HEAD:{script}')


def stale_content():
    commit = info(game_app(CURRENT)).get('CombateCommit')
    manifest = CURRENT / 'studio-sources.sha256'
    if not commit or not manifest.is_file():
        return []
    changed = set(git('diff', '--name-only', commit, 'HEAD').splitlines())
    shipped = dict(reversed(line.split(None, 1)) for line in manifest.read_text().splitlines())
    stale = []
    for folder, scripts in GENERATED.items():
        assets = {name: digest for name, digest in shipped.items() if name.startswith(folder)}
        if (assets and any(generator_changed(commit, script) for script in changed.intersection(scripts))
                and all((ROOT / name).is_file() and batch.digest((ROOT / name).read_bytes()) == digest
                        for name, digest in assets.items())):
            stale.append(folder)
    return stale


def package():
    sys.path.insert(0, str(ROOT / 'unreal'))
    import launch
    launch.prepare_simulation()
    log = BUILD / 'release-package.log'
    before = set(BUILD.glob('package.*'))
    try:
        run('bash', ROOT / 'unreal/package-local.sh', '--low-power', log=log)
    except ValueError:
        for folder in set(BUILD.glob('package.*')) - before:
            shutil.rmtree(folder)
        raise
    folder, = set(BUILD.glob('package.*')) - before
    return folder / 'Mac/Combate.app'


def stamp(app, version, commit, candidate):
    path = app / 'Contents/Info.plist'
    data = plistlib.loads(path.read_bytes())
    data.update(CFBundleShortVersionString=version, CombateCommit=commit, CombateCandidate=candidate,
                CombateBuild=f"{'Beta ' if version.startswith('0.') else ''}{version}{' candidate' if candidate else ''}   {commit[:7]}")
    path.write_bytes(plistlib.dumps(data))
    run('codesign', '--force', '--sign', '-', '--preserve-metadata=entitlements,identifier,flags', app)
    run('codesign', '--verify', '--deep', '--strict', app)


def smoke(app):
    cli = [sys.executable, ROOT / 'combat/cli.py']
    with tempfile.TemporaryDirectory(prefix='smoke-', dir=BUILD) as tmp:
        tmp = Path(tmp)
        drills = [part for name in DRILLS for part in ('--drill', name)]
        run(*cli, '--no-upload', 'test', tmp / 'takes', '--suite', 'none', *drills, log=tmp / 'takes.log')
        takes = sorted((tmp / 'takes').glob('part-*/*.cmb'))
        jobs = {'frames': [*cli, 'play', '--app', app, '--drill', DRILLS[0], '--frames', tmp / 'frames',
                           '--frame-ticks', '0,60,120']}
        for half in range(2):
            for mode in ('recorded', 'game'):
                jobs[f'{mode}-{half}'] = [*cli, 'inspect', *takes[half::2], '--app', app, '--no-daemon', '--rig',
                                          '--output', tmp / mode / str(half), *(['--resimulate'] * (mode == 'game'))]
        with ThreadPoolExecutor() as pool:
            list(pool.map(lambda job: run(*job[1], log=tmp / f'{job[0]}.log'), jobs.items()))
        reports = [p for p in sorted((tmp / 'recorded').glob('*/*.csv')) if p.name != 'summary.csv']
        different = [p.name for p in reports
                     if p.read_bytes() != (tmp / 'game' / p.relative_to(tmp / 'recorded')).read_bytes()]
        if not takes or len(reports) < 3 * len(takes) or different:
            raise ValueError('The packaged game and the simulator disagree on ' + (', '.join(different) or 'every drill'))
        print(f'  {len(takes)} fights match the simulator on every tick, {len(list((tmp / "frames").glob("*.png")))} frames rendered')


def share(folder, *args):
    subprocess.run([sys.executable, str(SHARE), '--folder', str(folder), *map(str, args)], cwd=ROOT, check=True)


def switch(app):
    print('  ' + run(sys.executable, ROOT / 'unreal/install-local.py', app).strip())


def prune(folder):
    kept = {entry[0] for entry in published(folder)}
    busy = {Path(game['path']).resolve() for game in doctor.running_games() or []}
    for build in (ROOT / 'dist/builds').iterdir():
        app = game_app(build)
        data = info(app)
        if ('CombateBuild' in data and data['CFBundleShortVersionString'] not in kept
                and build.resolve() != CURRENT.resolve() and app.resolve() not in busy):
            shutil.rmtree(build)


def rollback(folder, version):
    if version not in {entry[0] for entry in published(folder)}:
        raise ValueError(f'{version} is not kept. See ./combate release --list')
    share(folder, '--rollback', version)
    files = dict(reversed(line.split(None, 2)[::2]) for line in (folder / 'builds' / version).read_text().splitlines())
    for build in (ROOT / 'dist/builds').glob('*'):
        app = game_app(build)
        signature = f'Contents/MacOS/{app.stem}', 'Contents/_CodeSignature/CodeResources'
        if all((app / name).is_file() and hashlib.sha256((app / name).read_bytes()).hexdigest() == files.get(name)
               for name in signature):
            return switch(app)
    print('  No local copy of that build here, so this Mac still starts the newer one.')


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    mode = parser.add_mutually_exclusive_group()
    mode.add_argument('--candidate', action='store_true', help='Package this commit for testing. Never publishes or tags.')
    mode.add_argument('--list', action='store_true', help='Show the kept versions')
    mode.add_argument('--rollback', metavar='VERSION', help='Publish a kept version again without rebuilding')
    parser.add_argument('--minor', action='store_true', help='Start the next 0.N.0 for a big update. The default adds one to the last number')
    parser.add_argument('--folder', type=Path, default=Path.home() / 'Previews/combate', help='Published folder')
    args = parser.parse_args()
    if args.list:
        return share(args.folder, '--list')
    if args.rollback:
        return rollback(args.folder, args.rollback)

    commit = git('rev-parse', 'HEAD')
    if git('status', '--porcelain'):
        raise ValueError('Commit or remove local changes first')
    tip, tagged = remote()
    if not args.candidate:
        if commit != tip:
            raise ValueError(f"Releases come from main. This checkout is on {commit[:7]} and main is {(tip or 'missing')[:7]}")
        if not CURRENT.is_symlink():
            raise ValueError('Release from the checkout the Desktop game starts from. This one has no dist/Current.')
    busy = build_check.workload()
    if busy:
        raise ValueError('Not packaging now. ' + '. '.join(busy))
    version = next_version(args.minor, tagged, args.folder)
    print(f"Combate {version}{' candidate' if args.candidate else ''} from {commit[:7]}")

    with step('Quick checks'):
        failed = check()
    if failed and not args.candidate:
        raise ValueError(f'{len(failed)} failed checks. Nothing was packaged.')
    stale = stale_content()
    if stale:
        raise ValueError(f"{', '.join(stale)} is older than its generator. Run ./combate build editor first.")
    BUILD.mkdir(exist_ok=True)
    with step('Package'):
        app = package()
    with step('Stamp version'):
        stamp(app, version, commit, args.candidate)
    with step('Try the packaged game'):
        smoke(app)

    if args.candidate:
        keep = BUILD / 'candidate'
        shutil.rmtree(keep, ignore_errors=True)
        app.parent.rename(keep)
        shutil.rmtree(app.parents[1])
        print(f'Candidate ready. Nothing was published.\n./combate play --app {keep / app.name}')
    else:
        if git('rev-parse', 'HEAD') != commit or git('status', '--porcelain'):
            raise ValueError('The checkout changed during the release. Nothing was published.')
        with step('Install on this Mac'):
            switch(app)
            shutil.rmtree(app.parents[1])
        with step('Publish'):
            share(args.folder)
            prune(args.folder)
        with step('Tag'):
            try:
                git('tag', f'v{version}', commit)
                git('push', 'origin', f'refs/tags/v{version}')
            except ValueError as error:
                raise ValueError(f'{version} is live but its tag did not reach GitHub. '
                                 f'Run git push origin v{version}\n{error}') from None
        print(f'Released {version}')
    print('\n'.join(f'{seconds:7.1f}s  {name}' for name, seconds in [*times, ('Total', sum(t for _, t in times))]))
