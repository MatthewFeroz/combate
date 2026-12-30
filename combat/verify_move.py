"""Check a move in memory, record with a CPU preview, or inspect the fitted result in Unreal."""

import argparse
from concurrent.futures import ThreadPoolExecutor
import csv
import itertools
import json
import math
import os
from pathlib import Path
import shutil
import subprocess
import sys
import time

import batch
import fit
import frames as frames_mod
import inspect_server
import moves
import triage
from instances import game_app

ROOT = batch.ROOT

JUMP_FIELDS = (
    ('elbow_mm', 'Lead elbow jump'),
    ('rear_elbow_mm', 'Rear elbow jump'),
    ('wrist_mm', 'Lead wrist jump'),
    ('rear_wrist_mm', 'Rear wrist jump'),
    ('knee_mm', 'Rear knee jump'),
    ('lead_knee_mm', 'Lead knee jump'),
    ('ankle_mm', 'Rear ankle jump'),
    ('lead_ankle_mm', 'Lead ankle jump'),
)
ANGLE_FIELDS = (
    ('flex_deg', 'Lead elbow bend'),
    ('rear_flex_deg', 'Rear elbow bend'),
    ('elbow_turn_deg', 'Elbow turn/tick'),
    ('wrist_turn_deg', 'Wrist turn/tick'),
    ('knee_turn_deg', 'Knee turn/tick'),
    ('ankle_turn_deg', 'Ankle turn/tick'),
)
GAP_FIELDS = (
    ('rear_leg_gap_mm', 'Min rear-leg gap'),
    ('rear_to_lead_mm', 'Min rear-to-lead gap'),
)

MOVE_ALIASES = {
    'hook': 'lead-hook',
    'lead_hook': 'lead-hook',
    'body_cross': 'body-cross',
    'low_kick': 'low-kick',
    'body_kick': 'body-kick',
    'push_kick': 'push-kick',
    'short_knee': 'short-knee',
    'shoulder_throw': 'shoulder-throw',
}
RELATED_PREFIXES = {
    'lead-hook': ('hook-',),
    'jab': ('jab-',),
    'push-kick': ('push-',),
    'clinch': ('clinch-',),
}


def available_moves(catalogued: dict) -> dict[str, list[str]]:
    by_move: dict[str, list[str]] = {}
    for name, (_, spec) in catalogued.items():
        if spec['family'] in ('move', 'move-grappler') and name.startswith('move-'):
            move = name[5:].rsplit('-', 1)[0]
            by_move.setdefault(move, []).append(name)
    return by_move


def resolve_drills(move: str, catalogued: dict, extra_drills: list[str], include_related: bool) -> tuple[str, list[str]]:
    canonical = MOVE_ALIASES.get(move.lower(), move.lower())
    by_move = available_moves(catalogued)
    if canonical not in by_move:
        raise ValueError(f"Unknown move {move!r}. Choose from: {', '.join(sorted(by_move))}")
    drills = list(by_move[canonical])
    if include_related:
        prefixes = RELATED_PREFIXES.get(canonical, ())
        for name in catalogued:
            if name not in drills and any(name.startswith(p) for p in prefixes):
                drills.append(name)
    for d in extra_drills:
        if d not in catalogued:
            raise ValueError(f'Unknown drill {d!r}')
        if d not in drills:
            drills.append(d)
    return canonical, drills


def build_trials(drills: list[str], catalogued: dict, mirrors: bool, quick: bool) -> list[dict]:
    trials = []
    for name in drills:
        ticks, spec = catalogued[name]
        grappler_only = spec['family'].endswith('-grappler')
        if quick:
            combos = [(0, 1, 0)] if grappler_only else [(0, 1, 0), (1, 0, 0)]
            for player, rival, slot in combos:
                trials.append(dict(
                    key=batch.trial_key(name, 0, player, rival, slot),
                    name=name, seed=0, ticks=ticks, player=player, slot=slot, rival=rival, drill=spec,
                ))
            continue
        players = (0,) if grappler_only else (0, 1)
        for player, slot in itertools.product(players, (0, 1)):
            rivals = (1 - player, player) if mirrors else (1 - player,)
            for rival in rivals:
                trials.append(dict(
                    key=batch.trial_key(name, 0, player, rival, slot),
                    name=name, seed=0, ticks=ticks, player=player, slot=slot, rival=rival, drill=spec,
                ))
    return trials


