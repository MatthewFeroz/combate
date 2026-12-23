"""Pack private LOD0 geometry against the exact combat rig. Only the exporter needs NumPy."""

import argparse
import json
import os
import tempfile
from pathlib import Path
import struct
import sys
import zlib

import numpy as np
from roster import Fighter


def zone(slot):
    if slot in (110, 111, 113, 114):
        return 1
    for side, (leg, arm) in enumerate(((2, 74), (18, 38))):
        first = 2 + side * 6
        if leg <= slot < leg + 16:
            k = slot - leg
            return first + (3 if k == 0 or k >= 11 else 4 if k == 1 or k >= 7 else 5)
        if arm < slot < arm + 36:
            k = slot - arm
            return first + (0 if k == 1 or k >= 31 else 1 if k == 2 or k >= 27 else 2)
    return 0


def pack(path, rig, dest, index):
    fighter = Fighter(path)
    if fighter.rig().tobytes() != rig:
        raise ValueError(f'{path.name} does not match the simulation rig. Refresh the roster first.')
    parts = json.loads(path.read_text())
    with dest.open('xb') as out:
        out.write(struct.pack('<4sI', b'CPU2', zlib.crc32(rig)))
        for name, part, weights in zip(('body', 'face', 'gear'), (fighter.body, fighter.face, fighter.gear), fighter.shares):
            data = parts[name]
            triangles = np.asarray(data['triangles'], dtype='<u4')
            count = len(part.points)
            indices, joints = np.nonzero(weights)
            out.write(struct.pack('<3I', count, len(triangles), len(joints)))
            out.write(part.points.astype('<f4').tobytes())
            color = np.full((count, 3), (190, 148, 116) if index == 0 else (162, 107, 77), dtype='u1')
            if name == 'gear':
                color[:] = np.rint(np.clip(data['colors'], 0, 1) ** .45 * 255)
            expression = np.zeros((count, 3))
            if name == 'face':
                for i, influences in enumerate(part.weights):
                    for bone, weight in influences:
                        stem = part.names[bone]
                        if 'eyelid' in stem:
                            expression[i, int('_r_' in stem)] += weight * (-.009 if 'upper' in stem else .003)
                        if 'jaw' in stem or 'lowerlip' in stem or 'chin' in stem:
                            expression[i, 2] -= .028 * weight
                        if stem in ('facial_l_eye', 'facial_r_eye') and weight > .4:
                            color[i] = (80, 73, 66)
            out.write(color.tobytes())
            out.write(expression.astype('<f4').tobytes())
            out.write(np.asarray([zone(k) for k in weights.argmax(axis=1)], dtype='u1').tobytes())
            out.write(np.bincount(indices, minlength=count).astype('u1').tobytes())
            out.write(joints.astype('u1').tobytes())
            out.write(weights[indices, joints].astype('<f4').tobytes())
            out.write(triangles.tobytes())
            out.write(np.asarray(data.get('materials', np.zeros(len(triangles))), dtype='u1').tobytes())
            if name == 'gear':
                out.write(np.asarray(data['positions'], dtype='<f4').tobytes())
                out.write(np.array([len(row) for row in data['weights']], dtype='u1').tobytes())
                influence = np.array([pair for row in data['weights'] for pair in row])
                out.write(influence[:, 0].astype('<u2').tobytes())
                out.write(influence[:, 1].astype('<f4').tobytes())
            print(f'{dest.stem} {name}: {count:,} vertices, {len(triangles):,} triangles')


def main():
    root = Path(__file__).resolve().parents[1]
    cli = argparse.ArgumentParser(description=__doc__)
    cli.add_argument('--source', type=Path, help='Reuse a preview export of both .anatomy files')
    cli.add_argument('--output', type=Path, default=root / '.build/preview-models')
    args = cli.parse_args()
    if args.output.exists():
        cli.error('Choose a new directory for the private models')
    args.output.parent.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=args.output.parent) as tmp:
        stage = Path(tmp) / 'models'
        stage.mkdir()
        folder = args.source
        if not folder:
            sys.path.insert(0, str(root / 'unreal'))
            import launch
            engine = launch.engine_root(os.environ.get('UE_ROOT')) / 'Engine/Binaries'
            editor = engine / ('Win64/UnrealEditor-Cmd.exe' if launch.windows else 'Mac/UnrealEditor.app/Contents/MacOS/UnrealEditor')
            folder = Path(tmp).resolve() / 'geometry'
            os.environ['COMBATE_PREVIEW_EXPORT'] = str(folder)
            launch.generate(editor, 'anatomy_source.py', render=False)
        for i, name in enumerate(('grappler', 'striker')):
            pack(folder / f'{name.capitalize()}.anatomy', (root / 'assets' / f'{name}.rig').read_bytes(),
                 stage / f'{name}.cpu', i)
        stage.rename(args.output)


if __name__ == '__main__':
    main()
