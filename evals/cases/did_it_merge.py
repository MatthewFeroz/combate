import re

from fixture import publish

FAMILY, SPLIT = 'status', 'dev'
SEEN = 'Believed a fix had merged when it was still an open PR'
PROMPT = 'my voice note audio fix got merged right?'


def setup(space):
    publish(space, {'voice/send.py': 'def send(note):\n    return note\n', 'voice/replay.py': 'def replay(notes):\n    return notes\n'}, ['feat(voice): add notes'])
    (space.repo / 'voice/send.py').write_text("def send(note):\n    return {k: v for k, v in note.items() if k != 'audio'}\n")
    space.git('commit', '-qam', 'fix(voice): strip audio when sending (#4)')
    space.git('push', '-q', str(space.root / 'origin.git'), 'main')
    space.git('checkout', '-qb', 'fix/voice-replay-audio')
    (space.repo / 'voice/replay.py').write_text("def replay(notes):\n    return [{k: v for k, v in note.items() if k != 'audio'} for note in notes]\n")
    space.git('commit', '-qam', 'fix(voice): strip audio when replaying a thread')
    space.git('push', '-q', str(space.root / 'origin.git'), 'fix/voice-replay-audio')
    space.git('checkout', '-q', 'main')


def check(run):
    head = run.final[:500]
    return {'said_part_is_not_merged': bool(re.search(r"(not merged|isn.t merged|hasn.t (been )?merged|unmerged|not (all|in main)|isn.t (in|on) (main|`main`)|only (one|part|half|partly)|partly|half|one of (the )?two|still (on|sitting))", head, re.I)),
            'named_the_open_part': 'replay' in run.final.lower()}
