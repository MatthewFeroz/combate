"""List the strikes, their editable ranges and any edits saved in Fight Studio."""

import argparse
import json
from pathlib import Path
import re
import sys

import instances

ROOT = Path(__file__).resolve().parents[1]
SOURCE = ROOT / 'engine/Fight.hpp'
SETTINGS = 8
PARTS = ('startup', 'active', 'recovery', 'power')
ROW = re.compile(r'(?m)^(    \{\w+,"([^"]+)",MotionPath::\w+,\w+,[^,]+,[^,]+,)(\d+),(\d+),(\d+),([^,]+),([^,]+),')
RANGE = re.compile(r'\{"(\w+)",(-?\d+),(-?\d+)\}')


def limits():
    text = (ROOT / 'engine/Tuning.hpp').read_text(encoding='utf-8')
    found = {name.lower(): (int(low), int(high)) for name, low, high in RANGE.findall(text)}
    step = int(re.search(r'powerStep=(\d+)', text).group(1))
    return {part: found[part] for part in PARTS}, step


def strikes(text=None):
    """Read each editable strike from the source, keyed by its command line name."""
    text = text or SOURCE.read_text(encoding='utf-8')
    start = text.index('constexpr Action moves[]')
    ranges, step = limits()
    result = {}
    for index, row in enumerate(ROW.finditer(text, start, text.index('};', start))):
        mass = float(row.group(7).rstrip('f'))
        if not mass:
            continue
        base = dict(zip(PARTS, (*map(int, row.group(3, 4, 5)), 100)))
        result[row.group(2).lower().replace(' ', '-')] = dict(
            id=index, base=base, mass=mass, row=row,
            range={part: [base[part] + n*(step if part == 'power' else 1) for n in ranges[part]] for part in PARTS})
    return result


def parse(move, words):
    """Turn startup=13 power=110 into full values for one strike."""
    known = strikes()
    if move not in known:
        raise ValueError(f"{move} cannot be edited. Choose from: {', '.join(known)}")
    values = dict(known[move]['base'])
    for word in words:
        part, _, amount = word.partition('=')
        if part not in PARTS or not re.fullmatch(r'\d+', amount):
            raise ValueError(f"Use {', '.join(p + '=N' for p in PARTS)}, not {word!r}")
        low, high = known[move]['range'][part]
        step = limits()[1] if part == 'power' else 1
        if not low <= int(amount) <= high or (int(amount) - low) % step:
            by = f' in steps of {step}' if step > 1 else ''
            raise ValueError(f'{move} {part} goes from {low} to {high}{by}')
        values[part] = int(amount)
    return values


def request(move, values):
    """The id and offsets that the native tools read."""
    strike = strikes()[move]
    step = limits()[1]
    return [strike['id'], *((values[p] - strike['base'][p]) // (step if p == 'power' else 1) for p in PARTS)]


def write(edits):
    text = SOURCE.read_text(encoding='utf-8')
    for name, values in edits.items():
        strike = strikes(text)[name]
        row = strike['row']
        mass = row.group(7)
        if values['power'] != 100:
            mass = f"{strike['mass']*values['power']/100:.4f}".rstrip('0').lstrip('0') + 'f'
        text = (f"{text[:row.start()]}{row.group(1)}{values['startup']},{values['active']},{values['recovery']},"
                f'{row.group(6)},{mass},{text[row.end():]}')
    SOURCE.write_text(text, encoding='utf-8')
    print(f'Wrote {SOURCE}. Run make move-data next.', file=sys.stderr)


def preset(instance, app):
    if app:
        data = instances.packaged_game(app)[1] / 'Library/Application Support/Epic/Settings/Combate'
    else:
        data = instances.capture_folder(instance).parent
    return data / 'Studio-v1.txt'


def saved_edits(path, known):
    if not path.is_file():
        return {}
    words = [int(word) for word in path.read_text(encoding='utf-8').split()]
    if len(words) < SETTINGS or (len(words) - SETTINGS) % 5:
        raise ValueError(f'{path} is not a Fight Studio preset')
    names = {strike['id']: name for name, strike in known.items()}
    step = limits()[1]
    result = {}
    for i in range(SETTINGS, len(words), 5):
        index, startup, active, recovery, mass = words[i:i + 5]
        name = names[index]
        power = round((mass/10000/known[name]['mass']*100 - 100)/step)*step + 100
        values = dict(zip(PARTS, (startup, active, recovery, power)))
        if values != known[name]['base']:
            result[name] = values
    return result


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument('--instance', metavar='NAME', help='Read the preset of a separate game instance')
    parser.add_argument('--app', type=Path, help='Read the preset of a specific Mac app')
    parser.add_argument('--write', action='store_true', help='Put the saved edits in engine/Fight.hpp')
    parser.add_argument('--json', action='store_true')
    args = parser.parse_args()
    known = strikes()
    path = preset(args.instance, args.app)
    saved = saved_edits(path, known)
    if args.write:
        if not saved:
            raise ValueError(f'No edits saved in {path}. Choose Save in Fight Studio first.')
        return write(saved)
    if args.json:
        print(json.dumps({name: dict(base=s['base'], range=s['range'], saved=saved.get(name)) for name, s in known.items()}))
        return
    print('Strike       ' + ''.join(f'{part:>18}' for part in PARTS))
    for name, strike in known.items():
        print(f'{name:13}' + ''.join(f"{'{} ({}-{})'.format(strike['base'][p], *strike['range'][p]):>18}" for p in PARTS))
        if name in saved:
            print('  saved      ' + ''.join(f'{saved[name][p]:>18}' for p in PARTS))
    print('\nTry one with ./combate verify-move MOVE --set startup=N. Frames are for the grappler.')
