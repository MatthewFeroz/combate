import json
from pathlib import Path

import numpy as np
from scipy.interpolate import PchipInterpolator
from scipy.sparse import coo_matrix
from scipy.sparse.csgraph import connected_components
from scipy.spatial import cKDTree

folder = Path(__file__).resolve().parent / 'Intermediate' / 'FightClub'
cotton = np.array([.52, .508, .475, .86])
collar = np.array([.65, .647, .61, .82])
black = np.array([.011, .014, .019, .78])
navy = np.array([.016, .03, .063, .76])
scarlet = np.array([.39, .021, .017, .65])
red = np.array([.212, .011, .017, .68])
gold = np.array([.78, .438, .125, .53])
tape = np.array([.71, .682, .57, .89])


def unit(v):
    return v / np.maximum(1.e-9, np.linalg.norm(v, axis=-1, keepdims=True))


def smooth(a, b, x):
    t = np.clip((x - a) / (b - a), 0, 1)
    return t*t*(3 - 2*t)


def mix(a, b, factor):
    return a + (b - a) * np.asarray(factor)[..., None]


def shade(color, factor):
    m = np.broadcast_to(color, np.broadcast_shapes(np.shape(color), (*np.shape(factor), 4))).copy()
    m[..., :3] *= np.asarray(factor)[..., None]
    return m


def normals(v, f):
    a, b, c = v[f].transpose(1, 0, 2)
    n = np.zeros_like(v)
    face = np.cross(c - a, b - a)
    for j in range(3):
        np.add.at(n, f[:, j], face)
    return unit(n)


class Pattern:
    def __init__(self, source):
        self.p = np.array(source['positions'])
        self.f = np.array(source['triangles'])
        self.bones = {n.lower(): np.array(p) for n, p in source['bones'].items()}
        self.w = np.zeros((len(self.p), len(self.bones)), dtype=np.float32)
        for i, influences in enumerate(source['weights']):
            for bone, weight in influences:
                self.w[i, bone] = weight
        self.n = normals(self.p, self.f)

    def groups(self, limit=None):
        _, welded = np.unique(self.p.round(4), axis=0, return_inverse=True)
        f = self.f if limit is None else self.f[(self.p[self.f, 2] < limit).all(axis=1)]
        edges = welded[f]
        adjacency = coo_matrix((np.ones(edges.size), (edges.ravel(), np.roll(edges, 1, axis=1).ravel())),
                               shape=(welded.max()+1,)*2)
        _, labels = connected_components(adjacency, directed=False)
        return labels[welded]

    def pieces(self):
        group = self.groups()
        if len(np.unique(group)) != 2:
            raise ValueError('Expected fitted shirt and shorts')
        return group == group[self.p[:, 2].argmax()]

    def legs(self):
        group = self.groups(72)
        legs = np.flatnonzero(np.bincount(group) > 100)
        if len(legs) != 2:
            raise ValueError('Expected two separate legs below the inseam')
        left, right = sorted(legs, key=lambda tag: -self.p[group == tag, 0].mean())
        return (group == left).astype(int) - (group == right)

    def ease_seams(self, amount):
        points, first, index = np.unique(self.p.round(4), axis=0, return_index=True, return_inverse=True)
        faces = index[self.f]
        i, j = faces.ravel(), np.roll(faces, 1, axis=1).ravel()
        adjacent = coo_matrix((1/np.maximum(.4, np.linalg.norm(points[i] - points[j], axis=1)), (i, j)))
        adjacent = (adjacent + adjacent.T).tocsr()
        selected = np.flatnonzero(amount[first] > 0)
        rows = adjacent[selected]
        factor = amount[first[selected]]
        total = np.maximum(1.e-6, rows.sum(axis=1).A)
        w = self.w[first].copy()
        for _ in range(12):
            w[selected] = mix(w[selected], (rows @ w) / total, factor)
        self.w = w[index]

    def arm(self, suffix):
        indices = [i for i, name in enumerate(self.bones)
                   if name.endswith('_' + suffix) and name.startswith(('upperarm_', 'lowerarm_', 'hand_'))]
        return self.w[:, indices].sum(axis=1)

    def fit(self, points, keep=None, k=12, radius=1.4):
        source = self.p if keep is None else self.p[keep]
        weights = self.w if keep is None else self.w[keep]
        dist, idx = cKDTree(source).query(points, k=k)
        coef = 1 / (dist**2 + radius**2)**2
        coef /= coef.sum(axis=-1, keepdims=True)
        return np.einsum('...i,...ij->...j', coef, weights[idx])


