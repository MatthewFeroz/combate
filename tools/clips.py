import argparse
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import tempfile

from PIL import Image

from frame_guide import RECORDINGS, recording_hash

root = Path(__file__).resolve().parent.parent
sys.path.insert(0, str(root / 'unreal'))
import launch

moves = root / 'frame-data/moves'


def reports(text):
    return [(int(tick), int(result), float(damage))
            for tick, result, damage in (item.split(':') for item in text.split(',') if item)]


def poster(folder, name, hold, events):
    action = name.split('-', 1)[1]
    impact = events[-1][0] if events else 1
    pose = {'clinch': 27, 'grab-break': 16, 'pin': 79, 'pin-escape': 53,
            'stand-up': 99, 'ground-roll': 70, 'breakfall': 42}.get(action, impact)
    if action in ('inside-trip', 'sasae', 'clinch-foot-sweep', 'foot-sweep', 'shoulder-throw'):
        pose -= 7
    with Image.open(folder / f'{pose+hold:04d}.png') as still:
        image = still.convert('RGB').resize((768, 432), Image.Resampling.LANCZOS)
        image.save(moves / f'{name}.webp', quality=90)


def record():
    parser = argparse.ArgumentParser(description='Record a clip of every frame guide move in the Unreal build.')
    parser.add_argument('--engine', default=os.environ.get('UE_ROOT'))
    parser.add_argument('--module-only', action='store_true', help='Reuse the prepared Unreal roster and arena assets.')
    parser.add_argument('only', nargs='*', help='Clip names such as 1-jab. Default is every move.')
    args = parser.parse_args()
    encoder = shutil.which('ffmpeg')
    if not encoder:
        raise SystemExit('ffmpeg not found. Install it to encode the clips.')
    subprocess.run(['make', '.build/frame_data'], cwd=root, check=True)
    listing = subprocess.run([root / '.build/frame_data', '--clips'], cwd=root, check=True,
                             capture_output=True, text=True).stdout.splitlines()
    takes = [line.split() for line in listing]
    names = [take[0] for take in takes]
    recordings = {name: digest for name, digest in json.loads(RECORDINGS.read_text()).items() if name in names}
    unknown = sorted(set(args.only) - set(names))
    if unknown:
        raise SystemExit(f'Unknown clips: {" ".join(unknown)}. Choose from: {" ".join(names)}')
    if args.only:
        takes = [take for take in takes if take[0] in args.only]
    editor = launch.build_editor(launch.engine_root(args.engine) / 'Engine', module_only=args.module_only)
    with tempfile.TemporaryDirectory() as scratch:
        script = Path(scratch) / 'clips.txt'
        frames = Path(scratch) / 'frames'
        script.write_text(''.join(' '.join(take) + '\n' for take in takes))
        subprocess.run([editor, launch.descriptor, '-game', '-RenderOffscreen', '-windowed', '-ResX=1536', '-ResY=864',
                        '-NoSound', '-unattended', '-nosplash', '-nop4', '-NoAnalytics', '-NoSendUnattendedBugReports',
                        f'-FightClips={script}', f'-FightFrames={frames}'], cwd=launch.project, check=True)
        moves.mkdir(parents=True, exist_ok=True)
        for name, _, _, keys, *expected in takes:
            folder = frames / name
            summary = folder / 'take.txt'
            if not summary.is_file():
                raise SystemExit(f'Unreal did not finish {name}. Check Saved/Logs/FightClub.log.')
            count, *seen = summary.read_text().split()
            saved = len(list(folder.glob('*.png')))
            if int(count) <= len(keys) // 8 or saved != int(count):
                raise SystemExit(f'{name}: {saved} frames saved, {count} recorded for {len(keys) // 8} ticks.')
            wanted, shown = reports(''.join(expected)), reports(''.join(seen))
            if len(wanted) != len(shown) or any(
                    a[:2] != b[:2] or abs(a[2] - b[2]) > .051 for a, b in zip(wanted, shown)):
                raise SystemExit(f'{name}: Unreal played {shown}, the frame data measured {wanted}.')
            poster(folder, name, saved - len(keys) // 8, wanted)
            subprocess.run([encoder, '-y', '-loglevel', 'error', '-framerate', '60', '-i', folder / '%04d.png',
                            '-vf', 'scale=768:432:flags=lanczos:out_color_matrix=bt709:out_range=tv,format=yuv420p',
                            '-c:v', 'libx264', '-preset', 'veryslow', '-crf', '23', '-colorspace', 'bt709',
                            '-color_primaries', 'bt709', '-color_trc', 'bt709', '-color_range', 'tv',
                            '-movflags', '+faststart', '-map_metadata', '-1', '-fflags', '+bitexact', '-an',
                            moves / f'{name}.mp4'], check=True)
            print(f'{name}.mp4 {saved} frames', flush=True)
        for take in takes:
            recordings[take[0]] = recording_hash(take, (moves / f'{take[0]}.mp4').read_bytes())
        RECORDINGS.write_text(json.dumps(recordings, indent=2, sort_keys=True) + '\n')


if __name__ == '__main__':
    record()
