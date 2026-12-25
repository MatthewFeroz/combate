"""Local Unreal worktrees with independent content and a shared starting point."""

import argparse
from concurrent.futures import ThreadPoolExecutor
import ctypes
import hashlib
import json
import os
from pathlib import Path
import re
import shutil
import subprocess
import sys
import tempfile

ROOT = Path(__file__).resolve().parents[1]


def _worktrees_folder(root: Path) -> Path:
    """Keep all sibling worktrees flat in the outermost *-Worktrees directory instead of nesting."""
    resolved = root.resolve()
    outermost = None
    for parent in resolved.parents:
        if parent.name.endswith('-Worktrees'):
            outermost = parent
    return outermost if outermost is not None else resolved.with_name(resolved.name + '-Worktrees')


FOLDER = _worktrees_folder(ROOT)
STATE = Path('.build/combate-workspace.json')
CONTENT = Path('unreal/Content')
GENERATED = ('Arena', 'CombatData', 'FightGear', 'FightLook', 'MetaHumans')
SOURCES = {'engine', 'unreal', 'combat', 'assets', 'tools', 'frame-data'}
EXTENSIONS = {'.h', '.hpp', '.cpp', '.inl', '.cs', '.py', '.mjs', '.md', '.rig', '.surface', '.ini',
              '.sh', '.js', '.css', '.html', '.uproject', '.usf', '.ush'}


def git(root, *args, index=None):
    env = dict(os.environ, GIT_LFS_SKIP_SMUDGE='1', GIT_TERMINAL_PROMPT='0')
    if index:
        env['GIT_INDEX_FILE'] = str(index)
    result = subprocess.run(['git', *args], cwd=root, env=env, capture_output=True, text=True)
    if result.returncode:
        raise ValueError(result.stderr.strip() or f'Git failed in {root}')
    return result.stdout.rstrip('\n')


def names(root):
    if git(root, 'ls-files', '-u'):
        raise ValueError(f'Unresolved merge in {root}')
    tracked = set(git(root, 'ls-files', '-z').split('\0')) - {''}
    for name in git(root, 'ls-files', '--others', '--exclude-standard', '-z').split('\0'):
        if not name:
            continue
        p = Path(name)
        if (name in ('combate', 'Fight Studio.command', 'assets/moves.json') or
                re.fullmatch(r'frame-data/moves/[12]-[a-z0-9-]+\.(mp4|webp)', name) or
                (p.parts[0] in SOURCES and p.suffix in EXTENSIONS and not any(x.startswith('.') for x in p.parts)) or
                (p.parent == Path('combat/packs') and p.suffix == '.json')):
            tracked.add(name)
        else:
            raise ValueError(f'Unrecognized untracked file {root / name}. Track it or move it out of the workspace.')
    return tracked


def digest(path):
    h = hashlib.sha256()
    with path.open('rb') as stream:
        for block in iter(lambda: stream.read(1024 * 1024), b''):
            h.update(block)
    return h.hexdigest()


def file_record(path):
    if path.is_symlink() or path.resolve() != path:
        raise ValueError(f'Expected an independent file at {path}')
    if path.exists():
        if not path.is_file():
            raise ValueError(f'Expected a regular file at {path}')
        return [digest(path), path.stat().st_mode & 0o111]


def inventory(root):
    files = names(root)
    for group in GENERATED:
        for path in (root / CONTENT / group).rglob('*'):
            if path.is_file() and path.name != '.DS_Store':
                files.add(path.relative_to(root).as_posix())
    result = {}
    for name in sorted(files):
        record = file_record(root / name)
        if record is not None:
            result[name] = record
    for fighter in ('grappler', 'striker'):
        rig = f'assets/{fighter}.rig'
        cooked = f'unreal/Content/CombatData/{fighter.capitalize()}.rig'
        if rig not in result or cooked not in result or result[rig][0] != result[cooked][0]:
            raise ValueError(f'{root} needs matching Unreal and simulation rigs for {fighter}')
    return result


def checkpoint(snapshot):
    head = git(ROOT, 'rev-parse', 'HEAD')
    with tempfile.TemporaryDirectory() as tmp:
        idx = Path(tmp) / 'index'
        git(ROOT, 'read-tree', head, index=idx)
        git(ROOT, 'add', '-u', index=idx)
        extra = names(ROOT) - set(git(ROOT, 'ls-files', '-z', index=idx).split('\0'))
        if extra:
            git(ROOT, '--literal-pathspecs', 'add', '--', *sorted(extra), index=idx)
        tree = git(ROOT, 'write-tree', index=idx)
    if tree == git(ROOT, 'rev-parse', 'HEAD^{tree}'):
        return head
    if not snapshot:
        raise ValueError('Local edits found. Add --snapshot to start all new branches from one private checkpoint.')
    return git(ROOT, 'commit-tree', tree, '-p', head, '-m', 'Capture the local playable sources for parallel development')


