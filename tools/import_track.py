"""Convert a BVH clip into a 60 Hz Combate motion track."""
import argparse
import math
import struct
from pathlib import Path

MAGIC, VERSION, RATE, LIMIT = 0x54424D43, 2, 60, 600
SOMA = dict(
    hips='Hips', waist='Spine2', thorax='Chest', neck='Neck1', head='Head',
    eyes=('LeftEye', 'RightEye'),
    arm=(('LeftArm', 'LeftForeArm', 'LeftHand'), ('RightArm', 'RightForeArm', 'RightHand')),
    leg=(('LeftLeg', 'LeftShin', 'LeftFoot', 'LeftToeBase', 'LeftToeEnd'),
         ('RightLeg', 'RightShin', 'RightFoot', 'RightToeBase', 'RightToeEnd')),
    chest=.48)
IDENTITY = ((1., 0., 0.), (0., 1., 0.), (0., 0., 1.))


def turn(axis, angle):
    c, s = math.cos(angle), math.sin(angle)
    return {'X': ((1, 0, 0), (0, c, -s), (0, s, c)), 'Y': ((c, 0, s), (0, 1, 0), (-s, 0, c)),
            'Z': ((c, -s, 0), (s, c, 0), (0, 0, 1))}[axis]


def mul(a, b):
    return tuple(tuple(sum(a[i][k] * b[k][j] for k in range(3)) for j in range(3)) for i in range(3))


def apply(a, v):
    return tuple(sum(a[i][k] * v[k] for k in range(3)) for i in range(3))


def transpose(a):
    return tuple(zip(*a))


def sub(a, b):
    return tuple(x - y for x, y in zip(a, b))


def mix(a, b, t):
    return tuple(x + (y - x) * t for x, y in zip(a, b))


def heading(v):
    return math.atan2(v[0], v[2])


def quaternion(m):
    w = math.sqrt(max(0., 1 + m[0][0] + m[1][1] + m[2][2])) / 2
    x = math.copysign(math.sqrt(max(0., 1 + m[0][0] - m[1][1] - m[2][2])) / 2, m[2][1] - m[1][2])
    y = math.copysign(math.sqrt(max(0., 1 - m[0][0] + m[1][1] - m[2][2])) / 2, m[0][2] - m[2][0])
    z = math.copysign(math.sqrt(max(0., 1 - m[0][0] - m[1][1] + m[2][2])) / 2, m[1][0] - m[0][1])
    return w, x, y, z


def blend(a, b, t):
    p, q = quaternion(a), quaternion(b)
    if sum(x * y for x, y in zip(p, q)) < 0:
        q = tuple(-x for x in q)
    w, x, y, z = mix(p, q, t)
    n = math.sqrt(w * w + x * x + y * y + z * z)
    w, x, y, z = w / n, x / n, y / n, z / n
    return ((1 - 2 * (y * y + z * z), 2 * (x * y - z * w), 2 * (x * z + y * w)),
            (2 * (x * y + z * w), 1 - 2 * (x * x + z * z), 2 * (y * z - x * w)),
            (2 * (x * z - y * w), 2 * (y * z + x * w), 1 - 2 * (x * x + y * y)))


class Clip:
    def __init__(self, path):
        lines = iter(Path(path).read_text().split('\n'))
        self.names, self.parent, self.offset, self.channels = [], [], [], []
        stack, current = [], None
        for line in lines:
            words = line.split()
            if not words:
                continue
            if words[0] in ('ROOT', 'JOINT', 'End'):
                current = len(self.names)
                self.names.append(words[1] if words[0] != 'End' else '')
                self.parent.append(stack[-1] if stack else -1)
                self.offset.append((0., 0., 0.))
                self.channels.append(())
            elif words[0] == '{':
                stack.append(current)
            elif words[0] == '}':
                stack.pop()
            elif words[0] == 'OFFSET':
                self.offset[current] = tuple(map(float, words[1:4]))
            elif words[0] == 'CHANNELS':
                self.channels[current] = tuple(words[2:])
            elif words[0] == 'MOTION':
                break
        count = int(next(lines).split()[1])
        self.step = float(next(lines).split()[2])
        self.rows = [tuple(map(float, line.split())) for line in lines if line.strip()]
        width = sum(map(len, self.channels))
        if len(self.rows) != count or any(len(row) != width for row in self.rows):
            raise ValueError(f'{path} has incomplete motion rows')
        self.index = {name: i for i, name in enumerate(self.names) if name}
        self.scale = 1.

    def frame(self, number):
        row, cursor, turns, places = self.rows[number], 0, [], []
        for joint, parent in enumerate(self.parent):
            local, place = IDENTITY, list(self.offset[joint])
            for channel in self.channels[joint]:
                value = row[cursor]
                cursor += 1
                if channel.endswith('position'):
                    place['XYZ'.index(channel[0])] = value
                else:
                    local = mul(local, turn(channel[0], math.radians(value)))
            if parent < 0:
                turns.append(local)
                places.append(tuple(place))
            else:
                turns.append(mul(turns[parent], local))
                places.append(tuple(p + q for p, q in zip(places[parent], apply(turns[parent], place))))
        return turns, [tuple(x * self.scale for x in p) for p in places]

    def sample(self, seconds):
        at = min(seconds / self.step, len(self.rows) - 1)
        low = int(at)
        if at - low < 1.e-3 or low + 1 >= len(self.rows):
            return self.frame(low)
        (ta, pa), (tb, pb), t = self.frame(low), self.frame(low + 1), at - low
        return [blend(a, b, t) for a, b in zip(ta, tb)], [mix(a, b, t) for a, b in zip(pa, pb)]