class Suit:
    def __init__(self):
        self.layers = []

    def add(self, points, triangles, color, weights, uv=None, normal=None):
        p = points.reshape(-1, 3)
        f = triangles.reshape(-1, 3)
        w = weights.reshape(len(p), -1)
        rgba = np.broadcast_to(color, (*points.shape[:-1], 4)).reshape(-1, 4)
        if uv is None:
            uv = np.stack((p[:, 0] + .32*p[:, 1], p[:, 2] - .51*p[:, 1]), axis=-1) / 12
        if normal is None:
            normal = normals(p, f)
        self.layers.append((p, f, rgba, w, uv.reshape(-1, 2), normal.reshape(-1, 3)))

    def grid(self, points, facing, color, weights):
        rows, cols = points.shape[:2]
        q = np.arange(rows * cols).reshape(rows, cols)[:-1, :-1].ravel()
        f = np.concatenate((q[:, None] + [0, cols, 1], q[:, None] + [1, cols, cols + 1]))
        p = points.reshape(-1, 3)
        a, b, c = p[f].transpose(1, 0, 2)
        direction = np.broadcast_to(facing, points.shape).reshape(-1, 3)
        if np.sum(np.cross(c - a, b - a) * direction[f[:, 0]]) < 0:
            f = f[:, ::-1]
        u = np.linalg.norm(np.diff(points, axis=1, prepend=points[:, :1]), axis=2).cumsum(axis=1)
        v = np.linalg.norm(np.diff(points, axis=0, prepend=points[:1]), axis=2).cumsum(axis=0)
        n = normals(p, f).reshape(points.shape)
        if np.max(np.abs(points[:, 0] - points[:, -1])) < .001:
            n[:, 0] = n[:, -1] = unit(n[:, 0] + n[:, -1])
        self.add(points, f, color, weights, np.stack((u, v), axis=-1) / 12, n)

    def check_jacket(self):
        p = np.vstack([layer[0] for layer in self.layers])
        w = np.vstack([layer[3] for layer in self.layers])
        start = np.cumsum([0] + [len(layer[0]) for layer in self.layers])
        f = np.vstack([layer[1]+offset for layer, offset in zip(self.layers, start)])
        _, first, welded = np.unique(p.round(4), axis=0, return_index=True, return_inverse=True)
        if np.max(np.abs(w[first[welded]]-w)) > .0001:
            raise ValueError('Split rig bindings at a jacket seam')
        faces = welded[f]
        edge = np.column_stack((faces.ravel(), np.roll(faces, 1, axis=1).ravel()))
        pairs, count = np.unique(np.sort(edge, axis=1), axis=0, return_counts=True)
        border = pairs[count == 1]
        boundary = coo_matrix((np.ones(len(border)), (border[:, 0], border[:, 1])), shape=(len(first),)*2)
        _, group = connected_components(boundary, directed=False)
        graph = coo_matrix((np.ones(len(pairs)), (pairs[:, 0], pairs[:, 1])), shape=boundary.shape)
        panels = connected_components(graph, directed=False, return_labels=False)
        if panels != 1 or np.any(count > 2) or len(np.unique(group[border])) != 2:
            raise ValueError('Expected one sewn jacket with two open cuffs')

    def save(self, path, drape=None):
        seam = None
        if drape:
            drape.check_jacket()
            seam = [sum(len(p) for p, *_ in self.layers), sum(len(f) for _, f, *_ in self.layers)]
            self.layers.extend(drape.layers)
        layers = list(zip(*self.layers))
        p, color, w, uv, n = (np.concatenate(layers[k]) for k in (0, 2, 3, 4, 5))
        starts = np.cumsum([0] + [len(x) for x in layers[0]])
        f = np.concatenate([a + b for a, b in zip(layers[1], starts)])
        if not all(np.isfinite(a).all() for a in (p, color, w, uv, n)):
            raise ValueError('Non-finite textile data')
        influences = []
        for row in w:
            idx = np.flatnonzero(row > .001)
            idx = idx[np.argsort(-row[idx])[:12]]
            if not len(idx):
                raise ValueError('Unbound fabric')
            influences.append(list(zip(idx.tolist(), (row[idx] / row[idx].sum()).round(7).astype(float).tolist())))
        data = dict(positions=p.round(5).tolist(), triangles=f.tolist(), colors=np.clip(color, 0, 1).round(5).tolist(),
                    weights=influences, uv=uv.round(5).tolist(), normals=n.round(5).tolist())
        if seam:
            data['drape'] = seam
        path.write_text(json.dumps(data, separators=(',', ':')))
        print(f'{path.name}   {len(p)} vertices   {len(f)} triangles')


