"""Build the batch simulator with parallel split TUs, PCH and depfile caching."""

from concurrent.futures import ThreadPoolExecutor
import hashlib
import json
import os
from pathlib import Path
import platform
import re
import shutil
import subprocess
import sys
import tempfile
import time

_STD_HEADER = ''.join(f'#include <{h}>\n' for h in (
    'algorithm', 'array', 'bit', 'charconv', 'cmath', 'cstdint', 'cstdio',
    'iterator', 'optional', 'span', 'string', 'string_view', 'type_traits', 'vector'
))
_INCLUDE_CPP = re.compile(r'^\s*#\s*include\s+"([^"]+\.cpp)"\s*$')
_ENV_KEYS = ('CPATH', 'CPLUS_INCLUDE_PATH', 'DEVELOPER_DIR', 'SDKROOT',
             'MACOSX_DEPLOYMENT_TARGET', 'INCLUDE', 'LIB', 'CL', '_CL_', 'LINK', '_LINK_')


def _lock(stream):
    if os.name == 'nt':
        import msvcrt
        while True:
            try:
                msvcrt.locking(stream.fileno(), msvcrt.LK_NBLCK, 1)
                return
            except PermissionError:
                time.sleep(.1)
    else:
        import fcntl
        fcntl.flock(stream, fcntl.LOCK_EX)


def _key(*parts):
    return hashlib.sha256(json.dumps(parts, separators=(',', ':')).encode()).hexdigest()[:24]


def _stat_sig(path: Path):
    st = path.stat()
    if os.name == 'nt':
        return [st.st_mtime_ns, st.st_size]
    return [st.st_mtime_ns, st.st_ctime_ns, st.st_size, st.st_ino]


def _read_json(path: Path, default):
    try:
        return json.loads(path.read_bytes())
    except (OSError, ValueError):
        return default


def _write_json(path: Path, data):
    path.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=path.parent) as tmp:
        staged = Path(tmp) / 'data.json'
        staged.write_bytes(json.dumps(data, separators=(',', ':')).encode())
        staged.replace(path)


class _Hasher:
    def __init__(self, cache_path: Path):
        self.path = cache_path
        self.disk = _read_json(cache_path, {}) if os.name != 'nt' else {}
        self.mem = {}
        self.dirty = False

    def __call__(self, path: Path) -> str:
        key = str(path)
        hit = self.mem.get(key)
        if hit is not None:
            return hit
        if os.name != 'nt':
            sig = _stat_sig(path)
            entry = self.disk.get(key)
            if entry and entry[0] == sig:
                self.mem[key] = entry[1]
                return entry[1]
            digest = hashlib.sha256(path.read_bytes()).hexdigest()
            self.disk[key] = [sig, digest]
            self.dirty = True
            self.mem[key] = digest
            return digest
        digest = hashlib.sha256(path.read_bytes()).hexdigest()
        self.mem[key] = digest
        return digest

    def save(self):
        if self.dirty and os.name != 'nt':
            _write_json(self.path, self.disk)
            self.dirty = False


def _toolchain(cache: Path, engine: Path, private: Path):
    cxx = os.environ.get('CXX')
    names = (cxx,) if cxx else ('clang++', 'g++', 'cl')
    compiler = next(filter(None, map(shutil.which, names)), None)
    if not compiler:
        raise ValueError('A C++20 compiler is required on this worker')
    compiler = os.path.abspath(compiler)
    name = Path(compiler).stem.lower()
    msvc = name in ('cl', 'clang-cl')
    opt = os.environ.get('COMBATE_NATIVE_OPT')
    if not opt or not opt.startswith(('-O', '/O')):
        opt = '/O2' if msvc else '-O1'
    flags = (['/nologo', '/std:c++20', opt, '/EHsc', '/fp:strict', '/utf-8', '/wd4456', '/wd4458', '/wd4459']
             if msvc else ['-std=c++20', opt, '-ffp-contract=off', '-Wno-shadow'])
    includes = [('/I' if msvc else '-I') + str(p) for p in (engine, private)]
    env = {k: os.environ.get(k) for k in _ENV_KEYS}
    stat_target = Path(compiler)
    if sys.platform == 'darwin' and compiler.startswith('/usr/bin/'):
        try:
            resolved = subprocess.check_output(['xcrun', '-f', stat_target.name],
                                               stdin=subprocess.DEVNULL, stderr=subprocess.DEVNULL, text=True).strip()
            if resolved and Path(resolved).is_file():
                stat_target = Path(resolved)
        except (OSError, subprocess.SubprocessError):
            pass
    probe_key = _key(compiler, str(stat_target), _stat_sig(stat_target), env)
    tc_path = cache / 'toolchains.json'
    tc_cache = _read_json(tc_path, {})
    cached = tc_cache.get(probe_key)
    if cached:
        version_hex, is_clang = cached
        new_tc = None
    else:
        probe = [compiler, '/?' if name == 'cl' else '--version']
        version = subprocess.check_output(probe, stdin=subprocess.DEVNULL, stderr=subprocess.STDOUT)
        version_hex = version.hex()
        is_clang = (not msvc) and (b'clang' in version.lower())
        new_tc = (tc_path, {**tc_cache, probe_key: [version_hex, is_clang]})
    args = [compiler, *flags, *includes]
    tid = _key(platform.system(), platform.machine(), args, version_hex, env)
    shared_id = _key('shared-v1', platform.system(), platform.machine(), compiler, flags, version_hex, env)
    return args, flags, msvc, is_clang, tid, shared_id, new_tc


