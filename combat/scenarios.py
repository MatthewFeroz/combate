"""Data-only input sequences. Directions turn with the starting slot."""

import json
import math
import re

BUTTONS = {'back': 1, 'forward': 2, 'far': 4, 'near': 8, 'guard': 16, 'duck': 32,
           'jab': 64, 'cross': 128, 'low': 256, 'kick': 512, 'throw': 1024}
FIGHTERS = 'grappler', 'striker'
EVENTS = 'miss hit block crush counter break land ko grab pin release clash'.split()


def keys(obj, required, extra=()):
    if not isinstance(obj, dict) or not set(required) <= obj.keys() or obj.keys() - set(required) - set(extra):
        raise ValueError(f'Expected fields {required} and optional {extra}')


def sequence(beats, ticks, slot, attacking=False):
    if not isinstance(beats, list) or len(beats) > ticks * 4:
        raise ValueError('Use a list of button presses')
    inputs = [0] * ticks
    for beat in beats:
        keys(beat, ('tick', 'press'), ('until',))
        start, end = beat['tick'], beat.get('until', beat['tick'])
        if type(start) != int or type(end) != int or not 1 <= start <= end <= ticks:
            raise ValueError(f'Invalid button timing {start}…{end}')
        buttons = beat['press']
        if not isinstance(buttons, list) or not buttons or any(not isinstance(k, str) or k not in BUTTONS for k in buttons):
            raise ValueError(f'Choose buttons from {list(BUTTONS)}')
        for key in buttons:
            mask = BUTTONS[key]
            if slot and mask < 16 and not (attacking and mask > 3 and 'throw' in buttons):
                mask ^= 3 if mask < 4 else 12
            for i in range(start-1, end):
                inputs[i] |= mask
                if inputs[i] & 3 == 3 or inputs[i] & 12 == 12:
                    raise ValueError(f'Conflicting movement on tick {i+1}')
    return inputs


def players(scene):
    return (FIGHTERS.index(scene['fighter']),) if 'fighter' in scene else (0, 1)


def encode(scene, slot):
    keys(scene, ('name', 'gap_m', 'ticks'), ('attacker', 'defender', 'expect', 'fighter'))
    if scene.get('fighter', 'grappler') not in FIGHTERS:
        raise ValueError(f'Choose a fighter from {FIGHTERS}')
    name, gap, ticks = scene['name'], scene['gap_m'], scene['ticks']
    if not isinstance(name, str) or not re.fullmatch('[a-z][a-z0-9-]{0,44}', name):
        raise ValueError('Use a short lowercase scenario name with letters, numbers and hyphens')
    if type(ticks) != int or not 1 <= ticks <= 600 or type(gap) not in (float, int) or not .61 <= gap <= 3.02:
        raise ValueError(f'{name} needs 1–600 ticks and a gap from 0.61 to 3.02 metres')
    expect = scene.get('expect', {})
    keys(expect, (), ('events', 'actions', 'sites', 'min_damage', 'no_damage', 'max_elbow_deg', 'max_knee_step_mm',
                      'max_elbow_turn_deg', 'max_wrist_turn_deg', 'max_knee_turn_deg', 'max_ankle_turn_deg',
                      'max_recovery_over_deg', 'max_trunk_turn_deg', 'defender_roll', 'min_rear_leg_gap_mm',
                      'min_rear_to_lead_mm', 'reap_gap_mm', 'max_throw_press_mm'))
    for k, v in expect.items():
        if k == 'events':
            if not isinstance(v, list) or any(event not in EVENTS for event in v):
                raise ValueError(f'{name} needs a list of known event names')
        elif k in ('actions', 'sites'):
            if not isinstance(v, list) or any(not isinstance(item, str) or len(item) > 64 for item in v):
                raise ValueError(f'{name} needs a list of {k}')
        elif k in ('no_damage', 'defender_roll'):
            if type(v) != bool:
                raise ValueError(f'{k} must be a boolean')
        elif k == 'reap_gap_mm':
            if not isinstance(v, list) or len(v) != 2 or any(type(n) not in (int, float) for n in v) or not 0 <= v[0] < v[1] < math.inf:
                raise ValueError(f'{name} needs a low and high {k}')
        elif type(v) not in (int, float) or not math.isfinite(v) or v < 0:
            raise ValueError(f'Invalid threshold for {k}')
    sides = [None, None]
    sides[slot] = sequence(scene.get('attacker', []), ticks, slot, True)
    sides[1-slot] = sequence(scene.get('defender', []), ticks, 1-slot)
    return f'{gap} {ticks}\n' + ''.join(f'{a} {b}\n' for a, b in zip(*sides))