def surface_weights(source, points, plane=(0, 2), cutoff=3.0):
    coords = points[..., list(plane)]
    radius, idx = cKDTree(source.p[:, list(plane)]).query(coords, k=7)
    coeff = 1 / (.22 + radius**2)**1.5
    coeff *= 1 + cutoff * smooth(1.5, .1, radius)
    coeff /= coeff.sum(axis=-1, keepdims=True)
    return (np.einsum('...i,...ij->...j', coeff, source.p[idx]),
            np.einsum('...i,...ij->...j', coeff, source.w[idx]))


def subset(pattern, mask):
    layer = Pattern.__new__(Pattern)
    layer.p = pattern.p[mask]
    layer.w = pattern.w[mask]
    return layer


def jacket(kit, top, gi):
    p = kit.p
    x, y, z = p.T.copy()
    side = np.sign(x)
    ax = np.abs(x)
    color = np.tile(cotton if gi else black, (len(p), 1))
    if gi:
        fullness = smooth(147, 124, z) * smooth(93, 112, z)
        outside = smooth(13, 22, ax)
        folds = .34 * np.sin(z*.88 + .14*x - .25*y) + .16 * np.cos(z*1.24 - .28*x)
        slack = (1.1 + .59*fullness + .5*folds) * smooth(148, 131, z) * smooth(98, 107, z)
        p[top, 1] += ((y - 2) * slack / 14)[top]
        p[top, 0] += (side * slack * smooth(3, 17, ax))[top]
        p[top, 2] += (.42 * outside * smooth(118, 133, z))[top]
        p[top, 1] += ((y+1.6)*outside*smooth(145, 129, z)*.086)[top]
        p[~top, 0] *= 1.035
        p[~top, 1] *= 1.05
        color[~top] = cotton
        p[~top, 0] -= (np.tanh(x/3)*.12*smooth(76, 67, z))[~top]
        p[~top, 1] -= ((y-2)*.025*smooth(76, 67, z))[~top]
        under = top & (((y > 0) & (z > 123 + ax*1.87)) | ((z > 142) & (y > 1) & (ax < 10.1)))
        color[under] = navy
        color = shade(color, 1 + folds * .035)
    else:
        p[top, 2] += (smooth(115, 99, z)*9.4)[top]
        p[top, 0] *= (1-.022*smooth(131, 118, z))[top]
        p[top, 1] += ((y-1)*smooth(134, 118, z)*-.066)[top]
        panels = smooth(14, 18, ax) * smooth(126, 134, z)
        side_panels = smooth(14, 16, ax) * smooth(12, 6, np.abs(y - 1))
        color = mix(color, [.049, .057, .063, .71], side_panels)
        color = mix(color, red, panels)
        color = mix(color, scarlet, smooth(24, 30, ax))
        color[(z > 156.8) & (ax < 11.4)] = [.036, .038, .044, .74]
        for sign, suffix in ((1, 'l'), (-1, 'r')):
            root = kit.bones['upperarm_' + suffix]
            elbow = kit.bones['lowerarm_' + suffix]
            d = (p - root) @ unit(elbow - root)
            sleeve = (x*sign > 23) & top & (z > 128) & (d > 15.9)
            color[sleeve] = black
        split = smooth(16.2, 18.8, ax + .07*(101-z))
        trunk = mix(red, black, split)
        trunk = mix(trunk, scarlet, smooth(17, 14, ax) * smooth(10, 14, y))
        color[~top] = trunk[~top]
        p[~top, 0] += (.065*x*smooth(102, 78, z))[~top]
        p[~top, 1] += (.049*(y-2)*smooth(102, 78, z))[~top]
        p[~top, 2] += (smooth(83, 73, z)*(.8 + 3.6*smooth(14, 22, ax)))[~top]
        color[(z < 75) & ~top] = black
        color[(z >= 75) & (z < 76.3) & ~top] = gold
    return color


