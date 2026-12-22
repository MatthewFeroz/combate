#!/usr/bin/env python3
"""Boat.dev Linux VM orchestration & parallel fleet debugging CLI for Combate.

Makes parallel development and Minecraft-style debugging on boat.dev Ubuntu VMs effortless:
  - `up`:     Provision a Boat VM, push repo, install Linux deps & build native/headless targets
  - `sync`:   Fast incremental sync + rebuild on an existing Boat VM
  - `play`:   Launch Combate on the Boat VM's 60fps virtual desktop with F3 HUD + live RCON
  - `rcon`:   Send Minecraft-style /commands to a running Combate instance inside a Boat VM
  - `render`: Headless EGL offscreen screenshot/multi-angle capture inside a Boat VM -> local PNG
  - `sweep`:  Fan out sharded simulation sweeps across N parallel Boat VMs (forking if source given)
  - `list`:   List Combate-labeled Boat sandboxes
  - `clean`:  Delete Combate-labeled Boat sandboxes safely
"""
import argparse
from concurrent.futures import ThreadPoolExecutor, as_completed
import json
import os
from pathlib import Path
import shutil
import subprocess
import sys
import time

ROOT = Path(__file__).resolve().parent.parent
REMOTE_DIR = "/home/user/combate"


def find_boat() -> str:
    for candidate in (shutil.which("boat"), str(Path.home() / ".local/bin/boat")):
        if candidate and Path(candidate).is_file():
            return candidate
    raise SystemExit("boat CLI not found. Install from https://boat.dev or add ~/.local/bin to PATH.")


BOAT = find_boat()


def run_boat(args, check=True, capture=True, timeout=None):
    cmd = [BOAT, *args]
    res = subprocess.run(cmd, text=True, capture_output=capture, timeout=timeout)
    if check and res.returncode != 0:
        err = (res.stderr or "") + (res.stdout or "")
        raise RuntimeError(f"boat {' '.join(args)} failed (rc={res.returncode}):\n{err.strip()}")
    return res


def parse_json_last(text: str, required_key: str = ""):
    lines = [ln.strip() for ln in text.splitlines() if ln.strip()]
    for ln in reversed(lines):
        try:
            obj = json.loads(ln)
            if isinstance(obj, dict) and (not required_key or required_key in obj):
                return obj
        except json.JSONDecodeError:
            continue
    return json.loads(text)


def wait_ready(sandbox_id: str, timeout_s: int = 180):
    deadline = time.time() + timeout_s
    while time.time() < deadline:
        res = run_boat(["info", "--json", sandbox_id], check=False)
        if res.returncode == 0 and res.stdout.strip():
            info = parse_json_last(res.stdout)
            sb = info.get("sandbox", info) if isinstance(info, dict) else {}
            state = sb.get("state") or sb.get("status") or ""
            if state in ("idle", "running", "ready", "busy"):
                return sb
            if state in ("failed", "error", "deleted"):
                raise RuntimeError(f"Sandbox {sandbox_id} entered state {state}: {sb}")
        time.sleep(1)
    raise RuntimeError(f"Timed out waiting for sandbox {sandbox_id} to be ready")


def sync_repo(sandbox_id: str, include_assets: bool = True):
    import tempfile
    paths = ["Makefile", "engine", "linux", "tools", "docs"]
    if include_assets:
        paths += ["vendor", "assets"]
    existing = [p for p in paths if (ROOT / p).exists()]
    with tempfile.NamedTemporaryFile(suffix=".tar.gz", delete=False) as tmp:
        tar_path = tmp.name
    try:
        subprocess.run(["tar", "-czf", tar_path, "-C", str(ROOT), *existing], check=True)
        size_mb = os.path.getsize(tar_path) / (1024 * 1024)
        mode_lbl = "full" if include_assets else "code-only"
        print(f"[boat_dev] Uploading {mode_lbl} bundle ({size_mb:.2f} MB) to {sandbox_id}:{REMOTE_DIR} ...", flush=True)
        run_boat(["files", "put", sandbox_id, tar_path, "/tmp/combate_sync.tar.gz"], capture=False)
        exec_remote(
            sandbox_id,
            f"mkdir -p {REMOTE_DIR} && tar -xzf /tmp/combate_sync.tar.gz -C {REMOTE_DIR} && rm -f /tmp/combate_sync.tar.gz",
            stream=False,
            timeout_s=60,
        )
    finally:
        try:
            os.unlink(tar_path)
        except OSError:
            pass


def exec_remote(sandbox_id: str, script: str, stream: bool = True, timeout_s: int = 300):
    args = ["exec", "--timeout", str(timeout_s)]
    if stream:
        args.append("--stream")
    args += [sandbox_id, "--", "bash", "-lc", script]
    return run_boat(args, capture=not stream)


