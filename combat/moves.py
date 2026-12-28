"""List the move edits saved in Fight Studio, or write them into the simulation source."""

import argparse
import os
from pathlib import Path
import re
import struct
import tempfile

import instances
import native

ROOT = Path(__file__).resolve().parents[1]
SOURCE = ROOT / 'engine/Fight.hpp'
MASS_SCALE = 10000
FIELDS = ('startup', 'active', 'recovery', 'power')
RANGE = re.compile(r'\{"(\w+)",(-?\d+),(-?\d+),(\d+),(\d+)\}')
SETTING = re.compile(r'\{"([\w ]+)",(\d+),(\d+),(\d+),(\d+)\}')
ROW = re.compile(r'\{\s*(\w+)\s*,\s*"([^"]+)"\s*,(?:[^,{}]+,){4}'
                 r'\s*(\d+)\s*,\s*(\d+)\s*,\s*(\d+)\s*,[^,{}]+,\s*([\d.]+f?)\s*,[^{}]*\}')


def limits():
    text = (ROOT / 'engine/Tuning.hpp').read_text(encoding='utf-8')
    found = {name.lower(): tuple(map(int, numbers)) for name, *numbers in RANGE.findall(text)}
    step, kick = map(int, re.search(r'powerStep=(\d+),kickStartup=(\d+)', text).groups())
    return {part: found[part] for part in FIELDS}, step, kick


def read_source():
    with SOURCE.open(encoding='utf-8', newline='') as file:
        return file.read()


def single(value):
    return struct.unpack('f', struct.pack('f', value))[0]


def scaled(mass, percent):
    return (mass*percent + 50)//100


def strikes(text):
    """Read each strike from the move table by its id. Mass is in ten-thousandths of body weight."""
    ids = re.search(r'enum Move \{([^}]+)\}', text).group(1).replace(' ', '').split(',')
    start = text.index('constexpr Action moves[]')
    end = text.index('};', start)
    rows = list(ROW.finditer(text, start, end))
    if [row.group(1) for row in rows] != ids[:-1]:
        raise ValueError(f'Could not read every move in {SOURCE}')
    ranges, step, kick = limits()
    result = {}
    for index, row in enumerate(rows):
        mass = int(single(single(single(float(row.group(6).rstrip('f')))*MASS_SCALE) + .5))
        if not mass:
            continue
        base = (*map(int, row.group(3, 4, 5)), mass)
        reach, limit = {}, {}
        for part, now in zip(FIELDS, base):
            low, high, floor, ceiling = ranges[part]
            if part == 'startup' and re.search('MotionPath::(Swing|Thrust)', row.group(0)):
                floor = kick
            limit[part] = (floor, ceiling)
            reach[part] = ((scaled(mass, 100 + low*step), min(scaled(mass, 100 + high*step), ceiling)) if part == 'power'
                           else (now + min(0, max(low, floor - now)), max(now, min(now + high, ceiling))))
        result[index] = dict(name=row.group(2), base=base, reach=reach, limit=limit, row=row)
    return result


def preset(instance, app):
    data = instances.SANDBOX
    if app:
        data = instances.packaged_game(app)[1]
        if instance and data != instances.SANDBOX:
            raise ValueError('Omit --instance to read this app’s separate preset.')
    if app and data != instances.SANDBOX:
        return data / 'Library/Application Support/Epic/Settings/Combate/Studio-v1.txt'
    return instances.capture_folder(instance).parent / 'Studio-v1.txt'


def saved_edits(path, known):
    """The saved values that differ from the source, checked against what the editor allows."""
    words = path.read_text(encoding='utf-8', errors='replace').split()
    tuning = (ROOT / 'engine/Tuning.hpp').read_text(encoding='utf-8')
    allowed = [range(int(low), int(high) + 1, int(step)) for _, low, high, step, _ in SETTING.findall(tuning.split('struct Tuning')[1])]
    if (len(words) < len(allowed) or (len(words) - len(allowed)) % 5 or not all(re.fullmatch(r'0|[1-9][0-9]{0,8}', word) for word in words)
            or any(int(word) not in values for word, values in zip(words, allowed))):
        raise ValueError(f'{path} is not a Fight Studio preset')
    words = [int(word) for word in words]
    edits = {}
    for i in range(len(allowed), len(words), 5):
        index, *values = words[i:i + 5]
        if index not in known or index in edits:
            raise ValueError(f'{path} has an edit for move {index}, which is not a strike or appears twice')
        for part, value in zip(FIELDS, values):
            low, high = known[index]['limit'][part]
            if not low <= value <= high:
                raise ValueError(f"{path} sets {known[index]['name']} {part} to {value}. The game allows {low} to {high}.")
        edits[index] = tuple(values)
    return {index: values for index, values in edits.items() if values != known[index]['base']}


def write(text, edits):
    """Replace the numbers in place, unless the source changed after it was read."""
    known = strikes(text)
    updated = text
    for index, values in sorted(edits.items(), reverse=True):
        row = known[index]['row']
        for group, old, new in reversed(list(zip((3, 4, 5, 6), known[index]['base'], values))):
            if old != new:
                literal = str(new) if group != 6 else f'{new/MASS_SCALE:.4f}'.rstrip('0').removeprefix('0') + 'f'
                updated = updated[:row.start(group)] + literal + updated[row.end(group):]
    target = SOURCE.resolve()
    if not os.access(target, os.W_OK):
        raise ValueError(f'{target} is read-only. Nothing was written.')
    guard = ROOT / '.build/moves.lock'
    guard.parent.mkdir(exist_ok=True)
    with guard.open('a+b') as lock:
        native._lock(lock)
        handle, name = tempfile.mkstemp(dir=target.parent, prefix='.Fight.')
        try:
            with open(handle, 'w', encoding='utf-8', newline='') as file:
                file.write(updated)
            os.chmod(name, target.stat().st_mode & 0o777)
            if read_source() != text:
                raise ValueError(f'{SOURCE} changed while this ran. Nothing was written.')
            os.replace(name, target)
        finally:
            Path(name).unlink(missing_ok=True)


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--instance', metavar='NAME', help='Read the preset of a separate game instance')
    parser.add_argument('--app', type=Path, help='Read the preset of a specific Mac app')
    parser.add_argument('--write', action='store_true', help='Change these moves in engine/Fight.hpp')
    args = parser.parse_args()
    path = preset(args.instance, args.app)
    if not path.is_file():
        raise ValueError(f'No preset at {path}. Choose Save in Fight Studio first.')
    text = read_source()
    known = strikes(text)
    edits = saved_edits(path, known)
    for index, new in edits.items():
        old = known[index]['base']
        changes = [f'{part} {a} -> {b}' for part, a, b in zip(FIELDS[:3], old, new) if a != b]
        if new[3] != old[3]:
            changes.append(f'mass {old[3]/MASS_SCALE:g} -> {new[3]/MASS_SCALE:g}')
        print(f"{known[index]['name']:12} {', '.join(changes)}")
    if not edits:
        print('The saved moves match the source.')
    elif args.write:
        write(text, edits)
        print(f'Wrote {SOURCE}. Run make move-data, then ./combate verify-move MOVE --mirrors for each one.')