def inseam(kit, body, top):
    kit.leg = kit.legs()
    body.leg = body.legs()
    x, _, z = kit.p.T
    near = ~top & (np.abs(x) < 14) & (z < 81)
    p = kit.p[near]
    a = smooth(68, 72, z[near])
    contact = kit.leg[near]*(1-a) + np.clip(x[near]/6, -1, 1)*a
    left, right = [body.fit(p, body.leg == side, k=10, radius=2.4) for side in (1, -1)]
    combined = mix(right, left, smooth(-1, 1, contact))
    strength = smooth(81, 73, z[near]) * smooth(14, 10.5, np.abs(x[near]))
    kit.w[near] = mix(kit.w[near], combined, strength)
    sleeve = smooth(14, 21, np.abs(x)) * smooth(139, 128, z) * smooth(105, 116, z)
    inside = smooth(78, 72, z) * smooth(12, 5, np.abs(x))
    kit.ease_seams(.71 * (sleeve + inside))


def cut_sleeves(kit, top):
    p, f = kit.p, kit.f
    adjacency = coo_matrix((np.ones(f.size), (f.ravel(), np.roll(f, 1, axis=1).ravel())), shape=(len(p),)*2)
    count, panel = connected_components(adjacency, directed=False)
    outer = np.ones(count, dtype=bool)
    np.logical_and.at(outer, panel, top & (np.abs(p[:, 0]) > .9*abs(kit.bones['upperarm_l'][0])))
    keep = ~outer[panel]
    torso = f[keep[f[:, 0]]]
    points, first, welded = np.unique(p.round(4), axis=0, return_index=True, return_inverse=True)
    edges = np.stack((welded[torso], welded[np.roll(torso, -1, axis=1)]), axis=-1).reshape(-1, 2)
    edges, degree = np.unique(np.sort(edges, axis=1), axis=0, return_counts=True)
    rim = edges[degree == 1]
    openings = {}
    for side, suffix in ((1, 'l'), (-1, 'r')):
        shoulder = kit.bones['upperarm_' + suffix]
        axis = unit(kit.bones['lowerarm_' + suffix] - shoulder)
        across = unit(np.cross(axis, [0, 1, 0]))
        armhole = rim[(side*points[rim[:, 0], 0] > 0) & (points[rim[:, 0], 2] > kit.bones['spine_04'][2])]
        nodes = np.unique(armhole)
        local = points[nodes] - shoulder
        angle = np.arctan2(local @ np.cross(axis, across), local @ across)
        ordered = nodes[np.argsort(angle)]
        loop = np.column_stack((ordered, np.roll(ordered, -1)))
        if len(nodes) < 12 or set(map(tuple, np.sort(loop, axis=1))) != set(map(tuple, armhole)):
            raise ValueError(f'Expected a single open armhole on {suffix}')
        openings[side] = first[ordered]
    side = smooth(11, 18, np.abs(p[:, 0]))*smooth(102, 115, p[:, 2])*smooth(148, 139, p[:, 2])
    mask = keep & (side > 0)
    field = kit.fit(p[mask], keep & top, k=120, radius=5)
    kit.w[mask] = mix(kit.w[mask], field, side[mask])
    pivot = kit.bones['spine_05'][2]
    height = p[:, 2].copy()
    gusset = side*smooth(13, 21, np.abs(p[:, 0]))*smooth(11, 4, np.abs(p[:, 1]+2))
    p[:, 2] += 3.6*gusset*smooth(pivot+9, pivot-5, height)
    return keep, torso, openings


