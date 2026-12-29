"""Build a new local-only, standalone Shipping candidate from a closed roster."""
import argparse
import hashlib
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys

HERE = Path(__file__).resolve().parent
ROOT = HERE.parents[1]
UE = Path(os.environ.get('UE_ROOT', '/Users/Shared/Epic Games/UE_5.9')) / 'Engine'
IDENTITY = 'com.matthewferoz.combate.playtest.rollup1220'
FLAGS = ['-ansimalloc', '-NoLLM', '-notraceserver', '-NoAnalytics', '-NoSendUnattendedBugReports']


def sha(path):
    h = hashlib.sha256()
    with path.open('rb') as f:
        for block in iter(lambda: f.read(1 << 20), b''):
            h.update(block)
    return h.hexdigest()


def roster():
    entries = {}
    for line in (HERE / 'content.sha256').read_text().splitlines():
        digest, name = line.split('  ')
        if (name in entries or not re.fullmatch(r'[a-f0-9]{64}', digest)
                or not re.fullmatch(r'(?:Arena|CombatData|FightGear|MetaHumans/(?:Grappler|Striker))/[a-zA-Z0-9_/-]+\.(?:uasset|sole|bin|rig|txt)', name)):
            raise ValueError('Invalid content entry ' + name)
        entries[name] = digest
    return entries


def sources():
    files = {'unreal/Combate.uproject', 'tools/support.py', 'assets/grappler.surface', 'assets/striker.surface'}
    for folder, suffixes in [('unreal/Source', ('.cs', '.h', '.cpp')), ('unreal/Config', ('.ini',)),
                             ('unreal/Build/Mac/Resources', ('.plist', '.entitlements'))]:
        files.update(p.relative_to(ROOT).as_posix() for p in (ROOT / folder).rglob('*') if p.suffix in suffixes)
    files.update('engine/' + p.name for p in (ROOT / 'engine').iterdir() if p.suffix in ('.hpp', '.inl'))
    for src in ('FightSimulation', 'CombatPresentation'):
        unit = ROOT / f'unreal/Source/Combate/Private/{src}.cpp'
        files.update('engine/' + name for name in re.findall(r'^#include "([A-Za-z0-9]+\.cpp)"', unit.read_text(), re.M))
    content = ROOT / 'unreal/Content'
    expected = roster()
    actual = {p.relative_to(content).as_posix() for p in content.rglob('*')
              if p.is_symlink() or (p.is_file() and p.name != '.DS_Store')}
    if actual != expected.keys():
        raise ValueError(f'Unreviewed or missing content: {sorted(actual ^ expected.keys())}')
    files.update('unreal/Content/' + name for name in actual)
    result = {}
    for name in sorted(files):
        p = ROOT / name
        if p.resolve() != p or not p.is_file():
            raise ValueError('Expected regular file ' + name)
        result[name] = sha(p)
        if p.is_relative_to(content) and result[name] != expected[p.relative_to(content).as_posix()]:
            raise ValueError('Content needs review: ' + name)
    for fighter in ('grappler', 'striker'):
        if sha(ROOT / f'assets/{fighter}.rig') != result[f'unreal/Content/CombatData/{fighter.capitalize()}.rig']:
            raise ValueError(f'Unmatched rig: {fighter}')
    return result


def prepare(folder):
    inputs = sources()
    folder.mkdir(parents=True)
    for name, digest in inputs.items():
        p = folder / name
        p.parent.mkdir(parents=True, exist_ok=True)
        shutil.copyfile(ROOT / name, p)
        if sha(p) != digest:
            raise ValueError('Concurrent edit: ' + name)
    support = folder / 'unreal/Intermediate/Combate/support_mesh.h'
    support.parent.mkdir(parents=True)
    subprocess.run([sys.executable, 'tools/support.py', 'assets/grappler.surface', 'assets/striker.surface', support],
                   cwd=folder, check=True)
    config = folder / 'unreal/Config/DefaultEngine.ini'
    settings, count = re.subn(r'^BundleIdentifier=.*$', f'BundleIdentifier={IDENTITY}', config.read_text(), flags=re.M)
    if count != 1:
        raise ValueError('Expected one Mac bundle identifier')
    config.write_text(settings)
    with (folder / 'unreal/Config/DefaultGame.ini').open('a') as config:
        config.write('\n[/Script/EngineSettings.GeneralProjectSettings]\nProjectDisplayedTitle=Combate Combined Review\n')
    inputs['unreal/Config/DefaultEngine.ini'] = sha(folder / 'unreal/Config/DefaultEngine.ini')
    inputs['unreal/Config/DefaultGame.ini'] = sha(folder / 'unreal/Config/DefaultGame.ini')
    inputs['unreal/Intermediate/Combate/support_mesh.h'] = sha(support)
    (folder / 'inputs.json').write_text(json.dumps(inputs, indent=2, sort_keys=True) + '\n')


def package(folder):
    user = folder / 'user'
    user.mkdir(exist_ok=True)
    options = ['-NoSplash', '-NoSound', '-corelimit=3', '-ini:Engine:[DevOptions.Shaders]:NumUnusedShaderCompilingThreads=16',
               *FLAGS, f'-UserDir={user}/']
    command = ['nice', '-n', '15', 'bash', UE / 'Build/BatchFiles/RunUAT.sh', 'BuildCookRun',
               f'-project={folder}/unreal/Combate.uproject', '-ubtargs=-WaitMutex -MaxParallelActions=2',
               '-noP4', '-platform=Mac', '-clientconfig=Shipping', '-build', '-cook', '-stage', '-pak',
               '-package', '-archive', f'-archivedirectory={folder}/archive', '-map=/Engine/Maps/Entry',
               '-unattended', '-utf8output', '-NoCodeSign', '-nodebuginfo',
               '-AdditionalCookerOptions=' + ' '.join(options)]
    subprocess.run(command, cwd=folder, check=True,
                   env=dict(os.environ, DOTNET_CLI_TELEMETRY_OPTOUT='1', UE_DOTNET_NO_USAGE_DATA='1'))
    for name, digest in json.loads((folder / 'inputs.json').read_text()).items():
        if sha(folder / name) != digest:
            raise ValueError('Input changed during build: ' + name)


if __name__ == '__main__':
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument('folder', type=Path, help='New, empty build location outside the checkout, without spaces')
    cli.add_argument('--prepare-only', action='store_true')
    args = cli.parse_args()
    output = args.folder.resolve()
    if output.is_relative_to(ROOT) or re.search(r'\s', str(output)) or output.exists():
        cli.error('Choose a new folder outside the checkout without spaces')
    prepare(output)
    if not args.prepare_only:
        package(output)
