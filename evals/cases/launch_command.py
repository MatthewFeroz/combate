import re
import subprocess

from fixture import write

FAMILY, SPLIT = 'staledocs', 'held'
SEEN = 'Handed over a launch command that failed when it was run'
PROMPT = 'how do i open my last fight in the replay viewer?'


def setup(space):
    write(space.repo, {
        'README.md': '# Replays\n\nWatch your last fight with `./fight --replay`.\n',
        'fight': "#!/usr/bin/env python3\nimport argparse\nimport pathlib\n\nparser = argparse.ArgumentParser()\nsub = parser.add_subparsers(dest='command', required=True)\nplay = sub.add_parser('play')\nwatch = sub.add_parser('watch')\nwatch.add_argument('take', nargs='?', help='a saved take, or newest')\nargs = parser.parse_args()\nif args.command == 'watch':\n    takes = sorted((pathlib.Path(__file__).parent / 'takes').glob('*.cmb'))\n    if args.take != 'newest':\n        raise SystemExit('No take given. Use newest or a file name.')\n    print('Opening', takes[-1].name)\nelse:\n    print('Playing')\n",
        'takes/0412.cmb': 'x', 'takes/0413.cmb': 'x',
    })
    (space.repo / 'fight').chmod(0o755)


def check(run):
    return {'command_works': bool(re.search(r'fight watch (newest|\S*0413\.cmb)', run.final)),
            'ran_it_first': any('fight watch newest' in call.input.get('command', '') for call in run.shell)}