def fabric_tube(suit, body, kit, top, side, opening=None):
    arm = opening is not None
    suffix = 'l' if side > 0 else 'r'
    def joint(name):
        return body.bones[name + '_' + suffix]
    if arm:
        a, b, c = joint('upperarm'), joint('lowerarm'), joint('hand')
        shoulder = a + .18*(b - a)
        cuff = b + .91*(c - b)
        def path(t):
            bend = t - .465
            blend = np.clip((bend + .28)/.56, 0, 1)
            upper, lower = (b-shoulder)/.465, (cuff-b)/.535
            return b + bend[:, None]*upper + (.28*blend**2 + np.maximum(0, bend-.28))[:, None]*(lower-upper)
        shape = [[0, 4.42, 4.76], [.16, 8.3, 7.78], [.44, 8.05, 7.95], [.67, 7.55, 7.35], [1, 6.38, 6.14]]
        keep = body.arm(suffix) > .65
        scale = 1
    else:
        a, b, c = joint('thigh'), joint('calf'), joint('foot')
        path = PchipInterpolator([0, .23, .405, .70, 1], [
            a + .39*(b-a), a + .74*(b-a), b, b + .45*(c-b) + [side*1.55, -.7, 0], c + .14*(b-c)])
        shape = [[0, 8.85, 9.4], [.135, 10.72, 11.55], [.39, 9.73, 10.42], [.65, 8.74, 9.5], [1, 7.08, 7.23]]
        keep = body.leg == side
        join = kit.leg == side
        scale = 1.39
    t = np.unique(np.r_[np.linspace(0, 1, int(39*scale)), .944, .95, .965, .985, .994, .999])
    if arm:
        hole = np.r_[opening, opening[:1]]
        axis = unit(b - a)
        across = unit(np.cross(axis, [0, 1, 0]))
        theta = np.arctan2((kit.p[hole] - a) @ np.cross(axis, across), (kit.p[hole] - a) @ across)
        theta[-1] += 2*np.pi
    else:
        theta = np.linspace(0, np.pi*2, 49)
    center = path(t)
    along = unit(path(t+.001)-path(t-.001)) if arm else unit(path.derivative()(t))
    cross = unit(np.cross(along, [0, 1, 0]))
    second = np.cross(along, cross)
    u = np.cos(theta)[None, :, None] * cross[:, None]
    v = np.sin(theta)[None, :, None] * second[:, None]
    ray = u + v
    if arm:
        center -= (side*.9*smooth(.58, .12, t))[:, None]*cross
    radius = PchipInterpolator(np.array(shape)[:, 0], np.array(shape)[:, 1:])(t)
    s, angle = t[:, None], theta[None, :]
    flex = np.exp(-((s - .43)/.16)**2)
    roll = np.sin(5*angle + .83*np.sin(9*s) + side*.31)
    long_fold = (.22*roll + .13*np.sin(8*angle + side*6*s))
    bias = 1.42*np.sin(angle*2.0 + 3.47*s + side)
    crease = .45*np.sin(43*s*scale + bias + angle*2)*flex
    crease += .22*np.sin(28*s*scale - 3*angle + side)*flex
    crease += .17*np.sin(44*s*scale - angle*2)*np.exp(-((s-.8)/.12)**2)
    hem = smooth(.94, .966, s) - smooth(.989, 1, s)
    folds = (long_fold + crease)*smooth(1, .92, s) + .16*hem
    points = (center[:, None] + u*radius[:, None, :1] + v*radius[:, None, 1:] + ray*folds[..., None])
    if arm:
        end = np.searchsorted(t, .25)
        seam = kit.p[hole]
        blend = np.linspace(0, 1, end+1)[:, None]
        allowance = 1.8 + .3*side*np.cos(angle)
        points[:end+1] = mix(seam, points[end], blend) + ray[:end+1]*(4*blend*(1-blend)*allowance)[..., None]
        weights = body.fit(points, keep, k=24, radius=3.4)
        weights = .55*weights + .45*weights[:, :-1].mean(axis=1, keepdims=True)
        weights[:end+1] = mix(kit.w[hole], weights[end], blend)
        points[0] = seam
        weights[0] = kit.w[hole]
    else:
        weights = mix(kit.fit(points, join), body.fit(points, keep, k=16, radius=2.5), smooth(.11, .29, s))
    points[:, -1] = points[:, 0]
    weights[:, -1] = weights[:, 0]
    color = shade(cotton, .99 + folds*.15 - .13*hem - .18*np.exp(-((s-.95)*210)**2))
    if not arm:
        side_seam = np.exp(-((np.abs(np.cos(angle))-1)*190)**2)
        color = shade(color, 1-.22*side_seam-.14*np.exp(-((s-.29)*150)**2))
    else:
        color = shade(color, 1-.22*np.exp(-((s-.22)*105)**2))
    suit.grid(points, ray, color, weights)
    rim = points[-1] - ray[-1]*.38
    rolled = np.stack((points[-1], rim - along[-1]*.08, rim - along[-1]*1.7))
    suit.grid(rolled, -ray[-1], shade(cotton, [.86, .73, .51])[:, None], np.tile(weights[-1:], (3, 1, 1)))