def get_desktop_url(sandbox_id: str) -> str:
    res = run_boat(["desktop", "--json", sandbox_id], check=False)
    if res.returncode == 0 and res.stdout.strip():
        try:
            obj = parse_json_last(res.stdout)
            return obj.get("url") or obj.get("desktopUrl") or ""
        except Exception:
            return res.stdout.strip()
    return ""


def cmd_up(args):
    create_args = [
        "new", "--json",
        "--type", args.type,
        "--name", args.name,
        "--label", "app=combate",
        "--label", f"role={args.role}",
    ]
    if args.ttl:
        create_args += ["--ttl", str(args.ttl)]
    print(f"[boat_dev] Creating Boat Linux VM ({args.type}, name={args.name}) ...", flush=True)
    res = run_boat(create_args)
    data = parse_json_last(res.stdout)
    sid = data.get("id") or data.get("sandboxId") or data.get("sandbox", {}).get("id")
    if not sid:
        raise RuntimeError(f"Could not parse sandbox ID from: {res.stdout}")
    print(f"[boat_dev] Created sandbox: {sid} — waiting for ready...", flush=True)
    wait_ready(sid)
    sync_repo(sid)
    print(f"[boat_dev] Bootstrapping Linux toolchain & building Combate on {sid} ...", flush=True)
    exec_remote(sid, f"cd {REMOTE_DIR} && bash tools/boat_setup.sh", stream=True)
    desk_url = get_desktop_url(sid)
    print("\n=== Combate Boat VM Ready ===")
    print(f"Sandbox ID : {sid}")
    if desk_url:
        print(f"Desktop URL: {desk_url}")
    print(f"Live Play  : python3 tools/boat_dev.py play {sid} --f3 --hitboxes")
    print(f"RCON Cmd   : python3 tools/boat_dev.py rcon {sid} '/state json'")
    print(f"Headless   : python3 tools/boat_dev.py render {sid} --study 6 --ticks 20 --f3 --hitboxes --out kick.png")
    print(f"SSH        : boat ssh {sid}")
    return sid


def cmd_sync(args):
    sync_repo(args.sandbox, include_assets=args.with_assets)
    exec_remote(args.sandbox, f"cd {REMOTE_DIR} && make -j$(nproc) debug linux render .build/frame_data && dist/combate-debug test", stream=True)


def cmd_play(args):
    flags = ["--f3"] if args.f3 else []
    if args.hitboxes:
        flags.append("--hitboxes")
    if args.grid:
        flags.append("--grid")
    if args.clay:
        flags.append("--clay")
    if args.fast:
        flags.append("--fast")
    if args.study:
        flags += ["--study", str(args.study)]
    else:
        flags.append("--training")
    if args.gap:
        flags += ["--gap", str(args.gap)]
    if args.rcon:
        flags += ["--rcon", str(args.rcon)]
    if args.extra:
        flags.append(args.extra)
    flag_str = " ".join(flags)
    launch_sh = f"""
set -e
cd {REMOTE_DIR}
pkill -x combate-linux 2>/dev/null || true
DISP=""
for d in :0 :1 :10 :99; do
    if xdpyinfo -display "$d" >/dev/null 2>&1; then DISP="$d"; break; fi
done
if [ -z "$DISP" ]; then
    setsid Xvfb :99 -screen 0 1280x720x24 >/tmp/combate-xvfb.log 2>&1 </dev/null &
    sleep 1
    DISP=":99"
fi
echo "Launching Combate on DISPLAY=$DISP with flags: {flag_str}"
DISPLAY="$DISP" setsid ./dist/combate-linux {flag_str} >/tmp/combate-linux.log 2>&1 </dev/null &
sleep 1
pgrep -ax combate-linux || (cat /tmp/combate-linux.log; exit 1)
"""
    exec_remote(args.sandbox, launch_sh, stream=True)
    desk_url = get_desktop_url(args.sandbox)
    if desk_url:
        print(f"[boat_dev] Virtual Desktop: {desk_url}")
    if args.rcon:
        print(f"[boat_dev] RCON active on port {args.rcon}. Try:")
        print(f"  python3 tools/boat_dev.py rcon {args.sandbox} '/state json'")
        print(f"  python3 tools/boat_dev.py rcon {args.sandbox} '/tick freeze' '/input p1 forward+kick 1' '/tick step 20'")


def cmd_rcon(args):
    cmds = " ".join(json.dumps(c) for c in args.commands)
    script = f"cd {REMOTE_DIR} && python3 tools/rcon.py --port {args.port} {cmds}"
    exec_remote(args.sandbox, script, stream=True)


