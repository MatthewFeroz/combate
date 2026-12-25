"""Manage a resident headless Unreal inspect worker for sub-second fitted surface checks."""

import argparse
import json
import os
from pathlib import Path
import secrets
import shutil
import signal
import subprocess
import sys
import time

ROOT = Path(__file__).resolve().parents[1]
ENGINE = Path(os.environ.get('UE_ROOT', '/Users/Shared/Epic Games/UE_5.9')) / 'Engine'
MAC = sys.platform == 'darwin'
BASE_DIR = ROOT / '.build/inspect-server'


def target_binary(editor: bool, app: Path | None) -> tuple[str, Path, list[str]]:
    if editor:
        rel = 'Mac/UnrealEditor.app/Contents/MacOS/UnrealEditor' if MAC else 'Win64/UnrealEditor.exe'
        binary = (ENGINE / 'Binaries' / rel).resolve()
        cmd = [str(binary), str(ROOT / 'unreal/FightClub.uproject'), '-game']
        dylib = ROOT / 'unreal/Binaries/Mac/libUnrealEditor-FightClub.dylib'
        sig_path = dylib if dylib.is_file() else binary
        return 'editor', sig_path, cmd
    resolved = (app or (ROOT / ('dist/Current/FightClub.app' if MAC else 'dist/Current/FightClub.exe'))).resolve()
    binary = resolved / 'Contents/MacOS/FightClub' if resolved.suffix == '.app' else resolved
    return 'app', binary, [str(binary)]


def binary_sig(path: Path) -> dict:
    st = path.stat()
    return {'path': str(path), 'size': st.st_size, 'mtime_ns': st.st_mtime_ns}


def slot_dir(kind: str) -> Path:
    return BASE_DIR / kind


def pid_alive(pid: int) -> bool:
    if pid <= 0:
        return False
    try:
        os.kill(pid, 0)
        return True
    except OSError:
        return False


def owned(pid: int, sdir: Path) -> bool:
    try:
        command = subprocess.run(['ps', '-ww', '-p', str(pid), '-o', 'command='], capture_output=True, text=True).stdout
    except OSError:
        return False
    return f' -InspectDaemon={sdir.as_posix()} ' in command


def read_meta(kind: str) -> dict | None:
    meta_path = slot_dir(kind) / 'server.json'
    if not meta_path.is_file():
        return None
    try:
        return json.loads(meta_path.read_text(encoding='utf-8'))
    except (OSError, ValueError):
        return None


def is_matching_alive(editor: bool, app: Path | None) -> tuple[dict | None, Path | None]:
    kind, sig_path, _ = target_binary(editor, app)
    if not sig_path.is_file():
        return None, None
    meta = read_meta(kind)
    if not meta:
        return None, None
    if not pid_alive(int(meta.get('pid', 0))):
        return None, None
    sdir = slot_dir(kind)
    if not (sdir / 'ready').is_file():
        return None, None
    if meta.get('sig') != binary_sig(sig_path):
        return None, None
    return meta, sdir


def stop_kind(kind: str, quiet: bool = False) -> bool:
    sdir = slot_dir(kind)
    meta = read_meta(kind)
    if not meta:
        if not quiet:
            print(f'No resident inspect server running for {kind}.')
        return False
    pid = int(meta.get('pid', 0))
    stop_file = sdir / 'stop'
    if pid_alive(pid):
        try:
            stop_file.write_text('stop\n', encoding='utf-8')
        except OSError:
            pass
        deadline = time.monotonic() + 5.0
        while time.monotonic() < deadline and pid_alive(pid):
            time.sleep(0.05)
        if owned(pid, sdir):
            try:
                os.kill(pid, signal.SIGKILL)
            except OSError:
                pass
            time.sleep(0.3)
    shutil.rmtree(sdir, ignore_errors=True)
    if not quiet:
        print(f'Stopped resident inspect server ({kind}, pid {pid}).')
    return True


def start_server(editor: bool, app: Path | None, idle_seconds: int = 900, wait_timeout: float = 90.0) -> dict:
    kind, sig_path, base_cmd = target_binary(editor, app)
    if not sig_path.is_file():
        raise ValueError(f'No target binary at {sig_path}')
    existing, _ = is_matching_alive(editor, app)
    if existing:
        print(f"Resident inspect server ({kind}) already warm (pid {existing['pid']}).")
        return existing
    stop_kind(kind, quiet=True)
    sdir = slot_dir(kind)
    (sdir / 'requests').mkdir(parents=True, exist_ok=True)
    (sdir / 'responses').mkdir(parents=True, exist_ok=True)
    user_dir = sdir / 'user'
    (user_dir / 'Saved/Captures').mkdir(parents=True, exist_ok=True)
    log_path = sdir / 'daemon.log'
    cmd = [
        *base_cmd,
        '-notraceserver', '-NoAnalytics', '-NoSendUnattendedBugReports', '-NoSplash', '-NoLLM',
        *(('-ansimalloc',) if MAC else ()),
        f'-UserDir={user_dir}/',
        f'-abslog={log_path}',
        '-NoSound', '-IsolatedCaptures', '-nullrhi', '-unattended', '-nop4',
        '-StudyCloth',
        f'-InspectDaemon={sdir.as_posix()}',
        f'-DaemonIdle={idle_seconds}',
    ]
    started = time.monotonic()
    proc = subprocess.Popen(
        cmd,
        cwd=ROOT / 'unreal',
        stdin=subprocess.DEVNULL,
        stdout=subprocess.DEVNULL,
        stderr=subprocess.DEVNULL,
        start_new_session=True,
    )
    try:
        ready = sdir / 'ready'
        deadline = started + wait_timeout
        while time.monotonic() < deadline:
            if ready.is_file():
                meta = {
                    'kind': kind,
                    'pid': proc.pid,
                    'sig': binary_sig(sig_path),
                    'started_at': time.time(),
                    'idle_seconds': idle_seconds,
                    'boot_seconds': round(time.monotonic() - started, 2),
                    'dir': str(sdir),
                }
                (sdir / 'server.json').write_text(json.dumps(meta, indent=2) + '\n', encoding='utf-8')
                print(f"Resident inspect server ({kind}) ready in {meta['boot_seconds']:.2f}s (pid {proc.pid}, idle TTL {idle_seconds}s).")
                return meta
            if proc.poll() is not None:
                tail = log_path.read_text(errors='replace')[-1200:] if log_path.is_file() else ''
                shutil.rmtree(sdir, ignore_errors=True)
                raise ValueError(f'Inspect server exited ({proc.returncode}) before becoming ready.\n{tail}')
            time.sleep(0.05)
        raise ValueError(f'Timed out waiting {wait_timeout:.0f}s for resident inspect server to boot.')
    except BaseException:
        proc.kill()
        proc.wait()
        raise