def joints(clip, names):
    wanted = (names['hips'], names['waist'], names['thorax'], names['neck'], names['head'], *names['eyes'],
              *names['arm'][0], *names['arm'][1], *names['leg'][0], *names['leg'][1])
    missing = [name for name in wanted if name not in clip.index]
    if missing:
        raise ValueError('Clip lacks joints ' + ', '.join(missing))
    return {key: (clip.index[value] if isinstance(value, str) else
                  tuple(clip.index[v] if isinstance(v, str) else tuple(clip.index[n] for n in v) for v in value))
            for key, value in names.items() if key != 'chest'}


def convert(source, output, reference, start=0., end=None, names=SOMA):
    clip, neutral = Clip(source), Clip(reference)
    ids, rest_ids = joints(clip, names), joints(neutral, names)
    for item, key in ((clip, ids), (neutral, rest_ids)):
        item.scale = .01 if item.frame(0)[1][key['hips']][1] > 10 else 1.
    rest_turn, rest_at = neutral.frame(0)

    def chest(at, key):
        return mix(at[key['thorax']], at[key['neck']], names['chest'])

    def governing(key):
        return [key['hips'], key['waist'], key['thorax'], key['neck'], key['head'], key['leg'][0][2], key['leg'][1][2]]

    pelvis = heading(sub(rest_at[rest_ids['leg'][0][0]], rest_at[rest_ids['leg'][1][0]])) - math.pi / 2
    ribs = heading(sub(rest_at[rest_ids['arm'][0][0]], rest_at[rest_ids['arm'][1][0]])) - math.pi / 2
    gaze = heading(sub(rest_at[rest_ids['eyes'][0]], rest_at[rest_ids['eyes'][1]])) - math.pi / 2
    feet = [heading(sub(rest_at[leg[3]], rest_at[leg[2]])) for leg in rest_ids['leg']]
    facing = [pelvis, (pelvis + ribs) / 2, ribs, ribs, gaze, *feet]
    rest = [mul(transpose(rest_turn[j]), turn('Y', angle)) for j, angle in zip(governing(rest_ids), facing)]
    square = turn('Y', -ribs)
    girdle = [apply(square, sub(rest_at[arm[0]], chest(rest_at, rest_ids))) for arm in rest_ids['arm']]
    ankles = [rest_at[leg[2]][1] for leg in rest_ids['leg']]
    toes = [rest_at[leg[3]][1] for leg in rest_ids['leg']]
    tips = [rest_at[leg[4]][1] for leg in rest_ids['leg']]

    length = len(clip.rows) * clip.step
    end = length if end is None else min(end, length)
    ticks = min(LIMIT, int((end - start) * RATE + 1.e-6))
    if ticks < 2 or start < 0:
        raise ValueError(f'Choose a range inside the {length:.2f} s clip')
    frames, origin, level = [], None, None
    for tick in range(ticks + 1):
        turns, at = clip.sample(start + tick / RATE)
        delta = [mul(turns[j], r) for j, r in zip(governing(ids), rest)]
        if origin is None:
            origin = at[ids['hips']]
            level = turn('Y', -heading(apply(delta[0], (0, 0, 1))))
        middle = mix(at[ids['leg'][0][0]], at[ids['leg'][1][0]], .5)
        places = [middle, at[ids['waist']], chest(at, ids), at[ids['neck']], at[ids['head']],
                  *(at[j] for j in ids['arm'][0]), *(at[j] for j in ids['leg'][0][:3]),
                  *(at[j] for j in ids['arm'][1]), *(at[j] for j in ids['leg'][1][:3])]
        local = [apply(level, (p[0] - origin[0], p[1], p[2] - origin[2])) for p in places]
        balls, lift = [], []
        for leg, ankle, toe, tip in zip(ids['leg'], ankles, toes, tips):
            heel, ball = at[leg[2]][1] - ankle, at[leg[3]][1] - toe
            balls.append(apply(level, (at[leg[3]][0] - origin[0], at[leg[3]][1], at[leg[3]][2] - origin[2])))
            lift.append(max(0., min(heel, ball, at[leg[4]][1] - tip)))
        frames.append((local, [mul(level, d) for d in delta], balls, lift))

    data = bytearray(struct.pack('<4I', MAGIC, VERSION, ticks, RATE))
    data += struct.pack('<8f', *ankles, *girdle[0], *girdle[1])
    for local, delta, balls, lift in frames:
        for point in local:
            data += struct.pack('<3f', *point)
        for basis in delta:
            data += struct.pack('<9f', *(basis[row][column] for column in range(3) for row in range(3)))
        data += struct.pack('<8f', *balls[0], *balls[1], *lift)
    Path(output).write_bytes(data)
    return ticks


def main():
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument('clip', type=Path)
    cli.add_argument('output', type=Path)
    cli.add_argument('--reference', type=Path, required=True, help='BVH whose first frame stands in a neutral pose')
    cli.add_argument('--start', type=float, default=0., help='Seconds into the clip')
    cli.add_argument('--end', type=float, help='Seconds into the clip, at most ten seconds after the start')
    args = cli.parse_args()
    ticks = convert(args.clip, args.output, args.reference, args.start, args.end)
    print(f'{args.output} {ticks} ticks')


if __name__ == '__main__':
    main()
