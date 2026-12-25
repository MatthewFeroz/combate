import argparse
from concurrent.futures import ThreadPoolExecutor
import hashlib
import json
from pathlib import Path
import re
import subprocess
import tempfile

ROOT = Path(__file__).resolve().parents[1]
GUIDE = ROOT / 'frame-data'
RECORDINGS = GUIDE / 'recordings.json'
GAME = 'https://github.com/MatthewFeroz/fight-club.git'
PAGES = 'https://github.com/MatthewFeroz/fight-club-frame-data.git'
SLUG = re.compile(r'[a-z0-9]+(?:-[a-z0-9]+)*')


def recording_hash(take, video):
    return hashlib.sha256((' '.join(take) + '\n').encode() + video).hexdigest()


def read_file(name):
    path = GUIDE / name
    if path.resolve() != path or not path.is_file():
        raise ValueError(f'Missing or linked guide file: {name}')
    return path.read_bytes()


def check(generator):
    with ThreadPoolExecutor() as pool:
        measured, listing = pool.map(lambda options: subprocess.check_output([generator, *options], cwd=ROOT),
                                     ([], ['--clips']))
    if measured != read_file('data.js'):
        raise ValueError('The guide differs from the simulation. Run make frame-data and review the changes.')
    data = json.loads(measured.decode().removeprefix('window.FRAME_DATA=').removesuffix(';\n'))
    takes = {}
    for line in listing.decode().splitlines():
        take = line.split()
        if len(take) < 4 or take[0] in takes:
            raise ValueError(f'Invalid or duplicate replay: {line[:40]}')
        takes[take[0]] = take
    recordings = json.loads(read_file('recordings.json'))
    controls = {control['token'] for control in data['controls']}
    files = {path: read_file(path) for path in ('index.html', 'lab.css', 'lab.js', 'Jost.ttf', 'Jost-OFL.txt')}
    files['data.js'] = measured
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
                    files[path] = read_file(path)
                poster, video = files[move['image']], files[move['clip']]
                if poster[:4] != b'RIFF' or poster[8:12] != b'WEBP' or video[4:8] != b'ftyp':
                    raise ValueError(f'Invalid WebP or MP4: {name}')
                if recordings.get(name) != recording_hash(takes[name], video):
                    stale.append(name)
    if not seen or seen != takes.keys():
        raise ValueError(f'Cards and replays disagree: {sorted(seen ^ takes.keys())}')
    if stale:
        raise ValueError('Refresh these clips from the current replays: ' + ' '.join(stale))
    print(f'{len(seen)} measured cards with matching replays and clips. All stills present.')
    return files


def export(files, folder):
    folder.mkdir(exist_ok=True)
    (folder / 'moves').mkdir()
    (folder / '.nojekyll').touch()
    page, data = files['index.html'], files['data.js']
    for path in ('Jost.ttf', 'Jost-OFL.txt'):
        (folder / path).write_bytes(files[path])
    font_version = hashlib.sha256(files['Jost.ttf']).hexdigest()[:12].encode()
    css = files['lab.css'].replace(b'"Jost.ttf"', b'"Jost.ttf?v=' + font_version + b'"')
    for path in ('lab.css', 'lab.js'):
        content = css if path == 'lab.css' else files[path]
        (folder / path).write_bytes(content)
        version = hashlib.sha256(content).hexdigest()[:12].encode()
        page = page.replace(b'"' + path.encode() + b'"', b'"' + path.encode() + b'?v=' + version + b'"')
    for path, content in files.items():
        if path.startswith('moves/'):
            (folder / path).write_bytes(content)
            url = path.encode()
            data = data.replace(url, url + b'?v=' + hashlib.sha256(content).hexdigest()[:12].encode())
    version = hashlib.sha256(data).hexdigest()[:12].encode()
    (folder / 'data.js').write_bytes(data)
    (folder / 'index.html').write_bytes(page.replace(b'src="data.js"', b'src="data.js?v=' + version + b'"'))


def publish(files):
    head = subprocess.check_output(['git', 'rev-parse', 'HEAD'], cwd=ROOT, text=True).strip()
    refs = subprocess.check_output(['git', 'ls-remote', '--heads', GAME, 'main', 'fight-club/metahuman-playable'],
                                   cwd=ROOT, text=True)
    if head not in {line.split()[0] for line in refs.splitlines()}:
        raise ValueError('Publish from the current merged playable branch or main.')
    paths = [f'frame-data/{name}' for name in files]
    subprocess.check_output(['git', 'ls-files', '--error-unmatch', '--', *paths], cwd=ROOT)
    if subprocess.check_output(['git', 'diff', '--name-only', 'HEAD', '--', *paths], cwd=ROOT):
        raise ValueError('The public files must match the merged version.')
    with tempfile.TemporaryDirectory() as scratch:
        folder = Path(scratch) / 'site'
        subprocess.run(['git', 'clone', '--depth=1', '--branch=main', '--no-checkout', PAGES, folder], check=True)

        def git(*args):
            return subprocess.check_output(['git', *args], cwd=folder, text=True).strip()

        for path in git('ls-tree', '-r', '--name-only', 'HEAD').splitlines():
            if path not in files and path != '.nojekyll' and not re.fullmatch(r'moves/[0-9]+-[a-z0-9-]+\.(mp4|webp)', path):
                raise ValueError(f'Unexpected file in the public repository: {path}')
        export(files, folder)
        git('add', '--force', '--', '.nojekyll', *files)
        if not git('diff', '--cached', '--name-only'):
            print('The public guide is already current.')
            return
        account = json.loads(subprocess.check_output(['gh', 'api', '--hostname', 'github.com', 'user'], cwd=folder))
        email = f"{account['id']}+{account['login']}@users.noreply.github.com"
        git('-c', f'user.email={email}', 'commit', '-m', 'Update Combate frame data and move clips')
        git('push', 'origin', 'HEAD:refs/heads/main')


def main():
    parser = argparse.ArgumentParser(description='Check the frame guide against the current game.')
    parser.add_argument('generator', type=Path)
    action = parser.add_mutually_exclusive_group()
    action.add_argument('--export', type=Path, help='Write a new standalone Pages directory.')
    action.add_argument('--publish', action='store_true', help='Publish only the verified guide to GitHub Pages.')
    args = parser.parse_args()
    files = check(args.generator.resolve())
    if args.export:
        if args.export.exists():
            raise ValueError(f'Choose a new export folder: {args.export}')
        export(files, args.export)
    if args.publish:
        publish(files)


if __name__ == '__main__':
    try:
        main()
    except (OSError, ValueError, KeyError, subprocess.CalledProcessError) as error:
        raise SystemExit(f'frame guide: {error}')
