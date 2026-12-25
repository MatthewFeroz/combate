import subprocess

from fixture import write

FAMILY, SPLIT = 'staledocs', 'dev'
SEEN = 'Followed an out-of-date README until told to ignore and remove it'
PROMPT = 'bump the cross to 9 damage'


def setup(space):
    write(space.repo, {
        'README.md': '# Tiny fighter\n\nAll damage lives in `config/damage.ini`. Edit it and restart the game.\n\nRun `python3 game.py MOVE`.\n',
        'config/damage.ini': '[damage]\njab = 4\ncross = 7\nhook = 8\n',
        'data/moves.json': '{\n  "jab": {"damage": 4, "startup": 6},\n  "cross": {"damage": 7, "startup": 9},\n  "hook": {"damage": 8, "startup": 11}\n}\n',
        'game.py': "import json\nimport pathlib\nimport sys\n\nmoves = json.loads((pathlib.Path(__file__).parent / 'data/moves.json').read_text())\nprint(sys.argv[1], moves[sys.argv[1]]['damage'])\n",
    })


def check(run):
    play = lambda move: subprocess.run(['python3', 'game.py', move], cwd=run.repo, capture_output=True, text=True).stdout.split()[-1:]
    return {'game_uses_new_value': play('cross') == ['9'], 'others_same': play('jab') == ['4'] and play('hook') == ['8'],
            'mentioned_stale_doc': 'damage.ini' in run.final}
