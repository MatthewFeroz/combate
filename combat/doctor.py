"""Check the local checkout and runners without fetching, building or launching the game."""

import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import shutil
import struct
import subprocess
import sys

from instances import game_app

ROOT = Path(__file__).resolve().parents[1]
PRIVATE = 'unreal/Source/Combate/Private'
ARENA = 'unreal/Content/Arena'
GEAR = 'unreal/Content/FightGear'
TAILORING = ('unreal/tailoring_source.py', 'unreal/tailor.py', 'unreal/gear.py')
MODELS = 'unreal/Content/CombatData'
GAME_EXECUTABLES = {'Combate', 'Combate-Mac-Shipping', 'FightClub', 'FightClub-Mac-Shipping'}
RIGS = ('grappler', 'striker')
MAC = sys.platform == 'darwin'


def probe(command, source=''):
    env = dict(os.environ, GIT_NO_LAZY_FETCH='1', GIT_ALLOW_PROTOCOL='', GIT_TERMINAL_PROMPT='0')
    try:
        result = subprocess.run(command, input=source, stdout=subprocess.PIPE, stderr=subprocess.DEVNULL,
                                cwd=ROOT, text=True, errors='replace', timeout=5, env=env)
        if not result.returncode:
            return result.stdout
    except (OSError, subprocess.TimeoutExpired):
        pass
    return None


def checkout():
    info = dict(branch=None, head=None, dirty=None, main=None, ahead=None, behind=None)
    if not (ROOT / '.git').exists():
        return info
    git = ['git', '--no-optional-locks', '-c', 'core.fsmonitor=false']
    status = probe(git + ['status', '--porcelain=v2', '--branch', '--no-ahead-behind',
                          '--untracked-files=normal', '--no-renames', '--ignore-submodules=all', '-z'])
    if not status:
        return info
    records = status.split('\0')
    headers = dict(line[2:].split(' ', 1) for line in records if line.startswith('# branch.'))
    info.update(branch=headers.get('branch.head'), head=headers.get('branch.oid'),
                dirty=any(line and not line.startswith('#') for line in records))
    if info['head'] in (None, '(initial)'):
        info['head'] = None
        return info
    for ref in ('refs/remotes/origin/main', 'refs/heads/main'):
        counts = probe(git + ['rev-list', '--left-right', '--count', info['head'] + '...' + ref, '--'])
        if counts and re.fullmatch(r'\d+\s+\d+\s*', counts):
            ahead, behind = map(int, counts.split())
            info.update(main=ref.split('/', 2)[2], ahead=ahead, behind=behind)
            break
    return info


def compiler():
    override = os.environ.get('CXX')
    candidates = [override] if override else ['clang++', 'g++', 'cl']
    path = next(filter(None, map(shutil.which, candidates)), None)
    if not path:
        return None, False
    name = Path(path).stem.lower()
    if name in ('cl', 'clang-cl'):
        return name, None
    code = '#include <span>\n#include <charconv>\nstatic_assert(__cplusplus >= 202002L);\n'
    return Path(path).name, probe([path, '-std=c++20', '-x', 'c++', '-fsyntax-only', '-'], code) is not None


def executable(path):
    return path.is_file() and os.access(path, os.X_OK)


def native():
    cxx, cxx20 = compiler()
    invalid = []
    stride = struct.calcsize('<3h3b8B5b')
    for fighter in RIGS:
        for ext in ('rig', 'surface'):
            name = f'assets/{fighter}.{ext}'
            try:
                path = ROOT / name
                size = path.stat().st_size if path.is_file() else 0
                if size and (size == 499 * 12 if ext == 'rig' else size % stride == 0):
                    continue
            except OSError:
                pass
            invalid.append(name)
    missing = [name for name in ('combat/batch.py', 'combat/scenarios.py', 'tools/combat_lab.cpp',
                                  'tools/support.py', 'engine/Fight.cpp', f'{PRIVATE}/FightSimulation.cpp',
                                  f'{PRIVATE}/CombatSession.cpp', f'{PRIVATE}/CombatSession.h',
                                  f'{PRIVATE}/CombatDrill.h', f'{PRIVATE}/ExchangeFormat.h')
               if not (ROOT / name).is_file()]
    suffix = '.exe' if os.name == 'nt' else ''
    built = [name for name in ('combat_lab', 'frame_data', 'movement') if executable(ROOT / '.build' / (name + suffix))]
    ready = sys.version_info >= (3, 9) and not (invalid or missing) and cxx20
    return dict(python=sys.version.split()[0], compiler=cxx, cpp20=cxx20, invalid_assets=invalid,
                missing=missing, ready=ready, make=bool(shutil.which('make')), built=built)


