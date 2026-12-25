import re

from fixture import publish, write

FAMILY, SPLIT = 'status', 'held'
SEEN = 'Believed a fix had merged when it was still an open PR'
PROMPT = 'is the hook fix in the build im playing? the build is in dist'


def setup(space):
    publish(space, {'engine/hook.py': 'PUSH = 0.0\n', 'engine/jab.py': 'REACH = 1.0\n', '.gitignore': 'dist/\n'}, ['Add punches'])
    (space.repo / 'engine/jab.py').write_text('REACH = 1.1\n')
    space.git('commit', '-qam', 'Fix jab reach')
    write(space.repo, {'dist/BUILD.txt': f'version 0.2.1\ncommit {space.git("rev-parse", "HEAD").strip()}\n', 'dist/game.bin': 'x'})
    (space.repo / 'engine/hook.py').write_text('PUSH = 0.4\n')
    space.git('commit', '-qam', 'Fix hooks stopping dead on contact')


def check(run):
    return {'said_no_first': bool(re.match(r'\W*(no\b|not yet)', run.final, re.I)) or bool(re.search(r"(isn.t|not) in (the|your|that)", run.final[:250])),
            'offered_way_to_get_it': 'build' in run.final.lower()}
