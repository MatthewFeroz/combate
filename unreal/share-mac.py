import argparse
from concurrent.futures import ThreadPoolExecutor
import gzip
import hashlib
import os
from pathlib import Path
import plistlib
import shutil

root = Path(__file__).resolve().parents[1]
parser = argparse.ArgumentParser(description='Publish dist/Current to a private folder so other Macs can play it.')
parser.add_argument('url', help='address other Macs use to reach the folder')
parser.add_argument('--folder', type=Path, default=Path.home() / 'Previews/combate')
args = parser.parse_args()
app = (root / 'dist/Current/FightClub.app').resolve(strict=True)
files = args.folder / 'files'
files.mkdir(parents=True, exist_ok=True)


def describe(path):
    with path.open('rb') as source:
        digest = hashlib.file_digest(source, 'sha256').hexdigest()
    mode = '755' if os.access(path, os.X_OK) else '644'
    return digest, mode, path


def pack(item):
    digest, path = item
    packed = files / f'{digest}.gz'
    if not packed.exists():
        partial = packed.with_suffix('.partial')
        with path.open('rb') as source, gzip.open(partial, 'wb', compresslevel=4) as target:
            shutil.copyfileobj(source, target, 1 << 20)
        partial.replace(packed)


def place(name, data):
    partial = args.folder / f'{name}.partial'
    partial.write_bytes(data)
    partial.replace(args.folder / name)


with ThreadPoolExecutor() as pool:
    described = list(pool.map(describe, sorted(p for p in app.rglob('*') if p.is_file())))
    list(pool.map(pack, {digest: path for digest, _, path in described}.items()))
for script, name in (('get.zsh', 'get'), ('play.zsh', 'play')):
    place(name, (root / 'unreal/share' / script).read_text().replace('@URL@', args.url.rstrip('/')).encode())
place('AppIcon.icns', (app / 'Contents/Resources/AppIcon.icns').read_bytes())
place('Info.plist', plistlib.dumps(dict(
    CFBundleName='Combate', CFBundlePackageType='APPL', CFBundleVersion='1', CFBundleExecutable='Combate',
    CFBundleIconFile='AppIcon.icns', LSUIElement=True, CFBundleIdentifier='com.matthewferoz.combate.remote')))
place('manifest', ''.join(f'{digest} {mode} {path.relative_to(app)}\n' for digest, mode, path in described).encode())
keep = {f'{digest}.gz' for digest, _, _ in described}
for old in files.iterdir():
    if old.name not in keep:
        old.unlink()
print(f'{sum(f.stat().st_size for f in files.iterdir()) / 1e6:.0f} MB ready. On another Mac run:\n'
      f'curl -fsSL {args.url.rstrip("/")}/get | zsh')