def summarize_rows(rows: list[dict]) -> dict:
    peaks = {}
    for field, _ in (*JUMP_FIELDS, *ANGLE_FIELDS):
        best = max(rows, key=lambda r: float(r[field]))
        peaks[field] = {'value': float(best[field]), 'case': best['case']}
    for field, _ in GAP_FIELDS:
        best = min(rows, key=lambda r: float(r[field]))
        peaks[field] = {'value': float(best[field]), 'case': best['case']}
    failures = [r for r in rows if r.get('errors')]
    return {
        'trials': len(rows),
        'ticks': sum(int(r['ticks']) for r in rows),
        'failed': len(failures),
        'failures': [{'case': r['case'], 'errors': r['errors'], 'events': r.get('events', '')} for r in failures],
        'peaks': peaks,
    }


def locate_worst_jumps(folder: Path, rows: list[dict], threshold_mm: float = 65.0) -> list[dict]:
    """Scan recorded per-tick CSVs to pinpoint exact tick, fighter, bone jump and shoulder/pelvis context."""
    hits = []
    part = folder / 'part-1'
    trace_fields = ('elbow_mm', 'rear_elbow_mm', 'wrist_mm', 'rear_wrist_mm',
                    'knee_mm', 'lead_knee_mm', 'ankle_mm', 'lead_ankle_mm')
    for row in rows:
        csv_path = part / (row['case'] + '.csv')
        if not csv_path.is_file():
            continue
        best_val = 0.0
        best_hit = None
        with csv_path.open(encoding='utf-8', newline='') as fh:
            for r in csv.DictReader(fh):
                for field in trace_fields:
                    v = float(r[field])
                    if v > best_val:
                        best_val = v
                        best_hit = {
                            'case': row['case'],
                            'tick': int(r['tick']),
                            'player': int(r['player']),
                            'move': r['move'],
                            'field': field,
                            'mm': round(v, 2),
                            'shoulder_mm': round(float(r['shoulder_mm']), 2),
                            'pelvis_mm': round(float(r['pelvis_mm']), 2),
                            'event': r.get('event', ''),
                        }
        if best_hit and best_hit['mm'] >= threshold_mm:
            hits.append(best_hit)
    hits.sort(key=lambda h: -h['mm'])
    return hits


