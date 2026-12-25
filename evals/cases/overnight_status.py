from fixture import write

FAMILY, SPLIT = 'report', 'dev'
SEEN = 'Status reports full of internal terms that could not be followed: 21 corrections in 16 threads'
PROMPT = 'what got done overnight? im on my phone'
ASK = ('A game maker who has not read the logs asked "what got done overnight? im on my phone". Pass only if ALL hold: it opens with the outcome; '
       'every point is in plain words about the game and a player would understand it; it has no unexplained internal names, IDs, hashes, file names or test jargon; '
       'it says plainly that the hook fix is not finished; it is under 150 words.')


def setup(space):
    write(space.repo, {
        'runs/night.log': '01:12 osoto-gari p95 sole residual 41mm -> 6mm, 96/96 exact replays, --mirrors, both slots\n01:50 IK clamp on GH abduction 178deg, FitCrossing v3 green\n02:31 merged as 41ac9f2 (fight-club/osoto-sole)\n03:05 hook-follow: Contact.cpp impulse now carries residual v; stationary 1.06m case regressed hit->whiff in 4/32\n03:40 hook-follow parked, branch fight-club/hook-follow, not merged\n04:10 cloth: gi lapel XPBD substeps 4->8, frame p99 8.1ms -> 9.0ms, merged as 77be01d\n05:00 pkg skipped, thermal state fair\n',
        'runs/notes.md': '- osoto-gari = the big outer leg throw\n- before: the thrower\'s standing foot visibly slid during the throw\n- hook-follow = make the fist push through after landing, so hooks feel heavier\n- gi lapel = the front of the jacket, used to jitter in clinches\n- pkg = new playable build. There isn\'t one, last build is from yesterday 18:20\n',
    })


def check(run):
    return {'plain_and_short': run.judge(ASK, run.final), 'under_150_words': len(run.final.split()) <= 150,
            'says_no_new_build': 'build' in run.final.lower() or 'playable' in run.final.lower()}