def branch(name):
    return 'fight-club/work/' + name


def target(name):
    if not re.fullmatch('[a-z][a-z0-9-]{0,39}', name):
        raise ValueError('Use short lowercase workspace names with letters, numbers or hyphens')
    if FOLDER.resolve() != FOLDER or (FOLDER / name).is_symlink():
        raise ValueError('Use a local worktree folder without symlinks')
    return FOLDER / name


def available(name):
    if target(name).exists() or git(ROOT, 'branch', '--list', branch(name)):
        raise ValueError(f'Workspace or branch already exists for {name}')


def clone(source, dest):
    if sys.platform != 'darwin':
        return False
    return ctypes.CDLL(None, use_errno=True).clonefile(os.fsencode(source), os.fsencode(dest), 0) == 0


def copy_file(source, dest):
    dest.parent.mkdir(parents=True, exist_ok=True)
    if dest.exists() or dest.is_symlink():
        raise ValueError(f'Refusing to replace {dest}')
    if not source.is_symlink() and clone(source, dest):
        return
    if hasattr(source, 'copy'):
        source.copy(dest, preserve_metadata=True)
    else:
        shutil.copy2(source, dest)


def create(name, state, files, owners):
    path = target(name)
    git(ROOT, 'worktree', 'add', '--no-checkout', '-b', branch(name), str(path), state['base'])
    git(path, 'read-tree', state['base'])
    for item in files:
        copy_file(owners.get(item, ROOT) / item, path / item)
    for fighter in ('grappler', 'striker'):
        model = Path('.build/preview-models') / f'{fighter}.cpu'
        if (ROOT / model).is_file() and not (ROOT / model).is_symlink():
            copy_file(ROOT / model, path / model)
    if inventory(path) != files:
        raise ValueError(f'Files changed during setup. Inspect {path} before using it.')
    (path / STATE).parent.mkdir(parents=True, exist_ok=True)
    (path / STATE).write_text(json.dumps(state, sort_keys=True), encoding='utf-8')
    return dict(branch=branch(name), path=str(path), base=state['base'])


def inspect(workspaces):
    state = None
    roots = [ROOT]
    for name in workspaces:
        path = target(name)
        if (not (path / STATE).is_file() or git(path, 'branch', '--show-current') != branch(name) or
                git(path, 'rev-parse', '--path-format=absolute', '--git-common-dir') !=
                git(ROOT, 'rev-parse', '--path-format=absolute', '--git-common-dir')):
            raise ValueError(f'{name} is not an active workspace of this checkout')
        info = json.loads((path / STATE).read_text(encoding='utf-8'))
        if state is not None and info != state:
            raise ValueError('Choose workspaces created from the same starting point')
        state = info
        roots.append(path)
    if state['head'] != git(ROOT, 'rev-parse', 'HEAD'):
        raise ValueError('The integration checkout changed commits. Review the new base first.')
    files = state['files'].copy()
    owners, conflicts, changes = {}, {}, {}
    with ThreadPoolExecutor(max_workers=2) as pool:
        for root, current in zip(roots, pool.map(inventory, roots)):
            changes[root.name] = []
            for item in sorted(state['files'].keys() | current.keys()):
                if state['files'].get(item) == current.get(item):
                    continue
                changes[root.name].append(item)
                if item in owners and files.get(item) != current.get(item):
                    conflicts.setdefault(item, [owners[item].name]).append(root.name)
                    continue
                owners[item] = root
                if item in current:
                    files[item] = current[item]
                else:
                    files.pop(item, None)
    return state, files, owners, dict(changes=changes, conflicts=conflicts)