def load(paths):
    scenes = {}
    files = []
    for path in paths:
        if path.is_dir():
            packs = sorted(path.glob('*.json'))
            if not packs:
                raise ValueError(f'No scenario packs in {path}')
            files.extend(packs)
        else:
            files.append(path)
    for path in files:
        if path.stat().st_size > 1024**2:
            raise ValueError(f'Scenario pack exceeds 1 MiB at {path}')
        pack = json.loads(path.read_text(encoding='utf-8'))
        keys(pack, ('version', 'scenarios'))
        if type(pack['version']) != int or pack['version'] != 1 or not isinstance(pack['scenarios'], list) or not pack['scenarios']:
            raise ValueError(f'Expected a nonempty version 1 pack at {path}')
        for scene in pack['scenarios']:
            encode(scene, 0)
            name = 'pack-' + scene['name']
            if name in scenes:
                raise ValueError(f'Duplicate scenario {name}')
            scenes[name] = scene
    return scenes


def evaluate(scene, contacts, peaks):
    errors = []
    expect = scene.get('expect', {})
    for i, key in enumerate(('events', 'actions', 'sites')):
        actual = [contact[i] for contact in contacts]
        if key in expect and actual != expect[key]:
            errors.append(f"{key} expected {expect[key]}, got {actual}")
    damage = sum(contact[3] for contact in contacts)
    if damage < expect.get('min_damage', 0):
        errors.append(f"damage {damage:g} below {expect['min_damage']:g}")
    if expect.get('no_damage') and damage:
        errors.append('health lost')
    reaped = 'reap_gap_mm' in expect and any(contact[:2] == ['land', 'Osoto-gari'] for contact in map(list, contacts))
    if reaped:
        low, high = expect['reap_gap_mm']
        nearest = min(peaks['rear_leg_gap_mm'], peaks['rear_to_lead_mm'])
        if not low <= nearest <= high:
            errors.append(f'reaping leg gap {nearest} outside {low}–{high}')
    for name in ('rear_leg_gap_mm', 'rear_to_lead_mm'):
        key = 'min_' + name
        if reaped and name == 'rear_to_lead_mm':
            continue
        if key in expect and peaks[name] < expect[key]:
            errors.append(f'{name} {peaks[name]} below {expect[key]}')
    if 'defender_roll' in expect and bool(peaks['defender_roll_tick']) != expect['defender_roll']:
        errors.append('unexpected defender roll' if peaks['defender_roll_tick'] else 'defender never rolled')
    if 'max_trunk_turn_deg' in expect and not peaks['trunk_turn_deg']:
        errors.append('defender never got up')
    for limit, fields in [('max_elbow_deg', ('flex_deg', 'rear_flex_deg')),
                          ('max_elbow_turn_deg', ('elbow_turn_deg',)),
                          ('max_wrist_turn_deg', ('wrist_turn_deg',)),
                          ('max_knee_turn_deg', ('knee_turn_deg',)),
                          ('max_ankle_turn_deg', ('ankle_turn_deg',)),
                          ('max_recovery_over_deg', ('recovery_over_deg',)),
                          ('max_trunk_turn_deg', ('trunk_turn_deg',)),
                          ('max_throw_press_mm', ('throw_press_mm',)),
                          ('max_knee_step_mm', ('knee_mm', 'lead_knee_mm'))]:
        if limit not in expect:
            continue
        field = max(fields, key=peaks.get)
        if peaks[field] > expect[limit]:
            errors.append(f'{field} {peaks[field]} exceeds {expect[limit]}')
    return ' | '.join(errors)