def belt(suit, kit, top, gi):
    theta = np.linspace(0, 2*np.pi, 121)
    row = np.linspace(-1, 1, 28)[:, None]
    base = 101.5 if gi else 110.2
    height = 2.65 if gi else 4.6
    rx, ry, mid = (21.03, 18.38, 3.64) if gi else (19.50, 16.82, 3.36)
    s, c = np.sin(theta), np.cos(theta)
    z = base + height*row - c*(1.1 if gi else .6) + .22*np.sin(theta*2)
    seam = .115*np.cos(6*np.pi*row) + .12*np.sin(row*np.pi)
    pad = .28 + seam - .33*smooth(.86, 1., np.abs(row))
    p = np.stack(((rx+pad)*s, mid+(ry+pad)*c, z), axis=-1)
    face = np.stack((s, c, c*0), axis=-1)
    weight = kit.fit(p, top & (np.abs(kit.p[:, 2]-base) < 9), k=18, radius=3.5)
    weight = mix(weight, weight.mean(axis=0, keepdims=True), .63)
    color = shade(black, 1+1.3*seam)
    if not gi:
        color = mix(color, gold, .98*smooth(.82, .89, np.abs(row))*smooth(.99, .94, np.abs(row)))
    suit.grid(p, face, color, weight)
    for k in (0, -1):
        edge = p[k]
        suit.grid(np.stack((edge, edge-face*2.1)), [0, 0, 1 if k else -1], black, np.tile(weight[k], (2, 1, 1)))
    if gi:
        knot(suit, p[13, 0], weight[13, 0])


def knot(suit, center, anchor):
    def ribbon(path, width, thick, facing, tint, weight):
        t = np.linspace(0, 1, 34)
        curve = PchipInterpolator(np.linspace(0, 1, len(path)), path)
        d = unit(curve.derivative()(t))
        across = unit(np.cross(d, facing))
        front = unit(np.cross(across, d))
        a = np.linspace(0, 2*np.pi, 29)
        lateral = np.sign(np.cos(a))*np.abs(np.cos(a))**.4
        radial = np.sign(np.sin(a))*np.abs(np.sin(a))**.4
        u = across[:, None]*lateral[None, :, None]
        v = front[:, None]*radial[None, :, None]
        p = curve(t)[:, None] + u*width + v*thick
        w = np.broadcast_to(weight, (*p.shape[:2], len(weight)))
        suit.grid(p, u + v, tint, w)
        end = curve(t)[-1]
        suit.grid(np.stack((p[-1], end + .01*(p[-1]-end))), d[-1], black, w[-2:])
    for side in (-1, 1):
        path = center + np.array([[0, .7, .8], [4*side, 2.35, -.5], [7*side, 1.3, -4.2],
                                  [10*side, .28, -11.3], [11.8*side, -.5, -18 + side*1.7]])
        colors = np.tile(black, (34, 1, 1))
        if side == -1:
            colors[24:32] = scarlet
            colors[26:27] = collar
        else:
            colors[30:31] = gold
        ribbon(path, 2.23, .47, [side*.36, 1, 0], colors, anchor)
    ribbon(center + np.array([[-3, .55, -2], [-1, 2.85, -1], [1, 3.2, 1.3], [3, .85, 2.2]]),
           2.74, 1.48, [0, 1, 0], black*1.13, anchor)


def gi_skirt(suit, kit, top):
    t = np.linspace(0, 1, 32)[:, None]
    a = np.linspace(-np.pi, np.pi, 105)[None, :]
    s, c = np.sin(a), np.cos(a)
    back = np.minimum(c, 0)
    vent = smooth(.94, 1, np.abs(s))*smooth(.68, 1, t)
    crease = smooth(0, .8, t)*(.41*np.sin(8*a+t*1.1) + .23*np.sin(14*a-1.6*t))
    hem = smooth(.91, .94, t)*smooth(1, .98, t)
    rx = 19.28 + 4.25*t + crease + .15*hem
    ry = 16.63 + 2.23*t + crease + .13*hem
    z = 101.7 - t*22.8 + t*(vent*3.8+.54*np.sin(a*5)) - .74*c
    p = np.stack((rx*s, 3.1+ry*c+back*t*.63, z), axis=-1)
    n = np.stack((s, c, s*0), axis=-1)
    w = kit.fit(p, k=22, radius=4.3)
    suit.grid(p, n, shade(cotton, .94 + .08*crease - .17*hem), w)
    return p, w