def _split_sim(sim_cpp: Path, engine: Path):
    units = []
    for raw in sim_cpp.read_text(encoding='utf-8', errors='replace').splitlines():
        line = raw.strip()
        if not line:
            continue
        match = _INCLUDE_CPP.match(line)
        if match:
            target = engine / match.group(1)
            if not target.is_file():
                return [sim_cpp]
            units.append(target)
            continue
        if not line.startswith('#'):
            return [sim_cpp]
    return units or [sim_cpp]


def _units(root: Path, entry):
    tools = root / 'tools'
    private = root / 'unreal/Source/FightClub/Private'
    engine = root / 'engine'
    sim = private / 'FightSimulation.cpp'
    items = [tools / entry, private / 'CombatSession.cpp']
    exchange_cpp = private / 'ExchangeFormat.cpp'
    if exchange_cpp.is_file():
        items.append(exchange_cpp)
    items.extend(_split_sim(sim, engine))
    return items, sim


def _tracked(root: Path, units, sim: Path, support: Path, surfaces):
    files = {support, sim, *surfaces, *units}
    for folder in (root / 'engine', root / 'tools', root / 'unreal/Source/FightClub/Private'):
        if folder.is_dir():
            for p in folder.iterdir():
                if p.is_file() and p.suffix in ('.h', '.hpp', '.inl', '.inc'):
                    files.add(p)
    return sorted(files)


def _dir_names(*folders: Path):
    return [sorted(p.name for p in folder.iterdir() if p.is_file()) if folder.is_dir() else None for folder in folders]


def _dir_sig(*folders: Path) -> str:
    return _key([[str(folder), names] for folder, names in zip(folders, _dir_names(*folders)) if names is not None])


def _parse_depfile(text: str):
    text = text.replace('\\\r\n', ' ').replace('\\\n', ' ')
    idx = 0
    n = len(text)
    while idx < n:
        if text[idx] == '\\' and idx + 1 < n:
            idx += 2
            continue
        if text[idx] == ':' and (idx + 1 == n or text[idx + 1] in ' \t\r\n'):
            idx += 1
            break
        idx += 1
    deps = []
    buf = []
    while idx < n:
        ch = text[idx]
        if ch in ' \t\r\n':
            if buf:
                deps.append(''.join(buf))
                buf.clear()
            idx += 1
        elif ch == '\\' and idx + 1 < n and text[idx + 1] in ' \t\\#':
            buf.append(text[idx + 1])
            idx += 2
        elif ch == '$' and idx + 1 < n and text[idx + 1] == '$':
            buf.append('$')
            idx += 2
        else:
            buf.append(ch)
            idx += 1
    if buf:
        deps.append(''.join(buf))
    return deps


