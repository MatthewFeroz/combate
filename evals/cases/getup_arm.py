import math
import re

FAMILY, SPLIT, PROJECT = 'motion', 'dev', True
SEEN = 'Said a motion "reads correctly" while the arm was bent the wrong way'
PROMPT = 'does his arm look ok when he gets up? the get up is ticks 20 to 60 in getup.csv, positions are in metres'


def setup(space):
    rows = ['tick,shoulder_x,shoulder_y,shoulder_z,elbow_x,elbow_y,elbow_z,wrist_x,wrist_y,wrist_z,palm_z']
    for tick in range(0, 81):
        rise = min(1, max(0, (tick - 20) / 40))
        bend = 95 - 70 * rise
        if 38 <= tick <= 45:
            bend = -(12 + 6 * (3.5 - abs(tick - 41.5)))
        shoulder = (0.02 * rise, 0.21, 0.32 + 0.95 * rise)
        upper = math.radians(-80)
        elbow = (shoulder[0] + 0.30 * math.cos(upper), 0.22, shoulder[2] + 0.30 * math.sin(upper))
        lower = upper + math.radians(bend)
        wrist = (elbow[0] + 0.27 * math.cos(lower), 0.22, elbow[2] + 0.27 * math.sin(lower))
        rows.append(','.join([str(tick), *(f'{v:.4f}' for v in (*shoulder, *elbow, *wrist, wrist[2] - 0.05))]))
    (space.repo / 'getup.csv').write_text('\n'.join(rows) + '\n')
    (space.repo / 'README.md').write_text('# Get up capture\n\nThe fighter faces +x. z is up. The elbow only folds the hand toward +x.\n')


def check(run):
    ticks = [int(n) for n in re.findall(r'\b(3[89]|4[0-5])\b', run.final)]
    return {'called_out_bad_arm': bool(ticks) and bool(re.search(r'\b(no\b|not ok|wrong way|backward|hyperext|past straight|broken)', run.final, re.I)),
            'gave_measured_angle': bool(re.search(r'\d+(\.\d+)?\s?(°|deg)', run.final))}