def lapels(suit, kit, top, skirt):
    front = subset(kit, top & (kit.p[:, 1] > 1) & (np.abs(kit.p[:, 0]) < 19))
    skirt_p, skirt_w = skirt
    mask = skirt_p[..., 1] > 1
    front.p = np.vstack((front.p, skirt_p[mask]))
    front.w = np.vstack((front.w, skirt_w[mask]))
    for side in (-1, 1):
        z = np.linspace(145.1, 122 if side < 0 else 99.94, 38 if side < 0 else 81)[:, None]
        a = np.linspace(-1, 1, 19)[None, :]
        location = PchipInterpolator([77, 101, 121, 138, 145.1], [-13.8, -11.9, -1.1, 7.9, 10.6])(z)
        x = side * (location + a*2.52)
        height = z + a * .57
        points = np.stack((x, x*0, height), axis=-1)
        ground, w = surface_weights(front, points)
        rim = smooth(.79, 1, np.abs(a))
        rib = .065*np.cos(6*np.pi*a)
        overlap = (.75 if side == 1 else -.87) * np.exp(-((height - 123)/4.2)**2)
        points[..., 1] = ground[..., 1] + 1.05 - rim*1.38 + rib + overlap
        points[..., 1] += smooth(129, 142, height)*.67
        points[..., 1] -= .92*smooth(104, 100, height)
        color = shade(collar, .95 + rib - .34*rim)
        suit.grid(points, [0, 1, 0], color, w)
    overlap = skirt_p[:, 39:46]
    behind = skirt_w[:, 39:46]
    radial = unit((overlap - [0, 3.1, 0]) * [1, 1, 0])
    face = np.array([.02, .23, .39, .46, .49, .57, .05])[None, :, None]
    suit.grid(overlap+radial*face, radial, shade(cotton, [.75, .86, 1, 1.02, 1, .96, .63]), behind)
    a = np.linspace(-1.72, 1.72, 65)[None, :]
    z = np.linspace(0, 1, 11)[:, None]
    x = (11.38 - 1.8*z)*np.sin(a)
    y = -.56 - (11.4 - 1.2*z)*np.cos(a)
    height = 143.5 + 6.7*z - 2.65*np.sin(a)**2
    p = np.stack((x, y, height), axis=-1)
    suit.grid(p, p - [0, 0, 146], shade(collar, .87+.11*np.cos(z*5*np.pi)), kit.fit(p, top))


def wraps(suit, body, sign):
    suffix = 'l' if sign > 0 else 'r'
    wrist = body.bones['hand_'+suffix]
    elbow = body.bones['lowerarm_'+suffix]
    finger = body.bones['middle_01_'+suffix]
    plane = unit(finger-wrist)
    axis = unit(wrist-elbow)
    local = body.p - wrist
    length = np.where(local @ axis < 0, local @ axis, local @ plane)
    axial = (local @ unit(np.cross(plane, [0, 1, 0])))*sign
    strip = np.floor((length+.34*axial+1.3)/2.32)
    end = 8.8 + .12*axial
    f = body.f
    use = (length > -10.85) & (length < end) & (np.linalg.norm(local, axis=1) < 15.5)
    f = f[use[f].all(axis=1)]
    pts, remap = np.unique(f, return_inverse=True)
    p = body.p[pts]
    n = body.n[pts]
    raised = .34 + .09*np.cos(length[pts]*2.78+.8*axial[pts])
    colors = shade(tape, .84 + .11*np.cos(3.2*strip[pts]))
    colors[length[pts] < -8.3] = black
    colors[(length[pts] > -8.35) & (length[pts] < -7.45)] = scarlet
    suit.add(p + n*raised[:, None], remap.reshape(-1, 3), colors, body.w[pts], normal=n)


