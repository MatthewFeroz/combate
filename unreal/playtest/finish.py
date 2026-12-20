"""Assemble a movable, private Mac playtest in a new directory."""
import argparse
import json
from pathlib import Path
import plistlib
import shutil
import subprocess
import tempfile

from build import FLAGS, HERE, IDENTITY, UE, sha

TITLE = 'Combate Playtest'
APP = TITLE + '.app'
HELPER = Path('Contents/Helpers/Combate.app')
GAME = 'FightClub-Mac-Shipping'
NOTICES = (
    'libOgg_v1.3.5.LICENSE.txt', 'libvorbis_v1.3.7.LICENSE.txt', 'OggVorbis1.2.0_License.txt',
    'Onnxruntime_v1.24.1.license', 'oneTBB_LICENSE.txt', 'zlib_v1.3_Mac.license',
    'Freetype2.14.1_License.TXT', 'Harfbuzz_v12.2.0.license', 'ICU_v78.1.license',
    'AndroidOpenSourceProject_License.txt', 'Noto_License.txt', 'ROBOTO_License.txt',
)


def run(*cmd):
    subprocess.run(cmd, check=True, stdout=subprocess.DEVNULL)


def icon(destination):
    with tempfile.TemporaryDirectory() as work:
        icons = Path(work) / 'Combate.iconset'
        icons.mkdir()
        for size in (16, 32, 128, 256, 512):
            for scale in (1, 2):
                name = f"icon_{size}x{size}{'@2x' if scale == 2 else ''}.png"
                run('/usr/bin/sips', '-s', 'format', 'png', '-Z', str(scale*size),
                    HERE / 'Combate.svg', '--out', icons / name)
        run('/usr/bin/iconutil', '-c', 'icns', '-o', destination, icons)


def notices(directory, stage, game):
    data = stage / 'unreal/Content/CombatData'
    body = ['COMBATE   /   Private Mac playtest',
            'This build uses Unreal Engine 5.9 and two fictional MetaHuman fighters. '
            'The archived project credits below also describe older clients. '
            'This package contains the Unreal game only.']
    files = [data / n for n in ('CREDITS.txt', 'MHR-LICENSE.txt', 'OFL.txt')]
    files.append(game / 'Contents/UE/NOTICES.txt')
    files.extend(UE / 'Source/ThirdParty/Licenses' / n for n in NOTICES)
    for file in files:
        raw = file.read_bytes()
        enc = 'utf-16' if raw.startswith(b'\xff\xfe') else 'utf-8-sig'
        try:
            text = raw.decode(enc)
        except UnicodeDecodeError:
            text = raw.decode('cp1252')
        body.extend([f'--- {file.name} ---', text.strip().replace('\r\n', '\n')])
    (directory / 'Third Party Notices.txt').write_text('\n\n'.join(body) + '\n', encoding='utf-8')


def assemble(stage, directory):
    receipt = json.loads((stage / f'unreal/Binaries/Mac/{GAME}.target').read_text())
    if (receipt['Platform'], receipt['Architecture'], receipt['Configuration']) != ('Mac', 'arm64', 'Shipping'):
        raise ValueError('Expected Mac arm64 Shipping')
    for name, digest in json.loads((stage / 'inputs.json').read_text()).items():
        if sha(stage / name) != digest:
            raise ValueError('Staging input drift: ' + name)
    game = stage / f'archive/Mac/{GAME}.app'
    info = plistlib.loads((game / 'Contents/Info.plist').read_bytes())
    if info['CFBundleIdentifier'] != IDENTITY or info['CFBundleExecutable'] != GAME:
        raise ValueError('Expected the separate playtest game')
    run('/usr/bin/codesign', '--verify', '--strict', '--deep', game)
    if any(p.is_symlink() or not (p.is_file() or p.is_dir()) for p in game.rglob('*')):
        raise ValueError('Unexpected link or special file in game')
    directory.mkdir(parents=True)
    app = directory / APP
    contents = app / 'Contents'
    (contents / 'MacOS').mkdir(parents=True)
    (contents / 'Resources').mkdir()
    shutil.copytree(game, app / HELPER, copy_function=shutil.copy)
    run('/usr/bin/clang', '-fobjc-arc', '-fblocks', '-O2', '-arch', 'arm64',
        '-mmacosx-version-min=14.0', '-framework', 'Cocoa', HERE / 'Launcher.m',
        '-o', contents / 'MacOS/Combate')
    icon(contents / 'Resources/Combate.icns')
    plist = dict(CFBundleName=TITLE, CFBundleDisplayName=TITLE, CFBundleIdentifier=IDENTITY + '.launcher',
                 CFBundleExecutable='Combate', CFBundleIconFile='Combate.icns', CFBundlePackageType='APPL',
                 CFBundleShortVersionString='0.1', CFBundleVersion='1', LSMinimumSystemVersion='14.0',
                 LSUIElement=True, NSHighResolutionCapable=True, CombatePayload=IDENTITY,
                 CombateArguments=FLAGS + ['-windowed'])
    (contents / 'Info.plist').write_bytes(plistlib.dumps(plist))
    run('/usr/bin/codesign', '-s', '-', '--timestamp=none', app)
    run('/usr/bin/codesign', '--verify', '--strict', '--deep', app)
    shutil.copyfile(HERE / 'Start Here.txt', directory / 'Start Here.txt')
    notices(directory, stage, game)
    return app


if __name__ == '__main__':
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument('stage', type=Path, help='Completed isolated build.py folder')
    cli.add_argument('directory', type=Path, help='New playtest directory')
    args = cli.parse_args()
    if args.directory.exists() or args.directory.is_symlink():
        cli.error('Choose a new directory')
    print(assemble(args.stage.resolve(), args.directory.absolute()))
