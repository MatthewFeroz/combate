"""Exercise the packaged game's latest-save selection in a disposable library."""
import argparse
import hashlib
import json
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile
from build import IDENTITY

ROOT = Path(__file__).resolve().parents[2]
sys.path.insert(0, str(ROOT / 'combat'))
import fit
from instances import packaged_game


def digest(path):
    return hashlib.sha256(path.read_bytes()).hexdigest()


def reopen(app, user, expected, run):
    output = user / f'frames-{run}'
    output.mkdir()
    tick = fit.duration(expected)
    command = fit.invocation(argparse.Namespace(app=app, editor=False))
    command += ['-NoSound', '-RenderOffscreen', '-unattended', '-nop4', '-windowed',
                '-ResX=960', '-ResY=540', f'-UserDir={user}/', '-IsolatedCaptures',
                '-ReviewCapture', f'-FightFrames={output}', f'-FirstTick={tick}']
    subprocess.run(command, cwd=ROOT / 'unreal', check=True, timeout=120, stdout=subprocess.DEVNULL)
    # Leave the last tick to the loaded exchange so an incorrect selection fails.
    duration = (output / 'take.txt').read_text(encoding='utf-8-sig').split()
    if duration != [str(tick), str(tick)]:
        raise ValueError(f'Expected only the last tick of {expected.name}, received {duration}')
    still = output / f'{tick:04}.png'
    if not still.read_bytes().startswith(b'\x89PNG\r\n\x1a\n'):
        raise ValueError(f'No rendered frame for {expected.name}')
    return dict(run=run, expected=expected.name, last_tick=tick, capture_sha256=digest(expected),
                last_frame_sha256=digest(still))


def check(app, first, latest, evidence=None):
    if fit.duration(first) >= fit.duration(latest):
        raise ValueError('Supply two distinct recordings, shorter first')
    binary, sandbox = packaged_game(app)
    tmp = sandbox / 'tmp'
    if not binary.is_file() or not tmp.is_dir() or sandbox.parent.name != IDENTITY:
        raise ValueError('Use an extracted Combate Playtest app after the first fitted check')
    if evidence is not None:
        evidence.mkdir(parents=True)
    with tempfile.TemporaryDirectory(prefix='combate-restart-', dir=tmp) as temp:
        user = Path(temp)
        library = user / 'Saved/Captures'
        library.mkdir(parents=True)
        older = library / '2026-01-01_10-01-01-000_first.cmb'
        newer = library / '2026-01-01_10-01-02-000_latest.cmb'
        broken = library / '2026-01-01_10-01-03-000_truncated.cmb'
        partial = library / '2026-01-01_10-01-04-000_writing.cmb.partial'
        shutil.copyfile(first, older)
        result = [reopen(app, user, first, 'initial')]
        shutil.copyfile(latest, newer)
        result.append(reopen(app, user, latest, 'latest'))
        broken.write_bytes(first.read_bytes()[:12])
        shutil.copyfile(first, partial)
        before = {p.name: digest(p) for p in library.iterdir()}
        result.append(reopen(app, user, latest, 'skip-incomplete'))
        if (before != {p.name: digest(p) for p in library.iterdir()}
                or digest(older) != digest(first) or digest(newer) != digest(latest)):
            raise ValueError('A library file changed during playback')
        if evidence is not None:
            for step in result:
                png = user / f"frames-{step['run']}" / f"{step['last_tick']:04}.png"
                with (evidence / f"{step['run']}.png").open('xb') as out:
                    out.write(png.read_bytes())
            with (evidence / 'report.json').open('x') as out:
                json.dump(result, out, indent=2)
        return result


if __name__ == '__main__':
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument('--app', type=Path, required=True)
    cli.add_argument('--evidence', type=Path, help='Save the three rendered frames and a report in a new folder')
    cli.add_argument('first', type=Path)
    cli.add_argument('latest', type=Path)
    args = cli.parse_args()
    try:
        print(json.dumps(check(args.app, args.first, args.latest, args.evidence), indent=2))
    except (ValueError, OSError, subprocess.SubprocessError) as error:
        cli.error(str(error))
