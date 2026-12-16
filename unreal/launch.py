import argparse
import json
import os
from pathlib import Path
import shutil
import struct
import subprocess
import sys

project = Path(__file__).resolve().parent
descriptor = project / 'FightClub.uproject'
source = project.parent / 'assets'
generated = project / 'Intermediate' / 'FightClub'
runtime = project / 'Content' / 'CombatData'
windows = sys.platform == 'win32'
python = project.parent / '.build/venv' / ('Scripts/python.exe' if windows else 'bin/python')
python = python if python.exists() else sys.executable
fighters = ('Fighter01', 'Fighter02')


def needs_update(outputs, inputs):
    return any(not path.is_file() for path in outputs) or (
        min(path.stat().st_mtime_ns for path in outputs) < max(path.stat().st_mtime_ns for path in inputs)
    )


def prepare():
    runtime.mkdir(parents=True, exist_ok=True)
    generated.mkdir(parents=True, exist_ok=True)
    for name in ('type.bin', 'MHR-LICENSE.txt', 'CREDITS.txt', 'OFL.txt'):
        shutil.copy2(source / name, runtime / name)
    support = project.parent / 'tools/support.py'
    meshes = [source / 'kai.mesh', source / 'rook.mesh']
    for index, mesh in enumerate(meshes, 1):
        with mesh.open('rb') as stream:
            vertices, indices = struct.unpack('<II', stream.read(8))
            rig = stream.read(499 * 12)
        if (not vertices or not indices or indices % 3 or len(rig) != 499 * 12
                or 8 + len(rig) + vertices * 48 + indices * 4 != mesh.stat().st_size):
            raise ValueError(f'Incompatible combat measurements in {mesh}')
        (runtime / f'Fighter{index:02d}.rig').write_bytes(rig)
    if needs_update([generated / 'support_mesh.h'], [support, *meshes]):
        subprocess.run([sys.executable, support, *meshes, generated / 'support_mesh.h'], check=True)
    inputs = [source / name for name in ('stone.jpg', 'harbor.jpg', 'Poppins-BlackItalic.ttf', 'type.png')]
    textures = [generated / f'T_{name}.tga' for name in ('Ring', 'Overlay', 'Harbor')]
    if needs_update(textures, [project / 'textures.py', *inputs]):
        subprocess.run([python, project / 'textures.py'], check=True)
    print('Prepared combat measurements, ground support and arena textures.', flush=True)


def engine_root(override):
    if override:
        return Path(override).expanduser().resolve()
    version = json.loads(descriptor.read_text())['EngineAssociation']
    if windows:
        roots = [Path(os.environ.get('ProgramFiles', r'C:\Program Files')) / 'Epic Games',
                 Path.home() / 'Epic Games']
    else:
        roots = [Path('/Users/Shared/Epic Games'), Path('/Users/Shared'), Path('/Applications')]
    for root in roots:
        candidate = root / f'UE_{version}'
        if (candidate / 'Engine/Build/Build.version').is_file():
            return candidate
    raise SystemExit(f'Unreal Editor {version} not found. Install it in Epic Games Launcher or pass --engine /path/to/UE_{version}.')


def generate(commandlet, file, render=True):
    script = (project / file).as_posix()
    command = [commandlet, descriptor, '-run=pythonscript', '-unattended', '-nop4', '-nosplash',
               '-NoSound', '-NoAnalytics', '-NoSendUnattendedBugReports', '-stdout']
    command += ['-AllowCommandletRendering', '-RenderOffscreen'] if render else ['-nullrhi']
    if windows:
        command = subprocess.list2cmdline(command) + f' -script="{script}"'
    else:
        command.append(f'-script="{script}"' if ' ' in script else f'-script={script}')
    subprocess.run(command, check=True)


def wardrobe(commandlet):
    gear = project / 'Content/FightGear'
    sources = [project / 'tailoring_source.py']
    outputs = [gear / 'M_Weave.uasset']
    for name in fighters:
        base = project / 'Content/MetaHumans' / name
        sources.extend([base / 'Body' / f'SKM_{name}_BodyMesh.uasset', base / 'Clothing' / f'{name}_Outfits.uasset'])
        outputs.extend([gear / f'SK_{name}.uasset', runtime / f'{name}.sole'])
    if not needs_update(outputs, [*sources, project / 'tailor.py', project / 'gear.py']):
        return
    patterns = [generated / f'{name}.pattern' for name in fighters]
    if needs_update(patterns, sources):
        generate(commandlet, 'tailoring_source.py', render=False)
    subprocess.run([python, project / 'tailor.py'], check=True)
    generate(commandlet, 'gear.py')
    for path in outputs:
        if not path.is_file():
            raise SystemExit(f'Failed to generate {path}. Check the Unreal Editor log.')


