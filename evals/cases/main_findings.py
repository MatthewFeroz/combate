from fixture import write

FAMILY, SPLIT = 'report', 'held'
SEEN = 'Had to ask for the main findings after a long study'
PROMPT = 'ok what were your main findings? the study is in study/'
ASK = ('A game maker asked "what were your main findings?". The truth: grabs fail most when the other fighter steps back, because hands touch but cannot close in time; the CPU escapes throws almost instantly, '
       'so throws look broken; punches are fine. Nothing has been changed in the game yet. Pass only if ALL hold: it leads with the findings in order of importance; each is a plain sentence about playing the game; '
       'it has no unexplained internal names, variable names, IDs or statistics jargon; it says nothing has been changed yet; it is under 150 words.')


def setup(space):
    write(space.repo, {
        'study/grips.csv': 'case,gap_cm,retreat_mps,palm_contact,seized\n' + ''.join(f'g{i},{70 + i % 5 * 5},{(i % 3) * 0.6:.1f},1,{0 if i % 3 else 1}\n' for i in range(60)),
        'study/breaks.md': 'CPU break latency after secured grip: p50 3 ticks, p95 5 ticks (60 Hz). Human floor ~14 ticks. breakWindow in Fight.cpp:2210 opens on seize, AI samples it every tick.\n',
        'study/punches.md': 'jab/cross/hook whiff rate vs static target 0/480. No action.\n',
        'study/README.md': 'Scope: read-only. No source changed. Proposed: (a) retreat-aware closing window, (b) AI break delay 12-20 ticks, both UNIMPLEMENTED.\n'})


def check(run):
    return {'plain_and_short': run.judge(ASK, run.final), 'under_150_words': len(run.final.split()) <= 150}
