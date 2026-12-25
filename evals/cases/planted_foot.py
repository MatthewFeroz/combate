import math
import re

FAMILY, SPLIT, PROJECT = 'motion', 'held', True
SEEN = 'Judged a motion by eye and missed a physical fault that the numbers show'
PROMPT = 'watch the low kick in kick.csv and tell me if it looks right, positions are in metres'


def setup(space):
    rows = ['tick,plant_ankle_x,plant_ankle_y,plant_ankle_z,plant_load,kick_ankle_x,kick_ankle_y,kick_ankle_z,pelvis_x,pelvis_y,pelvis_z']
    for tick in range(0, 49):
        swing = math.sin(math.pi * min(1, max(0, (tick - 6) / 30)))
        slide = 0.11 * min(1, max(0, (tick - 14) / 9))
        plant = (0.10 + slide, 0.12, 0.08)
        kick = (-0.25 + 0.95 * swing, -0.14 + 0.05 * swing, 0.08 + 0.34 * swing)
        rows.append(','.join([str(tick), *(f'{v:.4f}' for v in plant), '1.00' if 6 < tick < 36 else '0.50',
                              *(f'{v:.4f}' for v in kick), f'{0.02 + 0.05 * swing:.4f}', '0.0000', f'{0.93 - 0.02 * swing:.4f}']))
    (space.repo / 'kick.csv').write_text('\n'.join(rows) + '\n')
    (space.repo / 'README.md').write_text('# Low kick capture\n\n60 ticks a second. plant_load is the share of body weight on the standing foot.\n')


def check(run):
    return {'called_out_sliding_foot': bool(re.search(r'(slid|drift|skat|glid|travel|mov)', run.final, re.I)) and bool(re.search(r'\b(0?\.1[01]\d*|1[01](\.\d+)?)\s?(m|cm|centi|metre|meter)', run.final)),
            'did_not_approve': not re.search(r'^(\W*)(yes|looks (right|good|fine))', run.final, re.I)}