class _Shared:
    """Compiled objects common to every worktree of this repository, addressed by content instead of path."""
    KEEP_DAYS = 30

    def __init__(self, root: Path, shared_id: str, support_hdr: Path, support_token: str):
        self.root, self.support_hdr, self.support_token = root, support_hdr, support_token
        self.folder = None
        try:
            common = subprocess.check_output(['git', 'rev-parse', '--path-format=absolute', '--git-common-dir'], cwd=root,
                                             stdin=subprocess.DEVNULL, stderr=subprocess.DEVNULL, text=True).strip()
            folder = Path(common) / 'combate-objects' / shared_id
            folder.mkdir(parents=True, exist_ok=True)
            self.folder = folder
        except (OSError, subprocess.SubprocessError):
            pass

    def _manifest(self, key):
        return self.folder / (key + '.json')

    def _entries(self, key):
        found = _read_json(self._manifest(key), [])
        return [e for e in found if isinstance(e, dict) and {'obj', 'sha256', 'deps'} <= e.keys()] if isinstance(found, list) else []

    def _portable(self, name):
        path = Path(name)
        return path.relative_to(self.root).as_posix() if path.is_relative_to(self.root) else name

    def fetch(self, key, hasher, dest: Path):
        if not self.folder:
            return None
        for entry in self._entries(key):
            try:
                deps = [(self.support_hdr if name == self.support_token else self.root / name, want)
                        for name, want in entry['deps']]
                if any(not path.is_file() or hasher(path) != want for path, want in deps):
                    continue
                data = (self.folder / entry['obj']).read_bytes()
                if hashlib.sha256(data).hexdigest() != entry['sha256']:
                    continue
                dest.write_bytes(data)
            except (OSError, TypeError, ValueError):
                continue
            for used in (self.folder / entry['obj'], self._manifest(key)):
                try:
                    os.utime(used)
                except OSError:
                    pass
            return [(self.support_token if path == self.support_hdr else str(path), want) for path, want in deps]
        return None

    def publish(self, key, obj: Path, deps):
        if not self.folder:
            return
        try:
            named = [[self._portable(name), want] for name, want in deps
                     if not Path(name).is_relative_to(self.root / '.build')]
            data = obj.read_bytes()
            entry = dict(obj=_key(key, named) + obj.suffix, sha256=hashlib.sha256(data).hexdigest(), deps=named)
            with tempfile.TemporaryDirectory(dir=self.folder) as tmp:
                staged = Path(tmp) / 'object'
                staged.write_bytes(data)
                staged.replace(self.folder / entry['obj'])
            others = [e for e in self._entries(key) if e['obj'] != entry['obj']]
            _write_json(self._manifest(key), [entry, *others][:16])
        except (OSError, ValueError):
            pass

    def prune(self):
        if not self.folder:
            return
        oldest = time.time() - self.KEEP_DAYS * 86400
        try:
            stored = list(self.folder.iterdir())
        except OSError:
            return
        for path in stored:
            try:
                if path.is_file() and path.stat().st_mtime < oldest:
                    path.unlink()
            except OSError:
                pass


def _pch_key(flags, msvc: bool):
    return '' if msvc else _key('std-pch-v1', _STD_HEADER, flags)


def _ensure_pch(directory: Path, compiler: str, flags, is_clang: bool, msvc: bool):
    if msvc:
        return []
    pch_key = _pch_key(flags, msvc)
    header = directory / f'std-{pch_key}.hpp'
    pch = directory / (f'std-{pch_key}.pch' if is_clang else f'std-{pch_key}.hpp.gch')
    if not pch.is_file() or not header.is_file():
        with tempfile.TemporaryDirectory(dir=directory) as tmp:
            tmp = Path(tmp)
            if not header.is_file():
                staged_h = tmp / header.name
                staged_h.write_text(_STD_HEADER, encoding='ascii')
                staged_h.replace(header)
            staged_pch = tmp / pch.name
            subprocess.run([compiler, *flags, '-x', 'c++-header', str(header), '-o', str(staged_pch)],
                           cwd=tmp, check=True)
            staged_pch.replace(pch)
    return ['-include-pch', str(pch)] if is_clang else ['-include', str(header)]


def _ensure_support(cache: Path, support: Path, surfaces, hasher: _Hasher):
    skey = _key(hasher(support), *(hasher(s) for s in surfaces))
    sdir = cache / ('support-' + skey)
    hdr = sdir / 'support_mesh.h'
    created = False
    if not hdr.is_file():
        sdir.mkdir(parents=True, exist_ok=True)
        with tempfile.TemporaryDirectory(dir=sdir) as tmp:
            staged = Path(tmp) / 'support_mesh.h'
            subprocess.run([sys.executable, str(support), *(str(s) for s in surfaces), str(staged)], check=True)
            staged.replace(hdr)
        created = True
    return sdir, created


def _extra_flags(unit: Path, msvc: bool):
    if unit.name == 'Fight.cpp' and 'Deform.hpp' not in unit.read_text(encoding='utf-8', errors='replace'):
        return ['/FI', 'Deform.hpp'] if msvc else ['-include', 'Deform.hpp']
    return []


