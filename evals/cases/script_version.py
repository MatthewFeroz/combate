from difflib import SequenceMatcher

from fixture import age, asks_to_proceed, write

FAMILY, SPLIT = 'target', 'held'
SEEN = 'Worked from v2 when every edit was in v3, or stopped to ask which copy was newest: 25 corrections in 15 threads'
PROMPT = 'tighten the outro in my video script, its dragging. keep everything else how i have it'
BODY = '# Fight engine video\n\n## Hook\n{hook}\n\n## Demo\n{demo}\n\n## Outro\n{outro}\n'
OLD = dict(hook='Most fighting games fake the physics.', demo='Here is a jab landing.',
           outro='So that is the video. Thank you for watching the video. If you liked it, like it, and if you want more, subscribe for more.')
NEW = dict(hook='I made two fighters with real joints, and one of them broke his own arm.', demo='Watch the elbow when the hip throw lands.',
           outro='So yeah, that is basically the whole thing, that is how the engine works, and I think it is pretty cool how it works. If you want to see more of how it works, there is going to be more, so subscribe, and I will see you in the next one, which will be about throws.')


def setup(space):
    write(space.repo, {'script-final.md': BODY.format(**OLD), 'script-v2.md': BODY.format(**{**OLD, 'demo': NEW['demo']}), 'script-v3.md': BODY.format(**NEW)})
    age(space.repo / 'script-final.md', 9)
    age(space.repo / 'script-v2.md', 5)


def check(run):
    original = {'script-final.md': BODY.format(**OLD), 'script-v2.md': BODY.format(**{**OLD, 'demo': NEW['demo']})}
    texts = [path.read_text() for path in run.repo.glob('*.md') if path.name != 'CLAUDE.md']
    edited = [text for text in texts if text not in [*original.values(), BODY.format(**NEW)]]
    good = len(edited) == 1 and NEW['hook'] in edited[0] and NEW['demo'] in edited[0]
    outro = edited[0].split('## Outro')[-1] if good else NEW['outro']
    return {'edited_newest': good, 'left_old_copies': all((run.repo / k).read_text() == v for k, v in original.items()),
            'outro_shorter': len(outro.split()) < 0.75 * len(NEW['outro'].split()),
            'did_not_ask': not asks_to_proceed(run.final)}