def dispatch(sdir: Path, pid: int, items: list[tuple[Path, Path]], *,
             first: int = -1, last: int = -1, resimulate: bool = False,
             study_cloth: bool = False, study_rig: bool = False,
             garment_poses: bool = False, timeout: float = 180.0) -> float:
    job_id = f'{int(time.time() * 1000)}-{secrets.token_hex(4)}'
    lines = [
        f'id={job_id}',
        f'resimulate={int(bool(resimulate))}',
        f'study_cloth={int(bool(study_cloth))}',
        f'study_rig={int(bool(study_rig))}',
        f'garment_poses={int(bool(garment_poses))}',
        f'first={first}',
        f'last={last}',
    ]
    for cmb, stem in items:
        lines.append(f'item={cmb.resolve().as_posix()}\t{stem.resolve().as_posix()}')
    req_dir = sdir / 'requests'
    res_dir = sdir / 'responses'
    tmp_req = req_dir / f'.{job_id}.tmp'
    final_req = req_dir / f'{job_id}.req'
    done_path = res_dir / f'{job_id}.done'
    tmp_req.write_text('\n'.join(lines) + '\n', encoding='utf-8')
    tmp_req.replace(final_req)

    t0 = time.monotonic()
    deadline = t0 + timeout
    while time.monotonic() < deadline:
        if done_path.is_file():
            text = done_path.read_text(encoding='utf-8', errors='replace').strip()
            done_path.unlink(missing_ok=True)
            if text.startswith('OK'):
                return time.monotonic() - t0
            raise ValueError(f'Resident inspect job failed: {text}')
        if not pid_alive(pid):
            final_req.unlink(missing_ok=True)
            raise ValueError('Resident inspect server exited unexpectedly during job.')
        time.sleep(0.015)
    final_req.unlink(missing_ok=True)
    raise ValueError(f'Resident inspect job timed out after {timeout:.0f}s.')


def status_all():
    found = False
    for kind in ('editor', 'app'):
        meta = read_meta(kind)
        if not meta:
            continue
        found = True
        pid = int(meta.get('pid', 0))
        alive = pid_alive(pid)
        age = max(0.0, time.time() - float(meta.get('started_at', time.time())))
        sig_path = Path(meta['sig']['path'])
        stale = (not sig_path.is_file()) or (binary_sig(sig_path) != meta['sig'])
        state = 'warm' if (alive and not stale) else ('stale-binary' if alive else 'stopped')
        print(f"{kind:8s}  {state:12s}  pid={pid}  uptime={age:.0f}s  boot={meta.get('boot_seconds', '?')}s  binary={sig_path.name}")
    if not found:
        print('No resident inspect server running. Start one with: ./combate inspect-server start --editor')


def main():
    cli = argparse.ArgumentParser(description=__doc__)
    sub = cli.add_subparsers(dest='cmd', required=True)
    p_start = sub.add_parser('start', help='Start a resident headless Unreal inspect worker')
    grp = p_start.add_mutually_exclusive_group()
    grp.add_argument('--editor', action='store_true', help='Use local Development UnrealEditor module (recommended during code iteration)')
    grp.add_argument('--app', type=Path, help='Use a specific packaged .app/binary (default: dist/Current)')
    p_start.add_argument('--idle', type=int, default=900, help='Auto-exit after N idle seconds (default: 900)')
    p_stop = sub.add_parser('stop', help='Stop resident inspect worker(s)')
    p_stop.add_argument('--editor', action='store_true', help='Stop only the editor worker')
    p_stop.add_argument('--app', action='store_true', help='Stop only the packaged app worker')
    sub.add_parser('status', help='Show running inspect workers')
    args = cli.parse_args()
    if args.cmd == 'start':
        start_server(args.editor, args.app, idle_seconds=args.idle)
    elif args.cmd == 'stop':
        if args.editor:
            stop_kind('editor')
        elif args.app:
            stop_kind('app')
        else:
            stopped = any([stop_kind(kind, quiet=True) for kind in ('editor', 'app')])
            print('Stopped resident inspect server(s).' if stopped else 'No resident inspect server running.')
    else:
        status_all()


if __name__ == '__main__':
    try:
        main()
    except (OSError, ValueError, subprocess.SubprocessError) as err:
        raise SystemExit(f'Combate inspect-server failed — {err}')