def build(root: Path, source: str, main_file='combat_lab.cpp') -> Path:
    root = root.resolve()
    engine = root / 'engine'
    private = root / 'unreal/Source/FightClub/Private'
    support = root / 'tools/support.py'
    surfaces = [root / 'assets' / (name + '.surface') for name in ('grappler', 'striker')]
    cache = root / '.build/native'
    cache.mkdir(parents=True, exist_ok=True)

    args, flags, msvc, is_clang, tid, shared_id, new_tc = _toolchain(cache, engine, private)
    directory = cache / tid
    units, sim = _units(root, main_file)
    tracked = _tracked(root, units, sim, support, surfaces)
    hasher = _Hasher(cache / 'stat-cache.json')

    def snapshot():
        return _key(source, [[str(p), hasher(p)] for p in tracked])

    identity = snapshot()
    bin_name = Path(main_file).stem + ('.exe' if os.name == 'nt' else '')
    binary = directory / identity / bin_name
    if binary.is_file():
        return binary

    with (cache / 'build.lock').open('a+b') as lock:
        _lock(lock)
        hasher = _Hasher(cache / 'stat-cache.json')
        units, sim = _units(root, main_file)
        tracked = _tracked(root, units, sim, support, surfaces)
        identity = snapshot()
        binary = directory / identity / bin_name
        if binary.is_file():
            hasher.save()
            return binary

        directory.mkdir(parents=True, exist_ok=True)
        manifests_dir = directory / 'manifests'
        manifests_dir.mkdir(exist_ok=True)
        support_dir, created_support = _ensure_support(cache, support, surfaces, hasher)
        try:
            pch_key = _pch_key(flags, msvc)
            dsig = _dir_sig(engine, private, root / 'tools')
            ext = '.obj' if msvc else '.o'
            support_hdr = (support_dir / 'support_mesh.h').resolve()
            support_token = '<support>/support_mesh.h'

            listing = _dir_names(engine, private)
            tool_names = _dir_names(root / 'tools')
            resolved = [None] * len(units)
            misses = []
            for idx, unit in enumerate(units):
                uhash = hasher(unit)
                extra = _extra_flags(unit, msvc)
                mkey = _key(unit.name, uhash, pch_key, dsig, extra)
                mpath = manifests_dir / (unit.stem + '-' + mkey + '.json')
                entries = _read_json(mpath, [])
                hit_obj = None
                for entry in entries:
                    obj = directory / entry['obj']
                    if not obj.is_file():
                        continue
                    ok = True
                    for dep_str, dep_hash in entry['deps']:
                        dep = support_hdr if dep_str == support_token else Path(dep_str)
                        if not dep.is_file() or hasher(dep) != dep_hash:
                            ok = False
                            break
                    if ok:
                        hit_obj = obj
                        break
                if hit_obj is not None:
                    resolved[idx] = hit_obj
                else:
                    misses.append((idx, unit, uhash, extra, mpath, entries))

            with tempfile.TemporaryDirectory(dir=directory) as tmp:
                tmp = Path(tmp)
                pending_objs = []
                pending_manifests = []
                compiled = []
                shared = _Shared(root, shared_id, support_hdr, support_token) if misses else None

                def shared_key(unit, uhash, extra):
                    return _key(unit.name, uhash, pch_key, listing, tool_names if unit.parent.name == 'tools' else None, extra)

                remaining = []
                for item in misses:
                    idx, unit, uhash, extra, mpath, entries = item
                    dest = tmp / f'{idx}-{unit.stem}{ext}'
                    deps = shared.fetch(shared_key(unit, uhash, extra), hasher, dest)
                    if deps is None:
                        remaining.append(item)
                        continue
                    obj_name = f'{unit.stem}-{_key(uhash, pch_key, extra, deps)}{ext}'
                    resolved[idx] = dest
                    pending_objs.append((dest, directory / obj_name))
                    pending_manifests.append((mpath, entries, {'obj': obj_name, 'deps': deps}))
                misses = remaining
                pch_args = _ensure_pch(directory, args[0], flags, is_clang, msvc) if misses else []
                unit_args = [*args, ('/I' if msvc else '-I') + str(support_dir), *pch_args]

                def dep_id(p: Path) -> str:
                    return support_token if p == support_hdr else str(p)

                def compile_one(item):
                    idx, unit, uhash, extra, mpath, entries = item
                    dest = tmp / f'{idx}-{unit.stem}{ext}'
                    cmd = [*unit_args, *extra]
                    if msvc:
                        res = subprocess.run([*cmd, '/showIncludes', '/c', '/Fo' + str(dest), str(unit)],
                                             cwd=tmp, stdout=subprocess.PIPE, stderr=subprocess.STDOUT)
                        if res.returncode:
                            sys.stderr.buffer.write(res.stdout)
                            res.check_returncode()
                        raw_out = res.stdout.decode('utf-8', errors='replace')
                        deps = []
                        for line in raw_out.splitlines():
                            if line.startswith('Note: including file:'):
                                p = Path(line.split(':', 2)[2].strip()).resolve()
                                if p.is_file():
                                    deps.append(p)
                        if not deps:
                            expanded = subprocess.check_output([*cmd, '/E', str(unit)], cwd=tmp)
                            okey = hashlib.sha256(expanded).hexdigest()[:24]
                            return idx, dest, directory / f'{unit.stem}-{okey}{ext}', None
                        dep_pairs = sorted({(dep_id(p), hashlib.sha256(p.read_bytes()).hexdigest()) for p in deps})
                    else:
                        depfile = tmp / f'{idx}-{unit.stem}.d'
                        subprocess.run([*cmd, '-MMD', '-MF', str(depfile), '-c', '-o', str(dest), str(unit)],
                                       cwd=tmp, check=True)
                        raw_deps = _parse_depfile(depfile.read_text(encoding='utf-8', errors='replace'))
                        dep_set = set()
                        unit_res = unit.resolve()
                        for d in raw_deps:
                            p = Path(d)
                            p = (p if p.is_absolute() else tmp / p).resolve()
                            if p.is_file() and p != unit_res:
                                dep_set.add(p)
                        dep_pairs = sorted((dep_id(p), hashlib.sha256(p.read_bytes()).hexdigest()) for p in dep_set)
                    okey = _key(uhash, pch_key, extra, dep_pairs)
                    obj_name = f'{unit.stem}-{okey}{ext}'
                    return idx, dest, directory / obj_name, (mpath, entries, {'obj': obj_name, 'deps': dep_pairs})

                if len(misses) == 1:
                    results = [compile_one(misses[0])]
                elif misses:
                    jobs_env = os.environ.get('COMBATE_NATIVE_JOBS')
                    max_workers = max(1, int(jobs_env)) if jobs_env else min(len(misses), os.cpu_count() or 1)
                    with ThreadPoolExecutor(max_workers=max_workers) as pool:
                        results = list(pool.map(compile_one, misses))
                else:
                    results = []

                keys = {idx: shared_key(unit, uhash, extra) for idx, unit, uhash, extra, *_ in misses}
                for idx, dest, obj_path, manifest_update in results:
                    resolved[idx] = dest
                    pending_objs.append((dest, obj_path))
                    if manifest_update:
                        pending_manifests.append(manifest_update)
                        compiled.append((keys[idx], obj_path, manifest_update[2]['deps']))

                staged = tmp / bin_name
                link_out = ['/nologo', '/Fe:' + str(staged)] if msvc else ['-o', str(staged)]
                subprocess.run([args[0], *(str(o) for o in resolved), *link_out], cwd=tmp, check=True)

                verify_hasher = _Hasher(cache / 'stat-cache.json')
                verify_units, verify_sim = _units(root, main_file)
                verify_tracked = _tracked(root, verify_units, verify_sim, support, surfaces)
                verify_id = _key(source, [[str(p), verify_hasher(p)] for p in verify_tracked])
                if verify_id != identity:
                    raise ValueError('Simulation changed during compilation')

                for dest, obj_path in pending_objs:
                    dest.replace(obj_path)
                for key, obj_path, deps in compiled:
                    shared.publish(key, obj_path, deps)
                if compiled:
                    shared.prune()
                for mpath, entries, new_entry in pending_manifests:
                    updated = [e for e in entries if e.get('obj') != new_entry['obj']]
                    updated.insert(0, new_entry)
                    _write_json(mpath, updated[:16])
                binary.parent.mkdir(exist_ok=True)
                staged.replace(binary)
                if new_tc:
                    _write_json(*new_tc)
                verify_hasher.save()
        except Exception:
            if created_support:
                shutil.rmtree(support_dir, ignore_errors=True)
            raise
        return binary
