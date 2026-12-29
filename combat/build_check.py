"""Decide whether a change is ready for a low-priority Mac gameplay check."""

import argparse
import itertools
import json
import os
from pathlib import Path

import batch
import doctor
import scenarios


def workload():
    if not doctor.MAC:
        return ['Mac playback needs macOS']
    reasons = []
    state = doctor.probe(['osascript', '-l', 'JavaScript', '-e',
                          'ObjC.import("Foundation"); $.NSProcessInfo.processInfo.thermalState'])
    if not state or state.strip() != '0':
        reasons.append('Thermal state is above nominal or unavailable')
    pressure = doctor.probe(['sysctl', '-n', 'kern.memorystatus_vm_pressure_level'])
    if not pressure or pressure.strip() != '1':
        reasons.append('Memory pressure is above normal or unavailable')
    if os.getloadavg()[0] >= .6 * (os.cpu_count() or 1):
        reasons.append('One-minute load is at least 60% of logical CPU count')
    processes = doctor.probe(['ps', '-A', '-o', 'pid=,comm='])
    if not processes:
        reasons.append('Could not check active games or builds')
    else:
        busy = {*doctor.GAME_EXECUTABLES, 'UnrealEditor', 'UnrealEditor-Cmd', 'UnrealBuildTool', 'ShaderCompileWorker',
                'AutomationTool', 'xcodebuild'}
        running, hosts = set(), []
        for line in processes.splitlines():
            fields = line.split(None, 1)
            if len(fields) != 2 or not fields[0].isdigit():
                continue
            name = Path(fields[1].strip()).name
            if name in busy:
                running.add(name)
            elif name == 'dotnet':
                hosts.append(fields[0])
        if hosts:
            jobs = doctor.probe(['ps', '-ww', '-p', ','.join(hosts), '-o', 'command='])
            if not jobs:
                reasons.append('Could not check hosted Unreal builds')
            else:
                for tool in ('UnrealBuildTool', 'AutomationTool'):
                    if tool + '.dll' in jobs:
                        running.add(tool)
        if running:
            reasons.append('Running on this Mac — ' + ', '.join(sorted(running)))
    return reasons


def evidence(folder, fix):
    plan, run = batch.read_plan(folder)
    covered = set()
    players = (0, 1)
    for trial in plan['trials']:
        result = batch.check(folder / f"part-{trial['part']}", trial, run)
        if not result['platform'].startswith('Linux-'):
            raise ValueError(f"Missing Linux replay for {trial['key']}")
        if result['summary']['errors']:
            raise ValueError(f"Failed expectation for {trial['key']}")
        if trial['name'] == fix:
            players = scenarios.players(trial.get('scenario', {}))
            if trial.get('drill', {}).get('family', '').endswith('-grappler'):
                players = (0,)
            if 'scenario' in trial and not trial['scenario'].get('expect'):
                raise ValueError(f'{fix} has no expected outcome. Add one before using it to justify a build.')
            covered.add((trial['player'], trial['rival'], trial['slot']))
    if covered != set(itertools.product(players, (0, 1), (0, 1))):
        raise ValueError(f'Run {fix} with --mirrors for every eligible fighter and both slots')
    if batch.signature() != plan['source']:
        raise ValueError('Simulation changed during the check')
    return len(plan['trials'])


def recommend(installed, folder, fix):
    current = installed / 'studio-sources.sha256'
    data = doctor.sources(current)
    if data['missing'] or not data['checked'] or data['status'].startswith('unknown'):
        return 'review', ['Check the installed source manifest and missing files with ./combate doctor']
    changed = data['changed'] + data['unlisted']
    if not doctor.game_binary(installed).is_file():
        return 'review', ['No playable executable found']
    if not changed:
        return 'reuse', ['All listed inputs match the installed game']
    if not fix:
        return 'batch', ['Group tuning edits until a reproducible case needs new game code']
    if not folder:
        return 'test', [f'Run Linux replays for {fix} first']
    try:
        count = evidence(folder, fix)
    except (ValueError, OSError, KeyError, TypeError, AttributeError) as error:
        return 'test', [str(error)]
    reasons = workload()
    if reasons:
        return 'wait', reasons
    return 'build', [f'{len(changed)} changed game inputs', f'{count} Linux replays passed',
                     f'{fix} covered eligible fighters, both slots and mirrors', 'Mac thermal state nominal']


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--installed', type=Path, default=doctor.ROOT / 'dist/Current',
                        help='Installed build folder containing the source manifest and app')
    parser.add_argument('--run', type=Path, help='Verified Boat test directory for this source')
    parser.add_argument('--fix', help='Reproduced drill or pack name that needs a fresh game executable')
    parser.add_argument('--json', action='store_true')
    args = parser.parse_args()
    action, reasons = recommend(args.installed, args.run, args.fix)
    if args.json:
        print(json.dumps(dict(action=action, reasons=reasons)))
    else:
        print(action.upper(), *reasons, sep='\n  ')
    return 0 if action in ('build', 'reuse') else 1