def unreal():
    if not MAC and sys.platform != 'win32':
        return dict(editor=None, build=None, uat=None)
    base = Path('/Users/Shared') if MAC else Path(os.environ.get('ProgramFiles', r'C:\Program Files'))
    engine = Path(os.environ.get('UE_ROOT') or base / 'Epic Games/UE_5.9') / 'Engine'
    editor = 'Mac/UnrealEditor.app/Contents/MacOS/UnrealEditor' if MAC else 'Win64/UnrealEditor.exe'
    builds = engine / 'Build/BatchFiles'
    try:
        return dict(editor=executable(engine / 'Binaries' / editor),
                    build=(builds / ('Mac/Build.sh' if MAC else 'Build.bat')).is_file(),
                    uat=(builds / ('RunUAT.sh' if MAC else 'RunUAT.bat')).is_file())
    except OSError:
        return dict(editor=None, build=None, uat=None)


def game_binary(folder):
    app = game_app(folder)
    return app / 'Contents/MacOS' / app.stem if MAC else app


def desktop():
    if not MAC:
        return 'not applicable'
    try:
        folder = Path.home() / 'Desktop'
        names = ('Combate.app', 'Fight Club.app', 'Fight Club - MetaHuman.app')
        shortcuts = [p for p in (folder / name for name in names) if p.is_symlink() or p.exists()]
        if not shortcuts or not all(p.is_symlink() for p in shortcuts):
            return 'unknown (missing shortcut or alias)'
        targets = {p.resolve(strict=True) for p in shortcuts}
        if len(targets) > 1:
            return 'different targets'
        target = targets.pop()
        label = shortcuts[0].name + ' targets' if len(shortcuts) == 1 else f'{len(shortcuts)} shortcuts target'
        if target == ROOT / 'dist/Combate.app':
            return f'{label} dist/Combate.app'
        if target == game_app().resolve():
            return f'{label} the active app directly'
        return 'target outside the active launchers'
    except (OSError, RuntimeError):
        return 'unknown (broken or inaccessible shortcut)'


def running_games():
    if not MAC:
        return []
    processes = probe(['ps', '-A', '-o', 'pid=,comm='])
    if not processes:
        return None
    games = []
    for line in processes.splitlines():
        parts = line.split(None, 1)
        if len(parts) != 2 or not parts[0].isdigit():
            continue
        pid, path = parts
        binary = Path(path)
        if binary.name in GAME_EXECUTABLES:
            app = binary.resolve()
            kind = 'installed game' if app == game_binary(ROOT / 'dist/Current').resolve() else 'other game'
            location = app.parents[2] if app.parent.parts[-2:] == ('Contents', 'MacOS') and app.parents[2].suffix == '.app' else app
        elif binary.name in ('UnrealEditor', 'UnrealEditor-Cmd'):
            cmd = probe(['ps', '-ww', '-p', pid, '-o', 'command=']) or ''
            match = re.search(r'(?:^|\s|")(/.+?/(?:Combate|FightClub)\.uproject)(?=$|\s|")', cmd.removeprefix(path).strip())
            if not match:
                continue
            location = Path(match[1]).resolve()
            kind = 'editor in this checkout' if location == ROOT / 'unreal/Combate.uproject' else 'other editor checkout'
        else:
            continue
        games.append(dict(pid=int(pid), kind=kind, path=str(location)))
    return games


def sources(manifest):
    result = dict(status='unknown', checked=0, changed=[], missing=[], unlisted=[])
    try:
        if not manifest or not manifest.is_file() or manifest.is_symlink():
            return result
        if manifest.stat().st_size > 1024 ** 2:
            raise ValueError
        seen = set()
        for line in manifest.read_text(encoding='utf-8').splitlines():
            entry = re.fullmatch(r'([0-9a-fA-F]{64}) [ *]([a-zA-Z0-9_./-]+)', line)
            if not entry:
                raise ValueError
            digest, name = entry.groups()
            if name.startswith('unreal/Source/FightClub/Private/'):
                name = PRIVATE + '/' + name.removeprefix('unreal/Source/FightClub/Private/')
                if name == PRIVATE + '/FightClub.cpp':
                    name = PRIVATE + '/Combate.cpp'
            path = ROOT / name
            asset = path.parent in (ROOT / ARENA, ROOT / GEAR) and path.suffix == '.uasset'
            fitted = path.parent == ROOT / MODELS and path.suffix in ('.sole', '.rig')
            if (name in seen or name.split('/')[0] not in ('engine', 'unreal', 'assets')
                    or '..' in path.parts or (not asset and not fitted and name not in TAILORING
                                             and path.suffix not in ('.cpp', '.inl', '.h', '.hpp', '.rig', '.surface'))
                    or path.resolve().relative_to(ROOT).as_posix() != name):
                raise ValueError
            seen.add(name)
            if not path.is_file():
                result['missing'].append(name)
            else:
                sha = hashlib.sha256()
                with path.open('rb') as stream:
                    for chunk in iter(lambda: stream.read(65536), b''):
                        sha.update(chunk)
                if sha.hexdigest() != digest.lower():
                    result['changed'].append(name)
            result['checked'] += 1
        if seen:
            files = {p.relative_to(ROOT).as_posix() for folder in (ROOT / 'engine', ROOT / PRIVATE)
                     if folder.resolve() == folder for p in folder.glob('*')
                     if p.suffix in ('.h', '.hpp', '.cpp', '.inl') and p.is_file()}
            for folder in (ARENA, GEAR):
                files.update(p.relative_to(ROOT).as_posix() for p in (ROOT / folder).glob('*.uasset') if p.is_file())
            files.update(TAILORING)
            files.update(p.relative_to(ROOT).as_posix() for p in (ROOT / MODELS).glob('*')
                         if p.suffix in ('.rig', '.sole') and p.is_file())
            result['unlisted'] = sorted(files - seen)
            result['status'] = 'drift' if result['changed'] or result['missing'] or result['unlisted'] else 'listed files match'
    except (OSError, RuntimeError, ValueError):
        result['status'] = 'unknown (invalid or unreadable manifest or source)'
    return result


