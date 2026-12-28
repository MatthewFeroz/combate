"""List the move edits saved in Fight Studio, or write them into the simulation source."""

import argparse
from pathlib import Path
import re

import instances

SOURCE = Path(__file__).resolve().parents[1] / 'engine/Fight.hpp'
SETTINGS = 8
FIELDS = ('startup', 'active', 'recovery', 'mass')
ROW = re.compile(r'(?m)^(    \{\w+,"([^"]+)",MotionPath::\w+,\w+,[^,]+,[^,]+,)(\d+),(\d+),(\d+),([^,]+),([^,]+),')


def preset(instance, app):
    if app:
        data = instances.packaged_game(app)[1] / 'Library/Application Support/Epic/Settings/Combate'
    else:
        data = instances.capture_folder(instance).parent
    return data / 'Studio-v1.txt'


def saved_edits(path):
    words = [int(word) for word in path.read_text(encoding='utf-8').split()]
    if len(words) < SETTINGS or (len(words) - SETTINGS) % 5:
        raise ValueError(f'{path} is not a Fight Studio preset')
    rows = [words[i:i + 5] for i in range(SETTINGS, len(words), 5)]
    return {row[0]: (*row[1:4], row[4] / 10000) for row in rows}


def number(value):
    return f'{value:.4f}'.rstrip('0').lstrip('0') + 'f'


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--instance', metavar='NAME', help='Read the preset of a separate game instance')
    parser.add_argument('--app', type=Path, help='Read the preset of a specific Mac app')
    parser.add_argument('--write', action='store_true', help='Change these moves in engine/Fight.hpp')
    args = parser.parse_args()
    path = preset(args.instance, args.app)
    if not path.is_file():
        raise ValueError(f'No preset at {path}. Choose Save in Fight Studio first.')
    edits = saved_edits(path)
    text = SOURCE.read_text(encoding='utf-8')
    start = text.index('constexpr Action moves[]')
    end = text.index('};', start)
    rows = list(ROW.finditer(text, start, end))
    changed = 0
    for index, new in sorted(edits.items(), reverse=True):
        row = rows[index]
        old = (*map(int, row.group(3, 4, 5)), float(row.group(7).rstrip('f')))
        differences = [f'{name} {a:g} -> {b:g}' for name, a, b in zip(FIELDS, old, new) if a != b]
        if not differences:
            continue
        changed += 1
        print(f"{row.group(2):12} {', '.join(differences)}")
        mass = number(new[3]) if new[3] != old[3] else row.group(7)
        text = f'{text[:row.start()]}{row.group(1)}{new[0]},{new[1]},{new[2]},{row.group(6)},{mass},{text[row.end():]}'
    if not changed:
        print('The saved moves match the source.')
    elif args.write:
        SOURCE.write_text(text, encoding='utf-8')
        print(f'Wrote {SOURCE}. Run make move-data, then ./combate verify-move MOVE --mirrors for each one.')
