import argparse
from concurrent.futures import ThreadPoolExecutor
from datetime import datetime
import fcntl
import gzip
import hashlib
import os
from pathlib import Path
import plistlib
import re
import shutil

root = Path(__file__).resolve().parents[1]
parser = argparse.ArgumentParser(description='Publish a released game to a private folder so other Macs can play it.')
parser.add_argument('url', nargs='?', help='address other Macs use to reach the folder, by default the last one used')
parser.add_argument('--folder', type=Path, default=Path.home() / 'Previews/combate')
mode = parser.add_mutually_exclusive_group()
mode.add_argument('--list', action='store_true', help='show the kept versions')
mode.add_argument('--rollback', metavar='VERSION', help='make a kept version the live one again')
args = parser.parse_args()
files, builds = args.folder / 'files', args.folder / 'builds'
live = args.folder / 'manifest'
kept = 3
block = 1 << 16


def place(name, data):
    partial = args.folder / f'{name}.partial'
    partial.write_bytes(data)
    partial.replace(args.folder / name)


def digest(path):
    with path.open('rb') as source:
        return hashlib.file_digest(source, 'sha256').hexdigest()


def entries():
    path = args.folder / 'versions'
    return [line.split() for line in path.read_text().splitlines()] if path.is_file() else []


def packed(build):
    return {files / f'{line.split()[0]}.gz' for line in build.read_text().splitlines()}


def describe(path):
    return digest(path), '755' if os.access(path, os.X_OK) else '644', path


def pack(item):
    name, path = item
    target = files / f'{name}.gz'
    if not target.exists():
        partial = target.with_suffix('.partial')
        with path.open('rb') as source, gzip.open(partial, 'wb', compresslevel=4) as stream:
            shutil.copyfileobj(source, stream, 1 << 20)
        partial.replace(target)


def blocks(stream):
    return enumerate(hashlib.sha256(data).digest() for data in iter(lambda: stream.read(block), b''))


def patch(item):
    target, (old, path) = item
    if target.exists():
        return
    known, fresh, steps = {}, [], []
    with gzip.open(files / f'{old}.gz') as stream:
        for index, name in blocks(stream):
            known.setdefault(name, index)
    with path.open('rb') as source:
        for index, name in blocks(source):
            origin, start = ('old', known[name]) if name in known else ('new', len(fresh))
            if origin == 'new':
                fresh.append(index)
            if steps and steps[-1][0] == origin and steps[-1][1] + steps[-1][2] == start:
                steps[-1][2] += 1
            else:
                steps.append([origin, start, 1])
        if len(fresh) * block > path.stat().st_size / 2:
            return
        partial = target.with_suffix('.partial')
        with gzip.open(partial, 'wb', compresslevel=4) as stream:
            stream.write((' '.join(str(value) for step in steps for value in step) + '\n').encode())
            for index in fresh:
                source.seek(index * block)
                stream.write(source.read(block))
    partial.replace(target)


def show():
    current = digest(live) if live.is_file() else None
    for version, commit, published, name in entries():
        print(f"{version:14} {commit[:7]:8} {published.replace('T', ' ')}{'  live' if name == current else ''}")


def rollback(version):
    build = builds / version
    if version not in {entry[0] for entry in entries()} or not build.is_file():
        raise SystemExit(f'{version} is not kept.')
    if not all(path.is_file() for path in packed(build)):
        raise SystemExit(f'{version} is missing files. Nothing changed.')
    place('manifest', build.read_bytes())
    print(f'{version} is live again.')


def publish():
    current = root / 'dist/Current'
    app = current / 'Combate.app'
    if not app.exists():
        app = current / 'FightClub.app'
    app = app.resolve(strict=True)
    info = plistlib.loads((app / 'Contents/Info.plist').read_bytes())
    if 'CombateBuild' not in info or info.get('CombateCandidate'):
        raise SystemExit('dist/Current is not a release. Use ./combate release.')
    url = args.url
    if not url:
        script = args.folder / 'play'
        found = re.search(r"^url='(.+)'$", script.read_text(), re.M) if script.is_file() else None
        if not found:
            raise SystemExit('Pass the address other Macs use to reach the folder.')
        url = found[1]
    url = url.rstrip('/')
    version = info['CFBundleShortVersionString']
    history = [entry for entry in entries() if entry[0] != version]
    if live.is_file() and digest(live) not in {entry[3] for entry in entries()}:
        made = datetime.fromtimestamp(live.stat().st_mtime)
        earlier = f'{made:%Y.%m.%d}.0'
        place(f'builds/{earlier}', live.read_bytes())
        history.append([earlier, 'unknown', f'{made:%Y-%m-%dT%H:%M}', digest(live)])
    with ThreadPoolExecutor() as pool:
        described = list(pool.map(describe, sorted(p for p in app.rglob('*') if p.is_file())))
        list(pool.map(pack, {name: path for name, _, path in described}.items()))
    manifest = ''.join(f'{name} {access} {path.relative_to(app)}\n' for name, access, path in described).encode()
    place(f'builds/{version}', manifest)
    history.append([version, info['CombateCommit'], f'{datetime.now():%Y-%m-%dT%H:%M}', hashlib.sha256(manifest).hexdigest()])
    history = sorted(history, key=lambda entry: entry[2], reverse=True)[:kept]
    names, patches = {path: name for name, _, path in described}, {}
    for entry in history:
        for line in (builds / entry[0]).read_text().splitlines():
            old, _, where = line.split(' ', 2)
            path = app / where
            new = names.get(path, old)
            if path.suffix == '.ucas' and new != old and (files / f'{old}.gz').is_file():
                patches[files / f'{old}-{new}.gz'] = old, path
    with ThreadPoolExecutor() as pool:
        list(pool.map(patch, patches.items()))
    for script, name in (('get.zsh', 'get'), ('play.zsh', 'play')):
        place(name, (root / 'unreal/share' / script).read_text().replace('@URL@', url).encode())
    place('AppIcon.icns', (app / 'Contents/Resources/AppIcon.icns').read_bytes())
    place('Info.plist', plistlib.dumps(dict(
        CFBundleName='Combate', CFBundlePackageType='APPL', CFBundleVersion='1', CFBundleExecutable='Combate',
        CFBundleIconFile='AppIcon.icns', LSUIElement=True, CFBundleIdentifier='com.matthewferoz.combate.remote')))
    place('sizes', ''.join(f'{path.stem} {path.stat().st_size}\n' for path in sorted(files.glob('*.gz'))).encode())
    place('versions', ''.join(' '.join(entry) + '\n' for entry in history).encode())
    place('manifest', manifest)
    versions = {entry[0] for entry in history}
    for build in builds.iterdir():
        if build.name not in versions:
            build.unlink()
    needed = set(patches).union(*(packed(builds / name) for name in versions))
    for old in files.iterdir():
        if old not in needed:
            old.unlink()
    print(f'{version} is live. {sum(f.stat().st_size for f in files.iterdir()) / 1e6:.0f} MB for {len(history)} kept versions. '
          f'On another Mac run:\ncurl -fsSL {url}/get | zsh')


if args.list:
    show()
else:
    files.mkdir(parents=True, exist_ok=True)
    builds.mkdir(exist_ok=True)
    with (args.folder / '.lock').open('w') as lock:
        fcntl.flock(lock, fcntl.LOCK_EX)
        rollback(args.rollback) if args.rollback else publish()
