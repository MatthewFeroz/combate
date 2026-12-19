import json
import sys
from pathlib import Path

import numpy as np

SLOTS = 115
SPINE = {'pelvis': 1, 'spine_01': 34, 'spine_02': 35, 'spine_03': 36, 'spine_04': 112, 'spine_05': 37,
         'neck_01': 110, 'neck_02': 111, 'head': 113}
FINGERS = (('pinky', 1), ('ring', 5), ('middle', 9), ('index', 13))
FIST = (1.03, 1.34, .84)
THUMB = (.43, .67, .62)
STATURE = 1.769
ROOT = np.array([0, .0189, -.0055])
EYES = np.array([0, .09056, .07164])
CROWN = .102
SHOULDER = .0729
DEPTH = {'spine_04': .056, 'chest': .038}


def unit(vector):
    return vector / np.maximum(1e-10, np.linalg.norm(vector, axis=-1, keepdims=True))


def hull(points):
    index = np.arange(64)
    height = (index + .5) / 32 - 1
    radius = np.sqrt(1 - height * height)
    angle = index * np.pi * (3 - np.sqrt(5))
    directions = np.stack([np.cos(angle) * radius, height, np.sin(angle) * radius])
    return points[np.argmax(points @ directions, axis=0)]


class Part:
    def __init__(self, source, place):
        self.names = [name for name, _, _ in source['bones']]
        self.parent = {name: parent for name, parent, _ in source['bones']}
        self.at = {name: place(np.array(point)) for name, _, point in source['bones']}
        self.points = place(np.array(source['positions']))
        self.weights = source['weights']


