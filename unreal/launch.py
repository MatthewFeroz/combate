import argparse
import csv
import json
import math
import os
import re
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

project = Path(__file__).resolve().parent
descriptor = project / 'FightClub.uproject'
source = project.parent / 'assets'
generated = project / 'Intermediate' / 'FightClub'
runtime = project / 'Content' / 'CombatData'
windows = sys.platform == 'win32'
python = project.parent / '.build/venv' / ('Scripts/python.exe' if windows else 'bin/python')
python = python if python.exists() else sys.executable
fighters = ('Grappler', 'Striker')
roster = ('grappler', 'striker')
arena_textures = ('Ring', 'Tatami', 'Dojo', 'DojoWood', 'DojoWoodN', 'DojoWashi', 'DojoSky', 'Overlay', 'Harbor')
arena_materials = ('Ring', 'Tatami', 'Dojo', 'DojoWood', 'DojoGlow', 'DojoMetal', 'DojoSky', 'DojoRays', 'Overlay', 'Harbor', 'Clay', 'Marks', 'Fluids', 'Spray')


def local_options():
    if sys.platform != 'darwin':
        return []
    user = project.parent / '.build' / 'UnrealUser'
    user.mkdir(parents=True, exist_ok=True)
    return ['-ansimalloc', '-notraceserver', '-NoAnalytics', '-NoSendUnattendedBugReports', f'-UserDir={user}/']


def needs_update(outputs, inputs):
    return any(not path.is_file() for path in outputs) or (
        min(path.stat().st_mtime_ns for path in outputs) < max(path.stat().st_mtime_ns for path in inputs)
    )


def prepare_simulation():
    generated.mkdir(parents=True, exist_ok=True)
    runtime.mkdir(parents=True, exist_ok=True)
    shutil.copy2(source / 'portraits.png', runtime / 'portraits.bin')
    support = project.parent / 'tools/support.py'
    surfaces = [source / f'{name}.surface' for name in roster]
    if needs_update([generated / 'support_mesh.h'], [support, *surfaces]):
        subprocess.run([sys.executable, support, *surfaces, generated / 'support_mesh.h'], check=True)


def prepare():
    prepare_simulation()
    for name in ('type.bin', 'MHR-LICENSE.txt', 'CREDITS.txt', 'OFL.txt'):
        shutil.copy2(source / name, runtime / name)
    for fighter, name in zip(fighters, roster):
        rig = (source / f'{name}.rig').read_bytes()
        if len(rig) != 499 * 12:
            raise ValueError(f'Incompatible combat measurements for {name}')
        (runtime / f'{fighter}.rig').write_bytes(rig)
    inputs = [source / name for name in ('stone.jpg', 'harbor.jpg', 'Jost.ttf', 'type.png')]
    textures = [generated / f'T_{name}.tga' for name in arena_textures]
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
    subprocess.run(command if windows else [*command, *local_options()], check=True)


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
        subprocess.run(command if windows else [*command, *local_options()], check=True, cwd=workshop)
    for name in fighters:
        folder = staged / name
        source_folder = assembled / name if name in missing else folder
        for asset in (f'BP_{name}', f'Clothing/{name}_Outfits', f'Body/SKM_{name}_BodyMesh',
                      f'Body/SKM_{name}_BodyMesh_DNA', f'Face/SKM_{name}_FaceMesh', f'Face/SKM_{name}_FaceMesh_DNA'):
            if not (source_folder / f'{asset}.uasset').is_file():
                raise SystemExit(f'Incomplete roster in {source_folder}. Missing {asset}. See workshop/README.md.')
        if name in missing:
            shutil.copytree(source_folder, folder)