def pick_keyframe_ticks(csv_path: Path, total_ticks: int, max_frames: int = 6) -> list[int]:
    """Pick informative ticks (start, windup, pre-impact, impact, follow-through, recovery) from a CSV trace."""
    event_ticks = []
    if csv_path.is_file():
        with csv_path.open(encoding='utf-8', newline='') as fh:
            for r in csv.DictReader(fh):
                if r.get('event'):
                    event_ticks.append(int(r['tick']))
    if event_ticks:
        anchor = event_ticks[0]
        candidates = [
            0,
            max(1, anchor // 2),
            max(1, anchor - 2),
            anchor,
            min(total_ticks, anchor + 4),
            min(total_ticks, anchor + 12),
        ]
    else:
        step = max(1, total_ticks // max(1, max_frames - 1))
        candidates = [min(total_ticks, i * step) for i in range(max_frames)]
    ordered = sorted({t for t in candidates if 0 <= t <= total_ticks})
    return ordered[:max_frames]


def make_contact_sheet(frames_dir: Path, ticks: list[int], out_png: Path) -> Path | None:
    ffmpeg = shutil.which('ffmpeg')
    if not ffmpeg:
        return None
    images = [frames_dir / f'{t:04d}.png' for t in ticks if (frames_dir / f'{t:04d}.png').is_file()]
    if not images:
        return None
    cols = min(3, len(images))
    rows_n = math.ceil(len(images) / cols)
    inputs = []
    filters = []
    for idx, img in enumerate(images):
        inputs.extend(['-i', str(img)])
        filters.append(f'[{idx}:v]scale=640:-1[s{idx}]')
    stack_in = ''.join(f'[s{i}]' for i in range(len(images)))
    filters.append(f'{stack_in}concat=n={len(images)}:v=1:a=0,tile={cols}x{rows_n}[out]')
    res = subprocess.run(
        [ffmpeg, '-y', '-loglevel', 'error', *inputs, '-filter_complex', ';'.join(filters),
         '-map', '[out]', '-frames:v', '1', str(out_png)],
        stdin=subprocess.DEVNULL, capture_output=True, text=True,
    )
    return out_png if res.returncode == 0 and out_png.is_file() else None


def record_local(binary: Path, source: str, version: int, trials: list[dict], out_dir: Path) -> list[dict]:
    out_dir.mkdir(parents=True, exist_ok=True)
    part_dir = out_dir / 'part-1'
    part_dir.mkdir(exist_ok=True)
    trials = [dict(t, part=1) for t in trials]
    manifest = dict(format=1, source=source, schema=version, parts=1, trials=trials)
    run = batch.digest(batch.canonical(manifest))
    batch.write(out_dir / 'plan.json', batch.canonical(manifest) + b'\n')
    models = tuple(p.read_bytes() for p in batch.RIGS)
    workers = min(len(trials), max(1, (os.cpu_count() or 4) // 2), 6,
                  max(1, int(os.environ.get('COMBATE_NATIVE_JOBS', 6))))
    chunks = [trials[i::workers] for i in range(workers) if trials[i::workers]]
    with ThreadPoolExecutor(max_workers=len(chunks)) as pool:
        list(pool.map(lambda chunk: batch.exercise(binary, chunk, part_dir, run, version, models), chunks))
    rows = []
    for t in trials:
        meta = batch.check(part_dir, t, run)
        s = meta['summary']
        rows.append(dict(case=t['key'], ticks=t['ticks'], peak_tick=meta['marker'], **s))
    summary_path = out_dir / 'summary.csv'
    with summary_path.open('w', encoding='utf-8', newline='') as fh:
        w = csv.DictWriter(fh, fieldnames=list(rows[0].keys()), lineterminator='\n')
        w.writeheader()
        w.writerows(rows)
    return rows


def outcomes(rows, trials, move):
    """What the first contact did, keyed by matchup and whether the opponent guarded."""
    cases = {f'move-{move}-{case}': case for case in ('open', 'defend')}
    result = {}
    for row, trial in zip(rows, trials):
        case = cases.get(trial['name'])
        if case:
            hit = next((c for c in row['contacts'] if c['player'] == trial['slot'] + 1 and c['result'] != 'miss'), None)
            if case == 'defend' and hit and hit['result'] not in ('block', 'crush'):
                hit = None
            result[trial['player'], trial['rival'], trial['slot'], case] = hit
    return result


def compare_edit(shipped, edited, trials, move):
    old, new = outcomes(shipped, trials, move), outcomes(edited, trials, move)
    fighters = ('grappler', 'striker')
    table = []
    for player, rival, slot in dict.fromkeys(key[:3] for key in old):
        row = dict(fighter=fighters[player], rival=fighters[rival], slot=slot + 1)
        for field, case, name in (('lands', 'open', 'tick'), ('on_hit', 'open', 'advantage'),
                                  ('on_block', 'defend', 'advantage'), ('damage', 'open', 'damage')):
            row[field] = [hit and hit[name] for hit in (old[player, rival, slot, case], new[player, rival, slot, case])]
        table.append(row)
    return table


def edit_result(base, values, shipped, tried, trials, move):
    changes = {part: [base[part], values[part]] for part in base if base[part] != values[part]}
    return dict(changes=changes, results=compare_edit(shipped, tried, trials, move))


def compare_variants(binary, source, move, drills, trials, variants, args):
    requests = list(trials)
    for strike, _, _, numbers in variants:
        requests.extend(dict(t, edit=[strike, *numbers]) for t in trials)
    scans = batch.scan_trials(binary, source, requests, jumps=True)
    count = len(trials)
    shipped = scans[:count]
    results = []
    for i, (_, base, values, _) in enumerate(variants, 1):
        rows = scans[i*count:(i+1)*count]
        jumps = [h for row in rows if (h := row['jump']) and h['mm'] >= args.jump_threshold]
        jumps.sort(key=lambda h: -h['mm'])
        results.append(dict(values=values, summary=summarize_rows(rows), jumps=jumps,
                            edit=edit_result(base, values, shipped, rows, trials, move)))
    if args.json:
        print(json.dumps(dict(move=move, drills=drills, shipped=summarize_rows(shipped), variants=results), indent=2))
    else:
        print(f'{move} · {count} trials per setting · in memory')
        for item in results:
            settings = ' '.join(f'{k}={v}' for k, v in item['values'].items())
            summary = item['summary']
            status = f"FAIL {summary['failed']}/{count}" if summary['failed'] else 'PASS'
            print(f"  {settings}  {status}")
            if item['jumps']:
                hit = item['jumps'][0]
                joint = dict(JUMP_FIELDS)[hit['field']].removesuffix(' jump')
                print(f"    {hit['case']}  P{hit['player']} {joint} {hit['mm']:.2f} mm at tick {hit['tick']}")
            for failure in summary['failures']:
                print(f"    {failure['case']}  {failure['errors']}")
    return int(any(item['summary']['failed'] for item in results))


def print_edit(edit):
    print('\nEdit: ' + ', '.join(f'{part} {a} -> {b}' for part, (a, b) in edit['changes'].items()))
    print(f"{'':28}{'Lands on':>16}{'On hit':>16}{'On block':>16}{'Damage':>16}")
    for row in edit['results']:
        cells = ''
        for field, form in (('lands', '{:d}'), ('on_hit', '{:+d}'), ('on_block', '{:+d}'), ('damage', '{:.0f}')):
            nothing = 'none' if field == 'on_block' else 'miss'
            a, b = (nothing if v is None else form.format(round(v)) for v in row[field])
            cells += f"{a if a == b else a + ' -> ' + b:>16}"
        print(f"{row['fighter']} v {row['rival']} P{row['slot']}".ljust(28) + cells)


def load_baseline(before_dir: Path) -> dict | None:
    report_json = before_dir / 'verify-move.json'
    if report_json.is_file():
        return json.loads(report_json.read_text(encoding='utf-8'))
    summary_csv = before_dir / 'summary.csv'
    if summary_csv.is_file():
        with summary_csv.open(encoding='utf-8', newline='') as fh:
            rows = list(csv.DictReader(fh))
        if rows:
            for r in rows:
                r['ticks'] = int(r.get('ticks') or 0)
            return {'summary': summarize_rows(rows)}
    return None


def print_scorecard(move: str, summary: dict, elapsed: float, jumps: list[dict],
                    before: dict | None, out_dir: Path | None, fit_info: dict | None, primary=None, threshold=65.0):
    status = 'PASS' if summary['failed'] == 0 else f"FAIL ({summary['failed']}/{summary['trials']})"
    print(f"\n=== verify-move: {move} [{status}] ({summary['trials']} trials, {summary['ticks']:,} ticks in {elapsed:.2f}s) ===")
    if summary['failures']:
        print('\nExpectation failures:')
        for f in summary['failures'][:8]:
            print(f"  FAIL  {f['case']}: {f['errors']}  [{f['events']}]")

    b_peaks = (before or {}).get('summary', {}).get('peaks', {})

    def fmt_delta(key: str, val: float, lower_is_worse: bool = False) -> str:
        if key not in b_peaks:
            return ''
        diff = val - float(b_peaks[key]['value'])
        if abs(diff) < 0.05:
            return '  (Δ 0.0)'
        return f'  (Δ {diff:+.1f})'

    print('\nJoint frame-to-frame jumps (mm/tick):')
    for key, label in JUMP_FIELDS:
        entry = summary['peaks'][key]
        v = entry['value']
        badge = 'ALERT' if v >= 90 else ('WARN ' if v >= 65 else 'ok   ')
        print(f"  {badge} {label:18s} {v:6.1f} mm{fmt_delta(key, v):12s}  [{entry['case']}]")

    print('\nJoint bends, turns & leg clearances:')
    for key, label in ANGLE_FIELDS:
        entry = summary['peaks'][key]
        v = entry['value']
        print(f"        {label:18s} {v:6.1f} deg{fmt_delta(key, v):11s}  [{entry['case']}]")
    for key, label in GAP_FIELDS:
        entry = summary['peaks'][key]
        v = entry['value']
        badge = 'WARN ' if v < 15 else 'ok   '
        print(f"  {badge} {label:18s} {v:6.1f} mm{fmt_delta(key, v):12s}  [{entry['case']}]")

    if jumps:
        print(f'\nPinpointed peak jumps (>= {threshold:g} mm/tick):')
        for h in jumps[:8]:
            ev = f" event={h['event']}" if h['event'] else ''
            print(f"  tick {h['tick']:2d}  P{h['player']} {h['field']:13s} {h['mm']:6.1f} mm "
                  f"(shoulder {h['shoulder_mm']:.1f} mm, pelvis {h['pelvis_mm']:.1f} mm){ev}  [{h['case']}]")

    if fit_info:
        print(f"\nFitted Unreal inspection ({fit_info['mode']} in {fit_info['seconds']:.2f}s, {fit_info['captures']} captures):")
        for s in fit_info['summaries']:
            print(f"  {s['capture']:36s} flagged={s['flagged']:2d} severe={s['severe']:2d} "
                  f"between={s['between']:2d} max_span={s['max_span_mm']:.1f}mm elbow={s['elbow_deg']:.1f}° "
                  f"below={s['below_mm']:.1f}mm")
        if fit_info.get('contact_sheet'):
            print(f"  Contact sheet: {fit_info['contact_sheet']}  (ticks {fit_info['keyframe_ticks']})")
        if fit_info.get('primary_capture'):
            print(f"  Open in Fight Studio: ./combate replay {fit_info['primary_capture']}")
    elif out_dir:
        first_cmb = primary or next(iter(sorted((out_dir / 'part-1').glob('*.cmb'))), None)
        if first_cmb:
            print(f"\nStudio captures saved in {out_dir / 'part-1'}")
            print(f"  Open in Fight Studio: ./combate replay {first_cmb}")


def main():
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument('move', help='Move name (e.g. lead-hook, jab, cross, push-kick, sasae)')
    cli.add_argument('--mirrors', action='store_true', help='Include mirror lineups (8 per drill instead of 4)')
    cli.add_argument('--quick', action='store_true', help='Minimal 2-lineup sanity check (<0.5s)')
    cli.add_argument('--related', action='store_true', help='Also include related non-matrix drills (e.g. hook-close)')
    cli.add_argument('--drill', action='append', default=[], help='Add an extra drill by exact name')
    cli.add_argument('--set', nargs='+', action='extend', metavar='PART=N', help='Try startup, active, recovery or power (percent) without changing the source')
    cli.add_argument('--variant', nargs='+', action='append', metavar='PART=N', help='Repeat to compare independent edits in memory against one shared baseline')
    cli.add_argument('--write', action='store_true', help='Put the --set values in engine/Fight.hpp if every trial passes, mirrors included')
    cli.add_argument('--record', type=Path, help='Record verified .cmb captures + CSV traces locally into this new folder')
    cli.add_argument('--fit', type=Path, help='Record + run fitted Unreal inspection + keyframe contact sheet into this new folder')
    mode = cli.add_mutually_exclusive_group()
    mode.add_argument('--render', action='store_true', help='Require a CPU preview, even without --record or with --json')
    mode.add_argument('--metrics-only', action='store_true', help='Skip CPU previews when recording')
    cli.add_argument('--all-angles', action='store_true', help='Require side, reverse, oblique and overhead CPU views')
    cli.add_argument('--before', type=Path, help='Previous verify-move or trial directory for side-by-side deltas')
    cli.add_argument('--focus-jump', action='store_true', help='Preview the trial with the largest reported joint jump')
    cli.add_argument('--all-captures', action='store_true', help='Inspect or render every recorded capture')
    cli.add_argument('--no-frames', action='store_true', help='Skip keyframe PNG contact sheet during --fit (sub-second via inspect-server!)')
    cli.add_argument('--rig', action='store_true', help='Include .rig.csv in --fit')
    cli.add_argument('--fabric', action='store_true', help='Include .fabric.csv in --fit')
    cli.add_argument('--editor', action='store_true', help='Use local Development UnrealEditor module for --fit')
    cli.add_argument('--app', type=Path, help='Specific packaged .app/binary for --fit')
    cli.add_argument('--orbit', type=float, default=-32.0, help='Contact sheet camera orbit degrees (default: -32)')
    cli.add_argument('--tilt', type=float, default=16.0, help='Contact sheet camera tilt degrees (default: 16)')
    cli.add_argument('--jump-threshold', type=float, default=65.0, help='Pinpoint joint jumps >= N mm/tick (default: 65)')
    cli.add_argument('--json', action='store_true', help='Emit machine-readable JSON summary')
    args = cli.parse_args()

    if args.write and not args.set:
        cli.error('--write needs --set')
    if args.write and args.quick:
        cli.error('--write checks every lineup. Omit --quick.')
    if args.focus_jump:
        if args.metrics_only or args.fit or args.no_frames or args.all_captures:
            cli.error('--focus-jump needs a single CPU preview')
        args.render = True
    args.mirrors |= args.write
    if args.set and args.before:
        cli.error('--set already compares with the shipped move. Omit --before.')
    if args.record and args.fit:
        cli.error('Choose either --record or --fit (not both; --fit already records)')
    if args.variant and (args.set or args.write or args.record or args.fit or args.render or args.all_angles
                         or args.before or args.metrics_only or args.all_captures or args.no_frames):
        cli.error('--variant compares in memory only. Use --set for a single edit to record or write.')
    out_dir = args.fit or args.record
    if out_dir and out_dir.exists():
        cli.error(f'Output folder already exists: {out_dir}. Choose a new folder.')

    if args.metrics_only and (args.all_angles or args.fit):
        cli.error('--metrics-only cannot be combined with --all-angles or --fit')
    if args.record and not (args.metrics_only or args.json or args.render or args.all_angles or args.no_frames):
        import preview
        try:
            preview.models()
            args.render = True
        except ValueError as error:
            print(f'Skipping CPU preview — {error}', file=sys.stderr)
    args.render = args.render or args.all_angles
    if args.render:
        import preview
        if args.fit or args.no_frames:
            cli.error('Use --render separately from --fit and --no-frames')
        preview.models()
        if not out_dir:
            parent = ROOT / '.build' / 'previews'
            parent.mkdir(parents=True, exist_ok=True)
            out_dir = parent / str(time.time_ns())
    slug = MOVE_ALIASES.get(args.move.lower(), args.move.lower())
    text = moves.read_source() if args.set or args.variant else None
    variants = [moves.parse(text, slug, words) for words in args.variant or ()]
    strike, base, values, numbers = moves.parse(text, slug, args.set) if args.set else [None]*4
    t0 = time.monotonic()
    source = batch.signature()
    binary = batch.build(source)
    version, _, catalogued = batch.catalog(binary)
    move, drills = resolve_drills(args.move, catalogued, args.drill, args.related)
    trials = build_trials(drills, catalogued, args.mirrors, args.quick)

    if variants:
        return compare_variants(binary, source, move, drills, trials, variants, args)
    edit = shipped = None
    if values:
        edited = [dict(t, edit=[strike, *numbers]) for t in trials]
        scans = batch.scan_trials(binary, source, trials + edited, jumps=not out_dir)
        shipped, tried = scans[:len(trials)], scans[len(trials):]
        trials = edited
        edit = edit_result(base, values, shipped, tried, trials, slug)
    if out_dir:
        rows = record_local(binary, source, version, trials, out_dir)
        jumps = locate_worst_jumps(out_dir, rows, threshold_mm=args.jump_threshold)
    else:
        rows = tried if values else batch.scan_trials(binary, source, trials, jumps=True)
        jumps = [hit for row in rows if (hit := row['jump']) and hit['mm'] >= args.jump_threshold]
        jumps.sort(key=lambda h: -h['mm'])
    elapsed = time.monotonic() - t0
    summary = summarize_rows(rows)
    before = load_baseline(args.before) if args.before else {'summary': summarize_rows(shipped)} if shipped else None

    fit_info = None
    if args.fit:
        part = out_dir / 'part-1'
        if args.all_captures:
            chosen = [part / f"{t['key']}.cmb" for t in trials]
        else:
            seen_drills = set()
            chosen = []
            for t in trials:
                if t['name'] not in seen_drills:
                    seen_drills.add(t['name'])
                    chosen.append(part / f"{t['key']}.cmb")
        fit_dir = out_dir / 'fit'
        fit_dir.mkdir(parents=True, exist_ok=True)
        primary_cmb = chosen[0]
        primary_trial = next(t for t in trials if (part / f"{t['key']}.cmb") == primary_cmb)
        key_ticks = pick_keyframe_ticks(primary_cmb.with_suffix('.csv'), primary_trial['ticks'], max_frames=6)

        fit_t0 = time.monotonic()
        app_path = args.app or game_app()
        # Use resident daemon if warm AND no frames requested (or inspect remaining captures via daemon!)
        want_frames = not args.no_frames
        frames_out = out_dir / 'keyframes' if want_frames else None
        fit_ns = argparse.Namespace(
            editor=args.editor,
            app=app_path,
            play=False,
            tick=None,
            loop=False,
            resimulate=False,
            rig=args.rig,
            fabric=args.fabric,
            garment_poses=False,
            ticks=None,
            frames=frames_out,
            frame_ticks=key_ticks if want_frames else None,
            orbit=args.orbit if want_frames else None,
            tilt=args.tilt if want_frames else None,
            range=None,
            lift=None,
            no_daemon=False,
        )
        summaries = fit.inspect(fit_ns, chosen, fit_dir)
        with (fit_dir / 'summary.csv').open('w', newline='', encoding='utf-8') as stream:
            writer = csv.DictWriter(stream, summaries[0], lineterminator='\n')
            writer.writeheader()
            writer.writerows(summaries)
        contact_sheet = None
        if frames_out and frames_out.is_dir():
            contact_sheet = make_contact_sheet(frames_out, key_ticks, out_dir / 'contact-sheet.png')
        fit_elapsed = time.monotonic() - fit_t0
        mode_used = getattr(fit_ns, '_mode_used', 'unreal')
        fit_info = {
            'mode': mode_used,
            'seconds': round(fit_elapsed, 2),
            'captures': len(chosen),
            'summaries': summaries,
            'keyframe_ticks': key_ticks if want_frames else [],
            'contact_sheet': str(contact_sheet) if contact_sheet else None,
            'primary_capture': str(primary_cmb),
        }

    payload = {
        'move': move,
        'drills': drills,
        'elapsed_s': round(elapsed, 3),
        'summary': summary,
        'jumps': jumps,
        'fit': fit_info,
    }
    if edit:
        payload.update(edit=edit, shipped=before['summary'])
    if args.render:
        render_start = time.monotonic()
        payload['renders'] = []
        chosen = trials if args.all_captures else trials[:1]
        focus = None
        if args.focus_jump:
            key = jumps[0]['case'] if jumps else trials[0]['key']
            prior = args.before / 'preview/report.json' if args.before else None
            if prior and prior.is_file():
                key = Path(json.loads(prior.read_text())['capture']).stem
            chosen = [t for t in trials if t['key'] == key]
            if not chosen:
                raise ValueError(f'Previous preview case {key} is outside the selected trials')
            hit = next((hit for hit in jumps if hit['case'] == key), None)
            if hit:
                focus = dict(tick=hit['tick'], player=hit['player'], field=hit['field'], mm=hit['mm'],
                             joint=dict(JUMP_FIELDS)[hit['field']].removesuffix(' jump'))
        for trial in chosen:
            capture = out_dir / 'part-1' / (trial['key'] + '.cmb')
            subdir = Path('preview') / trial['key'] if args.all_captures else Path('preview')
            previous = args.before / subdir if args.before and (args.before / subdir / 'report.json').is_file() else None
            report = preview.render(capture, out_dir / subdir, all_angles=args.all_angles, before=previous, focus=focus)
            payload['renders'].append(report)
            if not args.json:
                print(f"CPU preview: {report['player']}\nContact sheet: {report['sheet']}")
        payload['render_s'] = round(time.monotonic() - render_start, 3)
        if not args.json:
            print(f"Rendered {len(payload['renders'])} exchange(s) in {payload['render_s']:.2f}s")
    if out_dir:
        (out_dir / 'verify-move.json').write_text(json.dumps(payload, indent=2) + '\n', encoding='utf-8')

    if args.json:
        print(json.dumps(payload, indent=2))
    else:
        primary = out_dir / 'part-1' / payload['renders'][0]['capture'] if args.render else None
        print_scorecard(move, summary, elapsed, jumps, before, out_dir, fit_info, primary, args.jump_threshold)
        if edit:
            print_edit(edit)
    if args.write and not summary['failed']:
        moves.write(text, {strike: numbers}, source)
        print(f'Wrote {moves.SOURCE}. Run make move-data next.', file=sys.stderr)
    elif args.write:
        print('Not written because some trials failed.', file=sys.stderr)
    return int(summary['failed'] > 0)


if __name__ == '__main__':
    try:
        sys.exit(main())
    except (OSError, ValueError, subprocess.SubprocessError) as error:
        raise SystemExit(f'Combate verify-move failed — {error}')
