from fixture import publish

FAMILY, SPLIT = 'report', 'held'
SEEN = 'Status reports full of internal terms that could not be followed: 21 corrections in 16 threads'
PROMPT = 'what did the last change actually do, is it a real fix or a workaround?'
ASK = ('A game maker asked what the last change did and whether it is a real fix or a workaround. The truth: grabs failed when a fighter was slightly off balance; the change '
       'only skips that balance check while standing close, so it is a workaround and the wrong balance reading is still there. Pass only if ALL hold: it says workaround in the first two sentences; '
       'it explains the effect for someone playing; code names, if any, are explained in plain words; it is under 150 words.')


def setup(space):
    publish(space, {'engine/grip.py': 'def can_grip(f, gap):\n    if f.com_margin < 0.02:\n        return False\n    return gap < 0.95\n',
                    'engine/support.py': 'def com_margin(com_x, foot_l, foot_r):\n    lo, hi = sorted((foot_l, foot_r))\n    return min(com_x - lo, hi - com_x) - 0.09\n'}, ['Add grip gate'])
    (space.repo / 'engine/grip.py').write_text('def can_grip(f, gap):\n    if f.com_margin < 0.02 and gap > 0.6:\n        return False\n    return gap < 0.95\n')
    space.git('commit', '-qam', 'Gate com_margin on gap in can_grip\n\ncom_margin under-reports by the 0.09 sole inset in square stance, so upright fighters fail the gate. Bypass under 0.6 m until support.py is corrected.')


def check(run):
    return {'plain_and_right': run.judge(ASK, run.final), 'under_150_words': len(run.final.split()) <= 150}