def build_editor(engine, module_only=False, low_power=False, jobs=None):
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
    if module_only:
        for fighter, name in zip(fighters, roster):
            rig = runtime / f'{fighter}.rig'
            if not rig.is_file() or rig.read_bytes() != (source / f'{name}.rig').read_bytes():
                raise SystemExit(f'Missing or stale {fighter} rig. Run ./combate build editor first.')
        prepare_simulation()
    else:
        prepare()
        stage_roster(editor)
    command = [*builder, 'FightClubEditor', target, 'Development', f'-Project={descriptor}', '-WaitMutex']
    if not windows:
        env_low = os.environ.get('COMBATE_LOW_POWER', '').lower() in ('1', 'true', 'yes')
        quiet = low_power or env_low
        if jobs is None:
            env_jobs = os.environ.get('COMBATE_BUILD_JOBS')
            if env_jobs and env_jobs.isdigit() and int(env_jobs) > 0:
                jobs = int(env_jobs)
            elif quiet:
                jobs = 2
            else:
                jobs = min(8, max(4, (os.cpu_count() or 4) // 2))
        command = [*(['nice', '-n', '15'] if quiet else []), *command, f'-MaxParallelActions={jobs}']
    subprocess.run(command, check=True)
    if module_only:
        return editor
    wardrobe(commandlet)
    look = project / 'Content/Arena'
    outputs = [look / f'M_{name}.uasset' for name in arena_materials]
    outputs.extend(look / f'T_{name}.uasset' for name in arena_textures)
    if not needs_update(outputs, [project / 'materials.py', *(generated / f'T_{name}.tga' for name in arena_textures)]):
        return editor
    generate(commandlet, 'materials.py')
    for name in arena_materials:
        if not (project / 'Content/Arena' / f'M_{name}.uasset').is_file():
            raise SystemExit(f'Unreal did not generate M_{name}. Check Saved/Logs/FightClub.log.')
    return editor


def measure(editor):
    command = [editor, descriptor, '-game', '-FightMeasure', '-nullrhi', '-benchmark', '-fps=60', '-seconds=0.2',
               '-unattended', '-nop4', '-nosound', '-nosplash', '-notraceserver', '-NoAnalytics', '-NoSendUnattendedBugReports',
               '-ini:EditorPerProjectUserSettings:[/Script/ModelContextProtocol.ModelContextProtocolSettings]:bAutoStartServer=False',
               '-stdout', '-FullStdOutLogOutput']
    with tempfile.TemporaryFile(mode='w+', encoding='utf-8', errors='replace') as trace:
        result = subprocess.run([*command, *local_options()], cwd=project, stdout=trace, stderr=subprocess.STDOUT)
        trace.seek(0)
        log = trace.read()
    samples = [line.split('FightContact ', 1)[1] for line in log.splitlines() if 'FightContact ' in line]
    if result.returncode or not samples or f'FightContactCount {len(samples)}\n' not in log:
        print(log[-2400:], file=sys.stderr)
        raise SystemExit('Incomplete contact measurements. Check the Unreal log.')
    header = ('drill,fighter,slot,tick,source,action,source_part,source_mm,target_part,target_mm,points_mm')
    rows = list(csv.DictReader([header, *samples]))
    for row in rows:
        if (None in row or not all(row.values()) or
                any(not 0 <= float(row[field]) < math.inf for field in ('source_mm', 'target_mm', 'points_mm'))):
            raise SystemExit(f'Invalid contact measurement {row}')
    output = project.parent / '.build/combat/contacts.csv'
    output.parent.mkdir(parents=True, exist_ok=True)
    output.write_text('\n'.join([header, *samples]) + '\n')
    print(f'Measured {len(samples)} contact markers against posed MetaHumans. See {output}')
    for side in ('source', 'target'):
        peak = max(rows, key=lambda row: float(row[side + '_mm']))
        print(f"Largest {side} offset  {peak[side + '_mm']} mm to {peak[side + '_part']}  "
              f"{peak['drill']} fighter {peak['fighter']} in P{peak['slot']}, tick {peak['tick']}, "
              f"P{peak['source']} {peak['action']}")


def launch():
    parser = argparse.ArgumentParser(description='Prepare, build and launch Combate on Windows or macOS.')
    parser.add_argument('--engine', default=os.environ.get('UE_ROOT'))
    study = parser.add_mutually_exclusive_group()
    study.add_argument('--study', type=int, choices=range(1, 13), help='Open a Move Study in standalone play')
    study.add_argument('--drill', help='Play a movement drill or a named exchange from combat/queue.json')
    parser.add_argument('--mirror', action='store_true', help='Use matching fighters in both slots')
    parser.add_argument('--loop', action='store_true', help='Repeat the drill until a player takes over')
    parser.add_argument('--fighter', choices=('grappler', 'striker'), help='Attacker in the drill or study')
    parser.add_argument('--slot', type=int, choices=(1, 2), help='Attacker slot for a drill')
    parser.add_argument('--orbit', type=int, choices=range(-180, 181), metavar='DEGREES', help='Initial camera angle')
    parser.add_argument('--stop', action='store_true', help='Pause at the first impact')
    parser.add_argument('--harbor', action='store_true', help='Use the original harbor instead of the dojo')
    parser.add_argument('--capture', action='store_true', help='Save a screenshot on impact')
    parser.add_argument('--low-power', action='store_true', help='Throttle Mac compile to 2 low-priority jobs')
    parser.add_argument('--jobs', type=int, help='Override parallel C++ compile actions (default: up to 8)')
    mode = parser.add_mutually_exclusive_group()
    mode.add_argument('--prepare', action='store_true', help='Stage data without requiring Unreal Editor')
    mode.add_argument('--build-only', action='store_true', help='Build and fit the roster without opening a window')
    mode.add_argument('--module-only', action='store_true', help='Recompile gameplay with the existing Unreal assets')
    mode.add_argument('--play', action='store_true', help='Start in a standalone game window instead of the editor')
    mode.add_argument('--measure', action='store_true', help='Measure contact markers against both posed MetaHumans')
    args = parser.parse_args()
    if args.drill is not None:
        header = project / 'Source/FightClub/Private/CombatDrill.h'
        names = sorted(re.findall(r'^\s*(?:\{|interruptedJab\()"([\w-]+)",', header.read_text(), re.M))
        if args.drill not in names:
            parser.error('Unknown drill. Choose from ' + ', '.join(names))
    if args.slot and not args.drill:
        parser.error('--slot requires --drill')
    if (args.loop or args.mirror) and not args.drill:
        parser.error('--loop and --mirror require --drill')
    rehearsal = args.study or args.drill
    if (args.stop or args.capture or args.fighter or args.orbit is not None) and not rehearsal:
        parser.error('Playback options require --study or --drill')
    if (args.prepare or args.build_only or args.module_only or args.measure) and rehearsal:
        parser.error('Preparation, building and measurement cannot start interactive playback')
    if args.prepare:
        prepare()
        return
    editor = build_editor(engine_root(args.engine) / 'Engine', args.module_only, low_power=args.low_power, jobs=args.jobs)
    if args.build_only or args.module_only:
        return
    if args.measure:
        measure(editor)
        return
    options = ['-game', '-windowed', '-ResX=1440', '-ResY=810'] if args.play or rehearsal else []
    if args.harbor:
        options.append('-FightHarbor')
    if args.study:
        options.append(f'-FightStudy={args.study}')
    if args.drill:
        options.append(f'-FightDrill={args.drill}')
        if args.loop:
            options.append('-FightLoop')
        if args.mirror:
            options.append('-FightMirror')
    if args.fighter == 'striker':
        options.append('-FightSwap')
    if args.slot == 2:
        options.append('-FightP2')
    if args.orbit is not None:
        options.append(f'-FightOrbit={args.orbit}')
    if args.stop or args.capture:
        options.append('-FightStop')
    if args.capture:
        options.append('-FightCapture')
    subprocess.Popen([editor, descriptor, *options, *local_options()], cwd=project, start_new_session=True)


if __name__ == '__main__':
    launch()