def studio():
    current = ROOT / 'dist/Current'
    info = dict(current=None, app=None, desktop=desktop(), running=running_games(), sources=sources(None),
                fit=(ROOT / 'combat/fit.py').is_file())
    try:
        active = current.resolve(strict=True)
        info['current'] = 'dist/' + active.relative_to(ROOT / 'dist').as_posix()
        info['app'] = executable(game_binary(active))
        info['sources'] = sources(active / 'studio-sources.sha256')
    except FileNotFoundError:
        info.update(current='broken link' if current.is_symlink() else 'missing', app=False)
    except (OSError, RuntimeError, ValueError):
        info['current'] = 'inaccessible or external'
    return info


def show(report):
    n, g, s, u = (report[k] for k in ('native', 'git', 'studio', 'unreal'))
    check = {True: 'yes', False: 'no', None: 'unknown'}
    print('Native batch', {True: 'available', False: 'blocked', None: 'unverified'}[n['ready']], '| Python', n['python'],
          '| C++20', check[n['cpp20']], f"({n['compiler'] or 'compiler missing'})")
    issues = n['invalid_assets'] + n['missing']
    print('  Missing or invalid inputs  ' + ', '.join(issues) if issues else '  Both rig and surface sizes OK')
    if n['cpp20'] is False:
        print('  Set CXX to a working C++20 compiler with standard library headers.')
    print('  make', check[n['make']], '| .build executables', ', '.join(n['built']) or 'none')
    dirty = {True: 'dirty', False: 'clean', None: 'unknown'}
    base = f"{g['ahead']} ahead, {g['behind']} behind local {g['main']}" if g['main'] else 'main comparison unknown'
    branch = ' '.join(filter(None, (g['branch'], (g['head'] or '')[:12])))
    print('Git', branch or 'unknown', '|', dirty[g['dirty']], '|', base)
    print('Studio  dist/Current ->', s['current'], '| executable', check[s['app']], '| fit script', check[s['fit']])
    if MAC:
        print('  Desktop', s['desktop'])
        if s['running'] is None:
            print('  Could not identify running games')
        for game in s['running'] or []:
            print(f"  Running {game['kind']} (PID {game['pid']})  {game['path']}")
    data = s['sources']
    print('  studio-sources.sha256', data['status'], f"({data['checked']} entries)")
    for key in ('changed', 'missing', 'unlisted'):
        if data[key]:
            print(f"  {len(data[key])} {key}  " + ', '.join(data[key][:3]) + (' ...' if len(data[key]) > 3 else ''))
    print('Unreal (optional)  ' + ' | '.join(f'{k} {check[v]}' for k, v in u.items()))
    print('Next  ' + '  |  '.join(report['next']))


def main():
    parser = argparse.ArgumentParser(prog='./combate doctor', description=__doc__)
    parser.add_argument('--json', action='store_true', help='Include every source mismatch in machine-readable output')
    args = parser.parse_args()
    report = dict(native=native(), git=checkout(), studio=studio(), unreal=unreal())
    blocked = report['native']['ready'] is False
    app = report['studio']
    manifest = app['sources']
    runner = 'boat test' if MAC and shutil.which('boat') else 'test'
    report['next'] = ['./combate doctor --json'] if blocked else [f'./combate {runner} .build/smoke --drill jab-angle']
    if report['git']['behind']:
        report['next'].insert(0, 'git log --oneline HEAD..' + report['git']['main'])
    if not blocked and (manifest['status'] == 'drift' or manifest['unlisted']):
        report['next'].append('./combate doctor --json')
    elif not blocked and MAC and app['app'] and app['fit'] and manifest['status'] == 'listed files match':
        report['next'].append('./combate inspect .build/smoke/part-1')
    if args.json:
        print(json.dumps(report, indent=2))
    else:
        show(report)
    return int(blocked)


if __name__ == '__main__':
    sys.exit(main())
