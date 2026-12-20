"""Audit a new local playtest and check a fresh Finder-compatible ZIP extraction."""
import argparse
from collections import Counter
import csv
import json
from pathlib import Path
import plistlib
import stat
import subprocess
import tempfile
import zipfile

from build import FLAGS, HERE, IDENTITY, UE, roster, sha
from finish import APP, GAME, HELPER, TITLE, assemble, run

PAKS = Path('Contents/UE/FightClub/Content/Paks')
ARCHIVE = 'Combate-Playtest-Mac-LOCAL-ONLY.zip'
ALLOWED_CHANGES = {'FightClub/Config/DefaultEngine.ini', 'FightClub/Config/DefaultGame.ini',
                   'FightClub/Plugins/FightClub.upluginmanifest'}
EXCLUDED = ['fridman', 'lex.jpg', 'kai.mesh', 'rook.mesh', 'combate-local', '.t3/worktrees',
            '/users/' + Path.home().name.lower() + '/']


def inventory(folder):
    expected = set((HERE / 'bundle.files').read_text().splitlines())
    files = {}
    for p in folder.rglob('*'):
        if p.is_symlink() or not (p.is_file() or p.is_dir()):
            raise ValueError(f'Unexpected link or special file {p}')
        if p.is_file():
            name = p.relative_to(folder).as_posix()
            files[name] = (sha(p), stat.S_IMODE(p.stat().st_mode))
    if files.keys() != expected:
        raise ValueError(f'Unexpected or missing files {sorted(files.keys() ^ expected)}')
    return files


def scan(path):
    signatures = [s.encode(enc) for s in EXCLUDED for enc in ('utf-8', 'utf-16le')]
    overlap = max(map(len, signatures)) - 1
    tail = b''
    with path.open('rb') as f:
        for block in iter(lambda: f.read(1 << 20), b''):
            data = tail + block.lower()
            if any(s in data for s in signatures):
                raise ValueError(f'Excluded reference or local path in {path}')
            tail = data[-overlap:]


def unreal(work, *args):
    run(UE / 'Binaries/Mac/UnrealPak', *args, *FLAGS, '-corelimit=2', '-unattended',
        f'-UserDir={work}/', f'-abslog={work}/pak.log')


def index(game, work):
    entries = Counter()
    for container in ['FightClub-Mac.pak', 'FightClub-Mac.utoc', 'global.utoc']:
        path = game / PAKS / container
        args = [f'-ListContainer={path}'] if container == 'global.utoc' else [path, '-List']
        dest = work / (container + '.csv')
        unreal(work, *args, '-Csv=' + str(dest))
        with dest.open(newline='') as f:
            rows = list(csv.DictReader(f, skipinitialspace=True))
        if not rows or (container == 'global.utoc' and [r['Filename'] for r in rows] != ['<ScriptObjects>']):
            raise ValueError(f'Unexpected container contents {path}')
        for r in rows:
            name = r['Filename'].removeprefix('../../../')
            if (Path(name).is_absolute() or '..' in Path(name).parts or '\\' in name or
                    r.get('Deleted', 'false') != 'false' or any(x in name.lower() for x in EXCLUDED)):
                raise ValueError(f'Unreviewed entry {name}')
            entries[(container, name, r['Hash'].lower())] += 1
    return entries


def check_cook(candidate, previous):
    changes = [name for _, name, _ in (candidate-previous).elements()]
    if not set(changes) <= ALLOWED_CHANGES:
        raise ValueError(f'Unreviewed changes to cooked entries {changes}')
    missing = [n for _, n, _ in (previous-candidate).elements() if n not in changes]
    if any(not n.startswith('Engine/') for n in missing):
        raise ValueError('Missing project or global content')
    prefix = 'FightClub/Content/'
    paths = [n[len(prefix):] for _, n, _ in candidate.elements() if n.startswith(prefix)]
    locked = roster()
    if len(set(paths)) != len(paths) or not locked.keys() <= set(paths):
        raise ValueError('Duplicate or missing project asset')
    for name in set(paths)-locked.keys():
        p = Path(name)
        if p.suffix in ('.ubulk', '.uptnl') and str(p.with_suffix('.uasset')) in locked:
            continue
        if p.suffix in ('.stinfo', '.ushaderbytecode') and len(p.parts) == 1 and name.startswith('Shader'):
            continue
        raise ValueError('Unreviewed game asset ' + name)
    return dict(entries=sum(candidate.values()), containers=Counter(c for c, _, _ in candidate.elements()),
                project_entries=sum(n.startswith('FightClub/') for _, n, _ in candidate.elements()),
                locked_assets=len(locked), changed_from_installed=sorted(changes), omitted=sorted(missing))


