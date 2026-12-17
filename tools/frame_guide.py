import argparse
import hashlib
import json
from pathlib import Path
import re
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]
GUIDE = ROOT / 'docs'
RECORDINGS = ROOT / 'tools/recordings.json'
SLUG = re.compile(r'[a-z0-9]+(?:-[a-z0-9]+)*')


def recording_hash(take, video):
    return hashlib.sha256((' '.join(take) + '\n').encode() + video).hexdigest()


def read_file(name):
    path = GUIDE / name
    if path.resolve() != path or not path.is_file():
        raise ValueError(f'Missing or linked guide file: {name}')
    return path.read_bytes()


def check(generator, update):
    measured = subprocess.check_output([generator], cwd=ROOT)
    data = json.loads(measured.decode().removeprefix('window.FRAME_DATA=').removesuffix(';\n'))
    listing = subprocess.check_output([generator, '--clips'], cwd=ROOT, text=True)
    takes = {}
    for line in listing.splitlines():
        take = line.split()
        if len(take) < 4 or take[0] in takes:
            raise ValueError(f'Invalid or duplicate replay: {line[:40]}')
        takes[take[0]] = take
    recordings = json.loads(RECORDINGS.read_text())
    controls = {control['token'] for control in data['controls']}
    digest = hashlib.sha256(measured)
    media = set()
    seen = set()
    stale = []
    for fighter in data['fighters']:
        for group in fighter['groups']:
            for move in group['moves']:
                name = f"{fighter['id']}-{move['slug']}"
                if not SLUG.fullmatch(name) or name in seen or name not in takes:
                    raise ValueError(f'Invalid, duplicate or unrecorded move: {name}')
                seen.add(name)
                if not move['timings'] or any(not row['value'] for row in move['timings']):
                    raise ValueError(f'Missing frame data: {name}')
                if any(not chord or not controls.issuperset(chord) for chord in move['input']):
                    raise ValueError(f'Unknown input: {name}')
                for field, ext in [('image', 'webp'), ('clip', 'mp4')]:
                    path = f'moves/{name}.{ext}'
                    if move[field] != path:
                        raise ValueError(f'Expected {path} for {name}')
                    media.add(path)
                poster, video = read_file(move['image']), read_file(move['clip'])
                digest.update(poster)
                digest.update(video)
                if poster[:4] != b'RIFF' or poster[8:12] != b'WEBP' or video[4:8] != b'ftyp':
                    raise ValueError(f'Invalid WebP or MP4: {name}')
                if recordings.get(name) != recording_hash(takes[name], video):
                    stale.append(name)
    if not seen or seen != takes.keys():
        raise ValueError(f'Cards and replays disagree: {sorted(seen ^ takes.keys())}')
    if stale:
        raise ValueError('Refresh these clips from the current replays: ' + ' '.join(stale))
    if recordings.keys() != seen:
        raise ValueError(f'Unexpected recording entries: {sorted(recordings.keys() - seen)}')
    actual = {p.relative_to(GUIDE).as_posix() for p in GUIDE.rglob('*') if not p.is_dir() or p.is_symlink()}
    extra = actual - media - {'data.js', 'index.html', '.nojekyll', '.DS_Store', 'moves/.DS_Store'}
    if extra:
        raise ValueError(f'Unexpected files in the public guide: {sorted(extra)}')
    if read_file('.nojekyll'):
        raise ValueError('Expected an empty docs/.nojekyll file')
    version = digest.hexdigest()[:12].encode()
    page, count = re.subn(rb'src="data\.js(?:\?v=[a-f0-9]{12})?"', b'src="data.js?v=' + version + b'"',
                          read_file('index.html'))
    if count != 1:
        raise ValueError('Expected a single data.js script in the guide')
    for name, expected in [('data.js', measured), ('index.html', page)]:
        path = GUIDE / name
        if path.is_file() and read_file(name) == expected:
            continue
        if not update or path.is_symlink():
            raise ValueError(f'Outdated docs/{name}. Run make frame-data and review the changes.')
        with tempfile.NamedTemporaryFile(dir=GUIDE, delete=False) as stream:
            stream.write(expected)
        output = Path(stream.name)
        output.chmod(0o644)
        output.replace(path)
        print(f'Updated docs/{name}')
    print(f'{len(seen)} measured cards with matching replays and clips. All stills present.')


def main():
    parser = argparse.ArgumentParser(description='Check the Combate frame guide against the current game.')
    parser.add_argument('generator', type=Path)
    parser.add_argument('--update', action='store_true', help='Refresh the published files after validation.')
    args = parser.parse_args()
    check(args.generator.resolve(), args.update)


if __name__ == '__main__':
    try:
        main()
    except (OSError, ValueError, KeyError, subprocess.CalledProcessError) as error:
        raise SystemExit(f'frame guide: {error}')