def cmd_render(args):
    remote_out = f"/tmp/combate_render_{int(time.time())}.png"
    flags = ["--out", remote_out, "--width", str(args.width), "--height", str(args.height), "--ticks", str(args.ticks)]
    if args.study:
        flags += ["--study", str(args.study)]
    if args.gap:
        flags += ["--gap", str(args.gap)]
    if args.f3:
        flags.append("--f3")
    if args.hitboxes:
        flags.append("--hitboxes")
    if args.grid:
        flags.append("--grid")
    if args.clay:
        flags.append("--clay")
    if args.stop:
        flags.append("--stop")
    if args.angles:
        flags += ["--angles", args.angles]
    for ex in args.exec_cmd or []:
        flags += ["--exec", json.dumps(ex)]
    flag_str = " ".join(flags)
    exec_remote(args.sandbox, f"cd {REMOTE_DIR} && ./dist/combate-render {flag_str}", stream=True)

    out_path = Path(args.out).resolve()
    out_path.parent.mkdir(parents=True, exist_ok=True)
    if args.angles:
        stem = remote_out[:-4]
        for deg in args.angles.split(","):
            d = int(float(deg.strip()))
            rfile = f"{stem}_az{d}.png"
            lfile = out_path.with_name(f"{out_path.stem}_az{d}{out_path.suffix}")
            run_boat(["files", "get", args.sandbox, rfile, str(lfile)], capture=False)
            print(f"[boat_dev] Downloaded {lfile}")
    else:
        run_boat(["files", "get", args.sandbox, remote_out, str(out_path)], capture=False)
        print(f"[boat_dev] Downloaded {out_path}")


def cmd_sweep(args):
    workers = args.workers
    created = []
    try:
        if args.source:
            print(f"[boat_dev] Stopping source {args.source} to snapshot for {workers} parallel forks...", flush=True)
            run_boat(["stop", args.source], check=False)
            time.sleep(2)
            for k in range(workers):
                res = run_boat(["fork", "--json", "--wait", "--no-snapshots", "--ttl", "1800",
                                "--label", "app=combate", "--label", "role=sweep-worker", args.source])
                data = parse_json_last(res.stdout)
                sid = data.get("id") or data.get("sandboxId") or data.get("sandbox", {}).get("id")
                created.append(sid)
                print(f"[boat_dev] Forked worker {k}/{workers}: {sid}", flush=True)
        else:
            # Create workers in parallel and run setup
            def make_one(k):
                res = run_boat(["new", "--json", "--type", args.type, "--no-snapshots", "--ttl", "1800",
                                "--name", f"combate-sweep-{k}", "--label", "app=combate", "--label", "role=sweep-worker"])
                data = parse_json_last(res.stdout)
                sid = data.get("id") or data.get("sandboxId") or data.get("sandbox", {}).get("id")
                wait_ready(sid)
                sync_repo(sid)
                exec_remote(sid, f"cd {REMOTE_DIR} && make -j$(nproc) debug", stream=False)
                return sid

            with ThreadPoolExecutor(max_workers=workers) as ex:
                futs = [ex.submit(make_one, k) for k in range(workers)]
                for f in as_completed(futs):
                    created.append(f.result())

        print(f"[boat_dev] Running sharded sweep across {len(created)} Boat Linux VMs in parallel...", flush=True)
        t0 = time.time()
        results = []

        def run_shard(k, sid):
            res = exec_remote(
                sid,
                f"cd {REMOTE_DIR} && ./dist/combate-debug sweep --shard {k}/{len(created)} --min-gap {args.min_gap} --max-gap {args.max_gap}",
                stream=False,
            )
            payload = res.stdout
            try:
                env = parse_json_last(payload)
                if isinstance(env, dict) and isinstance(env.get("stdout"), str):
                    payload = env["stdout"]
            except Exception:
                pass
            if not payload.strip() or '"cases"' not in payload:
                raise RuntimeError(f"Sweep shard {k} on {sid} returned unexpected output:\nstdout={res.stdout}\nstderr={res.stderr}")
            return k, sid, parse_json_last(payload, "cases")

        with ThreadPoolExecutor(max_workers=len(created)) as ex:
            futs = [ex.submit(run_shard, k, sid) for k, sid in enumerate(created)]
            for f in as_completed(futs):
                results.append(f.result())

        wall_s = time.time() - t0
        results.sort(key=lambda x: x[0])
        tot_cases = sum(r[2]["cases"] for r in results)
        tot_ticks = sum(r[2]["ticks"] for r in results)
        tot_err = sum(r[2]["errors"] for r in results)
        agg_hash = 0
        for k, sid, obj in results:
            agg_hash ^= int(obj["hash"], 16)
            print(f"  shard {obj['shard']} ({sid}): {obj['cases']} cases, {obj['ticks']} ticks in {obj['ms']:.1f} ms ({obj['tps']:.0f} TPS) hash={obj['hash']}")
        print(f"=== Fleet Sweep Complete: {tot_cases} cases / {tot_ticks} ticks across {len(created)} VMs in {wall_s:.2f}s wall | errors={tot_err} | xor_hash={agg_hash:016x} ===")
        if tot_err:
            sys.exit(1)
    finally:
        if not args.keep:
            for sid in created:
                print(f"[boat_dev] Cleaning up sweep worker {sid} ...", flush=True)
                run_boat(["delete", "--yes", sid], check=False)


