"""Play a BVH clip on both fighters as measured captures with a CPU preview."""
import argparse
import csv
import io
import json
import re
import struct
import subprocess
import sys
import zlib
from pathlib import Path

import batch
import native
import preview

ROOT = Path(__file__).resolve().parents[1]
sys.path.insert(0, str(ROOT / 'tools'))
import import_track  # noqa: E402

FIGHTERS = ('grappler', 'striker')


def summarize(trace):
    rows = list(csv.DictReader(io.StringIO(trace)))
    number = lambda row, key: float(row[key])
    peak = lambda key: max(rows, key=lambda row: number(row, key))
    report = dict(ticks=len(rows) - 1)
    for label, key, joint in (('before_limits', 'raw_over_deg', 'raw_over'), ('after_limits', 'over_deg', 'over')):
        over = [row for row in rows if number(row, key) > 0]
        top = peak(key)
        report[label] = dict(poses_out_of_range=len(over), worst_deg=number(top, key), joint=top[joint], tick=int(top['tick']))
    report['limits_moved_mm'] = number(peak('limits_mm'), 'limits_mm')
    report['largest_step_mm'] = dict(value=number(peak('step_mm'), 'step_mm'), tick=int(peak('step_mm')['tick']))
    report['bone_length_error_mm'] = number(peak('bone_mm'), 'bone_mm')
    for side in 'lr':
        slide, clear = side + '_slide_mm', side + '_clear_mm'
        planted = [row for row in rows if number(row, slide) > 0]
        report[side + '_foot'] = dict(
            planted_ticks=sum(number(row, clear) < 6 for row in rows),
            slide_total_mm=round(sum(number(row, slide) for row in planted), 2),
            slide_peak_mm=number(peak(slide), slide), slide_peak_tick=int(peak(slide)['tick']),
            lowest_sole_mm=min(number(row, clear) for row in rows))
    return report


def main():
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument('clip', type=Path, help='BVH clip')
    cli.add_argument('output', type=Path, help='New directory')
    cli.add_argument('--reference', type=Path, required=True, help='BVH whose first frame stands in a neutral pose')
    cli.add_argument('--start', type=float, default=0., help='Seconds into the clip')
    cli.add_argument('--end', type=float, help='Seconds into the clip, at most ten seconds after the start')
    cli.add_argument('--gap', type=float, default=3., help='Starting distance to the idle opponent in metres')
    cli.add_argument('--all-angles', action='store_true')
    cli.add_argument('--no-preview', action='store_true')
    args = cli.parse_args()
    folder = args.output.resolve()
    if folder.exists():
        cli.error(f'Choose a new output directory, {folder} already exists')
    folder.mkdir(parents=True)
    track = folder / (args.clip.stem + '.track')
    ticks = import_track.convert(args.clip, track, args.reference, args.start, args.end)
    binary = native.build(ROOT, batch.signature(), 'track_lab.cpp')
    version = int(re.search(r'version=(\d+)', (batch.UE / 'ExchangeFormat.h').read_text())[1])
    roster = zlib.crc32(b''.join(rig.read_bytes() for rig in batch.RIGS))
    summary, captures = {}, []
    for fighter in (0, 1):
        for slot in (0, 1):
            key = f'{args.clip.stem}-{FIGHTERS[fighter]}-p{slot + 1}'
            raw = folder / (key + '.bin')
            run = subprocess.run([binary, track, str(fighter), str(slot), str(1 - fighter), str(args.gap), raw],
                                 cwd=ROOT, capture_output=True, text=True)
            if run.returncode:
                raise SystemExit(run.stderr.strip() or f'track_lab exited {run.returncode}')
            payload = raw.read_bytes()
            raw.unlink()
            header = struct.pack('<5I', 0x43584243, version, roster, len(payload), zlib.crc32(payload))
            (folder / (key + '.cmb')).write_bytes(header + zlib.compress(payload, 1))
            (folder / (key + '.csv')).write_text(run.stdout)
            summary[key] = summarize(run.stdout)
            captures.append(folder / (key + '.cmb'))
    (folder / 'summary.json').write_text(json.dumps(dict(clip=args.clip.name, start=args.start, ticks=ticks, captures=summary), indent=2) + '\n')
    print(json.dumps(summary, indent=2))
    if not args.no_preview:
        report = preview.render(captures[0], folder / 'preview', all_angles=args.all_angles)
        print(f"CPU preview: {report['player']}\nContact sheet: {report['sheet']}")


if __name__ == '__main__':
    main()