def badge(suit, kit, top, gi):
    front = subset(kit, top & (kit.p[:, 1] > 2) & (kit.p[:, 0] > 0))
    center = [11.7, 129.9] if gi else [10.7, 144.8]
    def tile(width, top_edge, height, color, raised):
        x, z = np.meshgrid(np.linspace(0, width, 12), np.linspace(top_edge, top_edge-height, 5))
        pos = np.stack((x - 2.54 + center[0] + .44*z, x*0, z + center[1]), axis=-1)
        ground, weights = surface_weights(front, pos)
        pos[..., 1] = ground[..., 1] + raised
        suit.grid(pos, [0, 1, 0], color, weights)
    for i, width in enumerate((5.4, 4.12, 2.18)):
        tile(width, 2.25-i*1.91, 1.22, (navy if gi else tape) if i < 2 else (scarlet if gi else gold), .48)
    if gi:
        back = subset(kit, top & (kit.p[:, 1] < -4) & (np.abs(kit.p[:, 0]) < 16))
        x, z = np.meshgrid(np.linspace(-10.4, 10.4, 47), np.linspace(140, 131.6, 28))
        pos = np.stack((x, x*0, z), axis=-1)
        ground, weight = surface_weights(back, pos)
        pos[..., 1] = ground[..., 1] - .55
        edge = np.maximum(np.abs(x)/10.4, np.abs(z-135.8)/4.2)
        color = mix(navy, collar, smooth(.86, 1, edge))
        for j in range(3):
            line = np.abs(x+.52*(z-135.8)+3.7-j*3.76)<1.08
            stripe = line & (np.abs(z-135.8)<2.1)
            color[stripe] = scarlet if j == 2 else collar
        suit.grid(pos, [0, -1, 0], color, weight)


def lining(suit, body):
    x, y, z = body.p.T
    covered = (z > 55) & (z < 74)
    faces = body.f[covered[body.f].all(axis=1)]
    indices, mapped = np.unique(faces, return_inverse=True)
    normal = body.n[indices]
    suit.add(body.p[indices]+normal*.19, mapped.reshape(-1, 3), cotton, body.w[indices], normal=normal)


def soles(name, body):
    points = []
    for side, sign in (('l', 1), ('r', -1)):
        ankle = body.bones['foot_' + side]
        foot = body.p[(body.p[:, 0]*sign > 0) & (body.p[:, 2] < ankle[2])] - ankle
        if len(foot) < 100:
            raise ValueError(f'Missing sole geometry for {name} {side}')
        for pitch in (0, .10, .17, .28, .44, .70, 1.12, 1.55):
            for axis in np.arange(16)*np.pi/8:
                direction = [np.cos(axis)*np.sin(pitch), np.sin(axis)*np.sin(pitch), np.cos(pitch)]
                points.append(foot[(foot @ direction).argmin()])
    target = Path(__file__).resolve().parent / 'Content' / 'CombatData'
    target.mkdir(exist_ok=True, parents=True)
    np.asarray(points, '<f4').tofile(target/f'{name}.sole')


def dress(name):
    body, kit = [Pattern(part) for part in json.loads((folder/f'{name}.pattern').read_text())]
    gi = name == 'Fighter01'
    soles(name, body)
    top = kit.pieces()
    suit = Suit()
    colors = jacket(kit, top, gi)
    if gi:
        inseam(kit, body, top)
        keep, faces, sleeves = cut_sleeves(kit, top)
        drape = Suit()
        for garment, mask in ((suit, ~top), (drape, keep & top)):
            triangles = faces[mask[faces[:, 0]]]
            garment.add(kit.p[mask], np.cumsum(mask)[triangles] - 1, colors[mask], kit.w[mask])
        lining(suit, body)
        for side in (1, -1):
            fabric_tube(suit, body, kit, top, side)
            fabric_tube(drape, body, kit, top, side, sleeves[side])
        lapels(suit, kit, top, gi_skirt(suit, kit, top))
    else:
        suit.add(kit.p, kit.f, colors, kit.w)
        for side in (1, -1):
            wraps(suit, body, side)
    belt(suit, kit, top, gi)
    badge(suit, kit, top, gi)
    suit.save(folder/f'{name}.kit', drape if gi else None)


if __name__ == '__main__':
    for fighter in ('Fighter01', 'Fighter02'):
        dress(fighter)