def inspect(directory, installed, review):
    game = directory / APP / HELPER
    info = plistlib.loads((directory / APP / 'Contents/Info.plist').read_bytes())
    if info['CombatePayload'] != IDENTITY or info['CombateArguments'] != FLAGS + ['-windowed']:
        raise ValueError('Unexpected launcher arguments or save location')
    entitlements = plistlib.loads(subprocess.check_output(
        ['/usr/bin/codesign', '-d', '--entitlements', '-', '--xml', game], stderr=subprocess.DEVNULL))
    if not entitlements.get('com.apple.security.app-sandbox') or any(
            k.startswith('com.apple.security.network.') and v for k, v in entitlements.items()):
        raise ValueError('Unreviewed sandbox or network entitlements')
    with tempfile.TemporaryDirectory(prefix='combate-audit-') as tmp:
        work = Path(tmp)
        for label in ['new', 'installed']:
            (work / label).mkdir()
        entries = index(game, work / 'new')
        report = check_cook(entries, index(installed, work / 'installed'))
        with (review / 'cooked.csv').open('x', newline='') as f:
            out = csv.writer(f, lineterminator='\n')
            out.writerow(['container', 'entry', 'unreal_hash'])
            out.writerows(sorted(entries.elements()))
        count = 0
        for suffix in ['pak', 'utoc']:
            dest = work / suffix
            unreal(work, game / PAKS / f'FightClub-Mac.{suffix}', '-Extract', dest)
            extracted = [p for p in dest.rglob('*') if p.is_file()]
            expected = set()
            for container, name, _ in entries:
                if container != f'FightClub-Mac.{suffix}' or name.startswith('<'):
                    continue
                if name.endswith(('.uasset', '.umap')):
                    expected.update(str(Path(name).with_suffix(ext)) for ext in ('.uheader', '.uexp'))
                else:
                    expected.add(name)
            if {p.relative_to(dest).as_posix() for p in extracted} != expected:
                raise ValueError('Incomplete or unexpected Unreal extraction')
            for path in extracted:
                scan(path)
            count += len(extracted)
        for name, digest in roster().items():
            if name.startswith('CombatData/') and sha(work / 'pak/FightClub/Content' / name) != digest:
                raise ValueError('Cooked data mismatch ' + name)
    return dict(cook=report, scanned_extracted_files=count, entitlements=entitlements,
                excluded_markers=EXCLUDED, encoding_checks=['UTF-8', 'UTF-16LE'])


def make_zip(directory, path, check, original):
    with zipfile.ZipFile(path, 'x', compression=zipfile.ZIP_DEFLATED, compresslevel=2) as out:
        for name in sorted(original):
            out.write(directory / name, TITLE + '/' + name,
                      compress_type=zipfile.ZIP_STORED if name.endswith('.ucas') else zipfile.ZIP_DEFLATED)
    with zipfile.ZipFile(path) as z:
        if z.namelist() != [TITLE + '/' + name for name in sorted(original)]:
            raise ValueError('ZIP inventory changed')
    check.mkdir(parents=True)
    run('/usr/bin/ditto', '-x', '-k', path, check)
    result = check / TITLE
    if inventory(result) != original:
        raise ValueError('Unpacked files or modes changed')
    for app in (result / APP / HELPER, result / APP):
        run('/usr/bin/codesign', '--verify', '--deep', '--strict', app)


def main():
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument('stage', type=Path, help='Completed build.py output')
    cli.add_argument('destination', type=Path, help='New local folder for game, ZIP and private evidence')
    cli.add_argument('--installed', required=True, type=Path, help='Read-only reference FightClub.app')
    cli.add_argument('--check', required=True, type=Path, help='New folder for a relocated launch test')
    args = cli.parse_args()
    dest, check = args.destination.absolute(), args.check.absolute()
    if any(p.exists() or p.is_symlink() for p in (dest, check)) or dest.is_relative_to(check) or check.is_relative_to(dest):
        cli.error('Choose two separate new folders')
    if not (args.installed / PAKS).is_dir():
        cli.error('Missing installed reference')
    dest.mkdir(parents=True)
    review = dest / 'Review'
    review.mkdir()
    directory = dest / TITLE
    assemble(args.stage.resolve(), directory)
    files = inventory(directory)
    print('Assembled local app, checking containers', flush=True)
    report = inspect(directory, args.installed.resolve(), review)
    for name in files:
        scan(directory / name)
    print('Checked loose files and extracted assets, packing', flush=True)
    make_zip(directory, dest / ARCHIVE, check, files)
    report.update(local_only=True, input_sha256=sha(args.stage / 'inputs.json'), files=files,
                  archive_sha256=sha(dest / ARCHIVE), archive_bytes=(dest / ARCHIVE).stat().st_size,
                  matched_after_extraction=True, verified_local_signatures=True)
    (review / 'audit.json').write_text(json.dumps(report, indent=2, sort_keys=True)+'\n')
    print(f'Passed for {len(files)} files. Verify launch at {check / TITLE / APP}')


if __name__ == '__main__':
    main()