def cmd_list(_args):
    run_boat(["list", "--label", "app=combate"], capture=False)


def cmd_clean(_args):
    run_boat(["delete", "--yes", "--label", "app=combate"], capture=False, check=False)


def main():
    p = argparse.ArgumentParser(description="Combate boat.dev Linux VM & parallel debugging orchestrator")
    sub = p.add_subparsers(dest="cmd", required=True)

    p_up = sub.add_parser("up", help="Create & bootstrap a Combate Linux VM on boat.dev")
    p_up.add_argument("--name", default="combate-dev")
    p_up.add_argument("--type", default="default", choices=("small", "default", "large", "xlarge"))
    p_up.add_argument("--role", default="dev")
    p_up.add_argument("--ttl", type=int, default=3600)
    p_up.set_defaults(func=cmd_up)

    p_sync = sub.add_parser("sync", help="Push local changes & incrementally rebuild on a Boat VM")
    p_sync.add_argument("sandbox")
    p_sync.add_argument("--with-assets", action="store_true", help="Also re-upload assets/ and vendor/ (~11 MB)")
    p_sync.set_defaults(func=cmd_sync)

    p_play = sub.add_parser("play", help="Launch Combate on the Boat VM 60fps virtual desktop with F3 + RCON")
    p_play.add_argument("sandbox")
    p_play.add_argument("--study", type=int, default=0)
    p_play.add_argument("--gap", type=float, default=0)
    p_play.add_argument("--f3", action="store_true", default=True)
    p_play.add_argument("--no-f3", dest="f3", action="store_false")
    p_play.add_argument("--hitboxes", action="store_true")
    p_play.add_argument("--grid", action="store_true")
    p_play.add_argument("--clay", action="store_true")
    p_play.add_argument("--fast", action="store_true", default=True)
    p_play.add_argument("--rcon", type=int, default=25575)
    p_play.add_argument("--extra", default="")
    p_play.set_defaults(func=cmd_play)

    p_rcon = sub.add_parser("rcon", help="Send live Minecraft-style /commands to a running Combate VM")
    p_rcon.add_argument("sandbox")
    p_rcon.add_argument("--port", type=int, default=25575)
    p_rcon.add_argument("commands", nargs="+")
    p_rcon.set_defaults(func=cmd_rcon)

    p_ren = sub.add_parser("render", help="Render headless EGL PNG(s) inside a Boat VM and download locally")
    p_ren.add_argument("sandbox")
    p_ren.add_argument("--out", required=True)
    p_ren.add_argument("--width", type=int, default=1280)
    p_ren.add_argument("--height", type=int, default=720)
    p_ren.add_argument("--study", type=int, default=0)
    p_ren.add_argument("--gap", type=float, default=0)
    p_ren.add_argument("--ticks", type=int, default=0)
    p_ren.add_argument("--f3", action="store_true")
    p_ren.add_argument("--hitboxes", action="store_true")
    p_ren.add_argument("--grid", action="store_true")
    p_ren.add_argument("--clay", action="store_true")
    p_ren.add_argument("--stop", action="store_true")
    p_ren.add_argument("--angles", default="")
    p_ren.add_argument("--exec", dest="exec_cmd", action="append")
    p_ren.set_defaults(func=cmd_render)

    p_sw = sub.add_parser("sweep", help="Fan out sharded simulation sweeps across parallel Boat Linux VMs")
    p_sw.add_argument("--workers", type=int, default=2)
    p_sw.add_argument("--source", default="", help="Existing bootstrapped sandbox ID to fork from")
    p_sw.add_argument("--type", default="small", choices=("small", "default", "large", "xlarge"))
    p_sw.add_argument("--min-gap", type=int, default=62)
    p_sw.add_argument("--max-gap", type=int, default=190)
    p_sw.add_argument("--keep", action="store_true", help="Keep worker sandboxes instead of deleting")
    p_sw.set_defaults(func=cmd_sweep)

    p_ls = sub.add_parser("list", help="List Combate Boat sandboxes")
    p_ls.set_defaults(func=cmd_list)

    p_cl = sub.add_parser("clean", help="Delete all Combate-labeled Boat sandboxes")
    p_cl.set_defaults(func=cmd_clean)

    args = p.parse_args()
    args.func(args)


if __name__ == "__main__":
    main()
