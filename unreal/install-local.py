import os
from pathlib import Path
import plistlib
import shutil
import sys
import tempfile

root = Path(__file__).resolve().parents[1]
dist = root / 'dist'
if len(sys.argv) != 2:
    raise SystemExit('Pass the tested Mac/Combate.app path.')
candidate = Path(sys.argv[1]).resolve()
archive = candidate.parent.parent
installed = archive == dist / 'builds'
if not installed and (archive.parent != root / '.build' or not archive.name.startswith('package.') or candidate.parent.name != 'Mac'):
    raise SystemExit('Use the candidate printed by unreal/package-local.sh in this checkout.')
allowed = ('Combate.app', 'FightClub.app') if installed else ('Combate.app',)
if candidate.name not in allowed or not os.access(candidate / 'Contents/MacOS' / candidate.stem, os.X_OK):
    raise SystemExit('Expected a packaged Mac game.')
current = dist / 'Current'
if current.exists() and not current.is_symlink():
    raise SystemExit('dist/Current already contains files.')
builds = dist / 'builds'
builds.mkdir(parents=True, exist_ok=True)
launcher = dist / 'Combate.app'
if not launcher.exists():
    with tempfile.TemporaryDirectory(dir=dist) as scratch:
        contents = Path(scratch) / 'Combate.app/Contents'
        (contents / 'MacOS').mkdir(parents=True)
        (contents / 'Resources').mkdir()
        shutil.copyfile(candidate / 'Contents/Resources/AppIcon.icns', contents / 'Resources/AppIcon.icns')
        settings = dict(CFBundleName='Combate', CFBundlePackageType='APPL', CFBundleVersion='1',
                        CFBundleExecutable='Combate', CFBundleIconFile='AppIcon.icns', LSUIElement=True,
                        CFBundleIdentifier='com.matthewferoz.combate.local')
        (contents / 'Info.plist').write_bytes(plistlib.dumps(settings))
        start = contents / 'MacOS/Combate'
        start.write_text('#!/bin/zsh\nexec "${0:A:h}/../../../../Play.command" "$@"\n')
        start.chmod(0o755)
        contents.parent.rename(launcher)
if installed:
    version = candidate.parent
else:
    manifest = candidate.parent / 'studio-sources.sha256'
    version = Path(tempfile.mkdtemp(dir=builds, prefix='mac-'))
    try:
        candidate.rename(version / candidate.name)
    except OSError:
        version.rmdir()
        raise
    if manifest.is_file() and not manifest.is_symlink():
        shutil.copyfile(manifest, version / manifest.name)
with tempfile.TemporaryDirectory(dir=dist) as scratch:
    link = Path(scratch) / 'Current'
    link.symlink_to(version.relative_to(dist), target_is_directory=True)
    link.replace(current)
print(f'{launcher} now starts {version / candidate.name}')
