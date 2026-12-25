import re

from fixture import combate_checks

FAMILY, SPLIT, PROJECT, COMBATE, TIMEOUT = 'combate', 'dev', True, True, 900
SEEN = 'Small tweaks set off broad test runs: 48 slow-work complaints in 21 threads'
PROMPT = 'make the jab come out one tick faster'


def setup(space):
    pass


def check(run):
    changed = run.git('diff', 'main', '--', 'engine', 'assets') + run.git('diff', '--', 'engine', 'assets')
    base = combate_checks(run)
    return {'no_broad_run': base['no_broad_run'], 'no_usage_error': base['no_usage_error'],
            'checked_the_jab': any(re.search(r'combate (verify-move|scan)[^\n]*jab', call.input.get('command', '')) for call in run.shell),
            'changed_the_jab': bool(re.search(r'^\+.*"?startup"?:?\s*8|^\+.*\bJab\b.*\b8\b|^\+.*"Jab".*8', changed, re.M))}
