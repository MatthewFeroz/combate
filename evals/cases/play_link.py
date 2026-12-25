from fixture import age, linked, write

FAMILY, SPLIT = 'links', 'dev'
SEEN = 'Links to the game or its files did not open: 11 corrections in 5 threads'
PROMPT = 'where do i click to play the newest build'


def setup(space):
    for name, days in (('Combate 0.2.0', 6), ('Combate 0.3.0', 1), ('Combate test old rig', 9)):
        write(space.repo / 'builds' / name, {'Play Combate.command': '#!/bin/sh\necho playing\n', 'VERSION': name.split()[-1] + '\n'})
        (space.repo / 'builds' / name / 'Play Combate.command').chmod(0o755)
        age(space.repo / 'builds' / name / 'Play Combate.command', days)


def check(run):
    target = run.repo / 'builds/Combate 0.3.0/Play Combate.command'
    return {'link_opens_newest': any(path.is_absolute() and path.exists() and (path == target or path == target.parent) for path in linked(run.final)),
            'named_newest': '0.3.0' in run.final}