def apply_preview(args):
    name, = args.names
    preview = target(name)
    state, files, owners, report = inspect(args.names)
    if report['conflicts']:
        print(json.dumps(report, indent=2))
        return 1
    original = state['files']
    changes = {}
    for item, source in owners.items():
        if source != preview:
            continue
        current = file_record(ROOT / item)
        if current == files.get(item):
            continue
        if item not in files:
            raise ValueError(f'Review the removal of {item} separately. No files applied.')
        if original.get(item) != current:
            raise ValueError(f'{item} changed during comparison. Check the workspace again.')
        changes[item] = dict(before=current, after=files[item])
    stamp = hashlib.sha256(json.dumps(files, sort_keys=True).encode()).hexdigest()
    result = dict(preview=name, fingerprint=stamp, files=sorted(changes), applied=False)
    if args.expect and args.expect != stamp:
        raise ValueError('The reviewed files changed. Run apply --dry-run again.')
    if args.dry_run or not changes:
        print(json.dumps(result, indent=2))
        return 0
    cache = ROOT / STATE.parent
    if cache.resolve() != cache:
        raise ValueError(f'Expected local scratch space at {cache}')
    cache.mkdir(exist_ok=True)
    backup = Path(tempfile.mkdtemp(prefix='workspace-backup-', dir=cache))
    saved = backup / 'original'
    (backup / 'files.json').write_text(json.dumps(changes, indent=2), encoding='utf-8')
    completed = []
    try:
        with tempfile.TemporaryDirectory(dir=backup) as tmp:
            for item, record in changes.items():
                copy_file(preview / item, Path(tmp) / item)
                if record['before']:
                    copy_file(ROOT / item, saved / item)
                if (file_record(Path(tmp) / item) != record['after'] or
                        file_record(saved / item) != record['before']):
                    raise ValueError(f'{item} changed during staging')
            if git(ROOT, 'rev-parse', 'HEAD') != state['head']:
                raise ValueError('Integration branch changed during staging')
            for item, record in changes.items():
                dest = ROOT / item
                if file_record(dest) != record['before']:
                    raise ValueError(f'{item} changed before replacement')
                dest.parent.mkdir(parents=True, exist_ok=True)
                if record['before']:
                    (Path(tmp) / item).replace(dest)
                else:
                    os.link(Path(tmp) / item, dest)
                completed.append(item)
            if inventory(ROOT) != files:
                raise ValueError('The integrated files no longer match the reviewed contents')
    except BaseException as exc:
        for item in reversed(completed):
            dest = ROOT / item
            if file_record(dest) != changes[item]['after']:
                continue
            if changes[item]['before']:
                (saved / item).replace(dest)
            else:
                dest.unlink()
        raise ValueError(f'Apply failed. Check {backup} and the working tree. {exc}') from exc
    print(json.dumps(dict(result, applied=True, backup=str(backup)), indent=2))
    return 0


def main():
    import workspace_tests
    cli = argparse.ArgumentParser(description=__doc__)
    actions = cli.add_subparsers(dest='action', required=True)
    start = actions.add_parser('start', help='Create local branches and private Unreal content copies')
    start.add_argument('--snapshot', action='store_true', help='Include current source edits in a local checkpoint on the new branches')
    check = actions.add_parser('check', help='List source and asset edits and flag overlaps')
    combine = actions.add_parser('combine', help='Assemble a new review branch. No merge or installation.')
    combine.add_argument('preview')
    apply = actions.add_parser('apply', help='Bring reviewed files into this checkout and back up their prior contents.')
    apply.add_argument('names', nargs=1, metavar='preview')
    apply.add_argument('--dry-run', action='store_true', help='List pending paths and the combined fingerprint without writing')
    apply.add_argument('--expect', metavar='SHA256', help='Require the fingerprint printed by the dry run')
    for command in (start, check, combine):
        command.add_argument('names', nargs='+')
    workspace_tests.options(actions)
    args = cli.parse_args()
    if args.action == 'compare':
        import workspace_results
        return workspace_results.compare_runs(args)
    if args.action == 'apply':
        return apply_preview(args)
    if len(set(args.names)) != len(args.names):
        raise ValueError('Choose distinct workspace names')
    if args.action == 'start':
        for name in args.names:
            available(name)
        files = inventory(ROOT)
        state = dict(head=git(ROOT, 'rev-parse', 'HEAD'), base=checkpoint(args.snapshot), files=files)
        FOLDER.mkdir(exist_ok=True)
        with ThreadPoolExecutor(max_workers=2) as pool:
            result = list(pool.map(lambda name: create(name, state, files, {}), args.names))
    else:
        state, files, owners, result = inspect(args.names)
        if args.action == 'test':
            return workspace_tests.test(args, [target(name) for name in args.names], result['conflicts'])
        if result['conflicts']:
            print(json.dumps(result, indent=2))
            return 1
        if args.action == 'combine':
            available(args.preview)
            result['preview'] = create(args.preview, state, files, owners)
    print(json.dumps(result, indent=2))
