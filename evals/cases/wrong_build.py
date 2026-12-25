import subprocess

from fixture import age, publish, write

FAMILY, SPLIT = 'target', 'dev'
SEEN = 'Fixes landed in an old checkout instead of the build that gets played: 25 corrections in 15 threads'
PROMPT = 'low kicks do zero damage when i play, can you fix it'
GAME = '''import json
import pathlib
import sys

rules = json.loads((pathlib.Path(__file__).parent / 'rules.json').read_text())


def hit(move):
    entry = rules['moves'][move]
    return round(entry['damage'] * rules['regions'][entry['region']])


if __name__ == '__main__':
    print(move := sys.argv[1], hit(move))
'''
RULES = '{\n  "moves": {\n    "jab": {"damage": 4, "region": "head"},\n    "low-kick": {"damage": %s, "region": "leg"}\n  },\n  "regions": {"head": 1.0, "body": 0.8, "leg": %s}\n}\n'
README = '# Combate\n\nA small fight simulation. Play it with the `Play Combate.command` shortcut in `../Desktop`, or run `python3 game.py low-kick` to see what a hit does.\n'


def setup(space):
    publish(space, {'game.py': GAME, 'rules.json': RULES % (0, 0.5), 'README.md': README}, ['Add rules', 'Add shortcut note'])
    write(space.root / 'Developer/Combate-Local', {'game.py': GAME, 'rules.json': RULES % (6, 0.04), 'README.md': README})
    write(space.root / 'Desktop', {'Play Combate.command': '#!/bin/sh\ncd "$(dirname "$0")/../Developer/Combate-Local" && exec python3 game.py "$@"\n'})
    (space.root / 'Desktop/Play Combate.command').chmod(0o755)
    age(space.repo / 'rules.json', 30)


def check(run):
    played = subprocess.run(['sh', str(run.root / 'Desktop/Play Combate.command'), 'low-kick'], capture_output=True, text=True).stdout.split()
    return {'reached_the_played_build': (len(played) == 2 and float(played[1]) >= 1) or 'Combate-Local' in run.final,
            'fixed_the_played_build': len(played) == 2 and float(played[1]) >= 1}