class Fighter:
    def __init__(self, path):
        source = json.loads(Path(path).read_text())
        raw = {name: np.array(point) for name, _, point in source['body']['bones']}
        floor = np.array(source['body']['positions'])[:, 2].min()
        centre = (raw['thigh_l'][1] + raw['thigh_r'][1]) * .5 + ROOT[2] * np.array(source['face']['positions'])[:, 2].max() / STATURE
        place = lambda p: np.stack([p[..., 0], p[..., 2] - floor, p[..., 1] - centre], axis=-1) * .01
        self.body, self.face, self.gear = [Part(source[key], place) for key in ('body', 'face', 'gear')]
        self.at = dict(self.body.at)
        for name in ('facial_l_eye', 'facial_r_eye'):
            self.at[name] = self.face.at[name]
        mirror = np.array([-1, 1, 1])
        for name in list(self.at):
            if name.endswith('_l') and name[:-1] + 'r' in self.at:
                left = (self.at[name] + self.at[name[:-1] + 'r'] * mirror) * .5
                self.at[name], self.at[name[:-1] + 'r'] = left, left * mirror
            elif not name.endswith('_r') and not name.startswith('facial_'):
                self.at[name] = self.at[name] * [0, 1, 1]
        self.tips = {}
        for side in 'lr':
            for stem in ('thumb', 'index', 'middle', 'ring', 'pinky'):
                self.tips[stem + side] = self.tip(stem, side)
        for stem in ('thumb', 'index', 'middle', 'ring', 'pinky'):
            left = (self.tips[stem + 'l'] + self.tips[stem + 'r'] * mirror) * .5
            self.tips[stem + 'l'], self.tips[stem + 'r'] = left, left * mirror
        self.stature = self.face.points[:, 1].max()
        self.shares = [self.influence(part) for part in (self.body, self.face, self.gear)]
        for side, ankle in (('l', 4), ('r', 20)):
            pivot, ball = self.at['foot_' + side], self.at['ball_' + side]
            toe = unit((ball - pivot) * [1, 0, 1])
            turn = np.array([[toe[2], 0, -toe[0]], [0, 1, 0], [toe[0], 0, toe[2]]])
            self.at['ball_' + side] = pivot + turn @ (ball - pivot)
            for part, share in zip((self.body, self.face, self.gear), self.shares):
                part.points += share[:, ankle, None] * ((part.points - pivot) @ turn.T + pivot - part.points)

    def tip(self, stem, side):
        start, end = self.at[f'{stem}_02_{side}'], self.at[f'{stem}_03_{side}']
        along = unit(end - start)
        family = [index for index, name in enumerate(self.body.names) if name.startswith(stem + '_03') and name.endswith('_' + side)]
        reach = 0
        for point, influences in zip(self.body.points, self.body.weights):
            if sum(weight for bone, weight in influences if bone in family) > .5:
                reach = max(reach, (point - end) @ along)
        if reach < .008:
            raise ValueError(f'No fingertip surface for {stem}_{side}')
        return end + along * reach

    def spine(self, height, behind):
        points = np.vstack([part.points for part in (self.body, self.face, self.gear)])
        depth = points[(np.abs(points[:, 1] - height) < .015) & (np.abs(points[:, 0]) < .08), 2]
        return np.array([0, height, (depth.min() + depth.max()) * .5 - behind * self.stature / STATURE])

    def landmarks(self):
        at = self.at
        eyes = (at['facial_l_eye'] + at['facial_r_eye']) * [0, .5, .5]
        root = (at['thigh_l'] + at['thigh_r']) * [0, .5, .5] + ROOT * self.stature / STATURE
        waist = self.spine(at['spine_04'][1], DEPTH['spine_04'])
        chest = self.spine(at['upperarm_l'][1] - SHOULDER * self.stature / STATURE, DEPTH['chest'])
        head = eyes - EYES * (self.stature - eyes[1]) / CROWN
        joints = [root, waist, chest, at['neck_01'], head]
        for side in 'lr':
            joints += [at[f'{name}_{side}'] for name in ('upperarm', 'lowerarm', 'hand', 'thigh', 'calf', 'foot')]
        return np.array(joints)

    def hand(self, side):
        at, s = self.at, '_' + side
        wrist = at['hand' + s]
        joints = [at['pinky_metacarpal' + s]]
        for stem, _ in FINGERS:
            joints += [at[f'{stem}_0{part}{s}'] for part in (1, 2, 3)] + [self.tips[stem + side]]
        joints += [.5 * (wrist + at['thumb_01' + s])] + [at[f'thumb_0{part}{s}'] for part in (1, 2, 3)] + [self.tips['thumb' + side]]
        along = unit(at['middle_01' + s] - wrist)
        across = unit(at['index_01' + s] - at['pinky_01' + s])
        palm = unit(np.cross(across, along)) * (-1 if side == 'l' else 1)
        curl = np.zeros((22, 3))
        for stem, first in FINGERS:
            axis = unit(np.cross(unit(at[f'{stem}_02{s}'] - at[f'{stem}_01{s}']), palm))
            curl[first:first + 3] = axis[None] * np.array(FIST)[:, None]
        axis = unit(np.cross(across, unit(at['thumb_02' + s] - at['thumb_01' + s])))
        curl[18:21] = axis[None] * np.array(THUMB)[:, None]
        return wrist, np.array(joints), palm, curl

    def skeleton(self):
        at = self.at
        rest = np.zeros((SLOTS, 3))
        for name, slot in SPINE.items():
            rest[slot] = at[name]
        rest[114] = at['head']
        for side, leg, arm in (('l', 2, 74), ('r', 18, 38)):
            s = '_' + side
            hip, knee, ankle = at['thigh' + s], at['calf' + s], at['foot' + s]
            rest[leg:leg + 3] = hip, knee, ankle
            rest[leg + 3:leg + 6] = ankle
            rest[leg + 6] = at['ball' + s]
            for part in range(4):
                rest[leg + 7 + part] = knee + (ankle - knee) * (.2 + .2 * part)
            for part in range(5):
                rest[leg + 11 + part] = hip + (knee - hip) * .25 * part
            shoulder, elbow = at['upperarm' + s], at['lowerarm' + s]
            wrist, joints, _, _ = self.hand(side)
            rest[arm:arm + 5] = at['clavicle' + s], shoulder, elbow, wrist, wrist
            rest[arm + 5:arm + 27] = joints
            for part in range(4):
                rest[arm + 27 + part] = elbow + (wrist - elbow) * (.2 + .2 * part)
            for part in range(5):
                rest[arm + 31 + part] = shoulder + (elbow - shoulder) * .25 * part
        return rest

    def slot(self, part, bone, point):
        name = part.names[bone]
        while True:
            side = name[-2:] if name[-2:] in ('_l', '_r') else ''
            stem = name[:-2] if side else name
            leg, arm = (2, 74) if side == '_l' else (18, 38)
            if stem in SPINE:
                return SPINE[stem]
            if side:
                if stem == 'clavicle':
                    return arm
                if stem == 'hand' or stem.endswith('_metacarpal') and not stem.startswith('pinky'):
                    return arm + 4
                if stem == 'pinky_metacarpal':
                    return arm + 5
                for finger, first in FINGERS + (('thumb', 18),):
                    for joint in (1, 2, 3):
                        if stem.startswith(f'{finger}_0{joint}'):
                            return arm + 5 + first + joint - 1
                for family, first, count, start, end in (('upperarm', arm + 31, 5, 'upperarm', 'lowerarm'),
                                                         ('lowerarm', arm + 27, 4, 'lowerarm', 'hand'),
                                                         ('thigh', leg + 11, 5, 'thigh', 'calf'),
                                                         ('calf', leg + 7, 4, 'calf', 'foot')):
                    if stem == family or stem.startswith(family + '_'):
                        a, b = self.at[start + side], self.at[end + side]
                        along = np.clip((point - a) @ (b - a) / ((b - a) @ (b - a)), 0, 1)
                        steps = np.arange(count) * .25 if count == 5 else .2 + .2 * np.arange(count)
                        return first + int(np.abs(steps - along).argmin())
                if stem in ('foot', 'ball') or 'toe_' in stem or stem.startswith('ankle_'):
                    return leg + 2
            name = part.parent.get(name, 'none')
            if name == 'none':
                raise ValueError(f'No simulation joint drives {part.names[bone]}')

    def influence(self, part):
        result = np.zeros((len(part.points), SLOTS), dtype=np.float32)
        fixed = {}
        for index, (point, influences) in enumerate(zip(part.points, part.weights)):
            for bone, weight in influences:
                name = part.names[bone]
                moving = any(name.startswith(family) for family in ('upperarm', 'lowerarm', 'thigh', 'calf'))
                if moving:
                    slot = self.slot(part, bone, point)
                else:
                    if bone not in fixed:
                        fixed[bone] = self.slot(part, bone, point)
                    slot = fixed[bone]
                result[index, slot] += weight
        return result / result.sum(axis=1, keepdims=True)

    def rig(self):
        bind = self.landmarks()
        eyes = (self.at['facial_l_eye'] + self.at['facial_r_eye']) * .5 * [0, 1, 1] - bind[4]
        left, right = self.hand('l'), self.hand('r')
        rest = self.skeleton()
        skin, face = self.shares[0], self.shares[1]
        head = self.face.points[face[:, 113] > .78]
        hulls = [hull(head - bind[4])]
        for wrist, arm in ((left[0], 74), (right[0], 38)):
            knuckle = unit(rest[arm + 14] - wrist)
            mask = (skin[:, arm + 4:arm + 27].sum(axis=1) > .55) & ((self.body.points - wrist) @ knuckle > .005)
            hulls.append(hull(self.body.points[mask] - wrist))
        for leg, joint in ((2, 10), (18, 16)):
            foot = self.body.points[skin[:, leg + 2] > .5] - bind[joint]
            sole = hull(foot)
            sole[0] = foot[foot[:, 1].argmin()]
            hulls.append(sole)
        block = np.vstack([bind, eyes, left[2], right[2], rest, left[3], right[3], *hulls])
        assert block.shape == (499, 3)
        return block.astype('<f4')

    def surface(self):
        bind = self.landmarks()
        cells = {}
        records = []
        for kind, part, share in ((4, self.body, self.shares[0]), (3, self.face, self.shares[1]), (1, self.gear, self.shares[2])):
            feet = share[:, 4] + share[:, 20] > .5
            for index, point in enumerate(part.points):
                group = 2 if kind == 4 and feet[index] else kind
                lateral, height, depth = point
                if group == 2:
                    if height > .16:
                        continue
                elif depth > .055 or height < .33:
                    continue
                order = np.argsort(-share[index])[:4]
                record = len(records)
                records.append((point, order, share[index, order]))
                step = .016 if group == 1 else .025

                def project(axis, first, second, value):
                    key = group, int(order[0]), axis, int(first // step), int(second // step)
                    if key not in cells or cells[key][0] < value:
                        cells[key] = value, record
                project('back', lateral, height, -depth)
                project('left' if lateral > 0 else 'right', height, depth, abs(lateral))
                if group == 1 and height < .65:
                    project('knee', height, depth, -abs(lateral))
                if group != 3:
                    project('bottom', lateral, depth, -height)
                if group == 4:
                    project('oblique', lateral + depth, height, lateral - depth)
                    project('reverse', lateral - depth, height, -lateral - depth)
                if group == 3:
                    project('crown', lateral, depth, height)
        output = np.zeros(len({value[1] for value in cells.values()}),
                          dtype=[('position', '<i2', 3), ('normal', 'i1', 3), ('bones', 'u1', 4), ('weights', 'u1', 4), ('correction', 'i1', 5)])
        spine = bind[[0, 1, 2, 3]]
        for row, record in enumerate(sorted({value[1] for value in cells.values()})):
            point, order, share = records[record]
            output['position'][row] = np.round(point * 10000)
            nearest = spine[np.abs(spine[:, 1] - point[1]).argmin()]
            outward = unit((point - nearest) * [1, 0, 1])
            output['normal'][row] = np.round(outward * 127)
            mix = np.round(share / share.sum() * 255).astype(int)
            mix[0] += 255 - mix.sum()
            output['bones'][row], output['weights'][row] = order, mix
        return output


def describe(name, block):
    bind = block[:17]
    span = lambda a, b: np.linalg.norm(bind[a] - bind[b]) * 100
    print(f'{name}: head pivot {bind[4][1]:.3f} m, upper arm {span(5, 6):.1f}, forearm {span(6, 7):.1f}, thigh {span(8, 9):.1f}, '
          f'shin {span(9, 10):.1f}, shoulders {span(5, 11):.1f}, hips {span(8, 14):.1f} cm, ankle {bind[10][1] * 100:.1f} cm, '
          f'face scale {block[17, 1] / EYES[1]:.3f}')


if __name__ == '__main__':
    source, target = Path(sys.argv[1]), Path(sys.argv[2])
    for file, name in (('Fighter01', 'grappler'), ('Fighter02', 'striker')):
        fighter = Fighter(source / f'{file}.anatomy')
        block = fighter.rig()
        (target / f'{name}.rig').write_bytes(block.tobytes())
        surface = fighter.surface()
        (target / f'{name}.surface').write_bytes(surface.tobytes())
        describe(name, block)
        print(f'{name}: {len(surface)} support points')