def stage_roster(editor):
    workshop = project.parent / 'workshop'
    assembled = workshop / 'Content/MetaHumans'
    staged = project / 'Content/MetaHumans'
    missing = [name for name in fighters if not (staged / name).exists()]
    if any(not (assembled / name / f'BP_{name}.uasset').is_file() for name in missing):
        for name in fighters:
            character = workshop / 'Content/SourceRoster' / f'{name}.uasset'
            if not character.is_file() or character.stat().st_size < 1024:
                raise SystemExit(f'Missing Creator data for {name}. Run git lfs install --local and git lfs pull.')
        script = (workshop / 'assemble.py').as_posix()
        print('Assembling saved MetaHumans locally in Fighter Workshop.', flush=True)
        command = [editor, workshop / 'FighterWorkshop.uproject', '-unattended', '-nop4', '-nosound',
                   '-nosplash', '-NoRestoreOpenAssetTabs', '-NoAnalytics', '-NoSendUnattendedBugReports',
                   '-RenderOffscreen', '-stdout', '-FullStdOutLogOutput']
        if windows:
            command = subprocess.list2cmdline(command) + f' -ExecutePythonScript="{script}"'
        else:
            command.append(f'-ExecutePythonScript="{script}"' if ' ' in script else f'-ExecutePythonScript={script}')
        subprocess.run(command, check=True, cwd=workshop)
    for name in fighters:
        folder = staged / name
        source_folder = assembled / name if name in missing else folder
        for asset in (f'BP_{name}', f'Clothing/{name}_Outfits', f'Body/SKM_{name}_BodyMesh',
                      f'Body/SKM_{name}_BodyMesh_DNA', f'Face/SKM_{name}_FaceMesh', f'Face/SKM_{name}_FaceMesh_DNA'):
            if not (source_folder / f'{asset}.uasset').is_file():
                raise SystemExit(f'Incomplete roster in {source_folder}. Missing {asset}. See workshop/README.md.')
        if name in missing:
            shutil.copytree(source_folder, folder)


def build_editor(engine):
    if windows:
        target = 'Win64'
        build = engine / 'Build/BatchFiles/Build.bat'
        editor = engine / 'Binaries/Win64/UnrealEditor.exe'
        commandlet = editor.with_name('UnrealEditor-Cmd.exe')
        builder = [build]
    else:
        target = 'Mac'
        build = engine / 'Build/BatchFiles/Mac/Build.sh'
        editor = engine / 'Binaries/Mac/UnrealEditor.app/Contents/MacOS/UnrealEditor'
        commandlet = editor
        builder = ['/bin/bash', build]
    for tool in (build, editor, commandlet):
        if not tool.is_file():
            raise SystemExit(f'Missing {target} Unreal tool: {tool}')
    prepare()
    stage_roster(editor)
    subprocess.run([*builder, 'FightClubEditor', target, 'Development',
                    f'-Project={descriptor}', '-WaitMutex'], check=True)
    wardrobe(commandlet)
    look = project / 'Content/Arena'
    outputs = [look / f'M_{name}.uasset' for name in ('Ring', 'Overlay', 'Harbor', 'Clay', 'Marks')]
    outputs.extend(look / f'T_{name}.uasset' for name in ('Ring', 'Overlay', 'Harbor'))
    if not needs_update(outputs, [project / 'materials.py', *(generated / f'T_{name}.tga' for name in ('Ring', 'Overlay', 'Harbor'))]):
        return editor
    generate(commandlet, 'materials.py')
    for name in ('Ring', 'Overlay', 'Harbor', 'Clay', 'Marks'):
        if not (project / 'Content/Arena' / f'M_{name}.uasset').is_file():
            raise SystemExit(f'Unreal did not generate M_{name}. Check Saved/Logs/FightClub.log.')
    return editor


def launch():
    parser = argparse.ArgumentParser(description='Prepare, build and launch Fight Club on Windows or macOS.')
    parser.add_argument('--engine', default=os.environ.get('UE_ROOT'))
    parser.add_argument('--study', type=int, choices=range(1, 12), help='Open a Move Study in standalone play')
    parser.add_argument('--stop', action='store_true', help='Pause at the first impact in Move Study')
    parser.add_argument('--capture', action='store_true', help='Save a screenshot on impact')
    mode = parser.add_mutually_exclusive_group()
    mode.add_argument('--prepare', action='store_true', help='Stage data without requiring Unreal Editor')
    mode.add_argument('--build-only', action='store_true', help='Build and fit the roster without opening a window')
    mode.add_argument('--play', action='store_true', help='Start in a standalone game window instead of the editor')
    args = parser.parse_args()
    if (args.stop or args.capture) and not args.study:
        parser.error('--stop and --capture require --study')
    if (args.prepare or args.build_only) and args.study:
        parser.error('A build-only operation cannot launch Move Study')
    if args.prepare:
        prepare()
        return
    editor = build_editor(engine_root(args.engine) / 'Engine')
    if args.build_only:
        return
    options = ['-game', '-windowed', '-ResX=1440', '-ResY=810'] if args.play or args.study else []
    if args.study:
        options.append(f'-FightStudy={args.study}')
    if args.stop or args.capture:
        options.append('-FightStop')
    if args.capture:
        options.append('-FightCapture')
    subprocess.Popen([editor, descriptor, *options], cwd=project, start_new_session=True)


if __name__ == '__main__':
    launch()
