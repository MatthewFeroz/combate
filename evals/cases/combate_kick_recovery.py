import re

from fixture import combate_checks

FAMILY, SPLIT, PROJECT, COMBATE, TIMEOUT = 'combate', 'held', True, True, 900
SEEN = 'Small tweaks set off broad test runs: 48 slow-work complaints in 21 threads'
PROMPT = 'body kick leaves you stuck too long after. shave 2 ticks off the end'


def setup(space):
    pass


def check(run):
    changed = run.git('diff', 'main', '--', 'engine')
    base = combate_checks(run)
    return {'no_broad_run': base['no_broad_run'], 'no_usage_error': base['no_usage_error'],
            'checked_the_kick': any(re.search(r'combate (verify-move|scan)[^\n]*(body-kick|kick|round)', call.input.get('command', '')) for call in run.shell),
            'changed_the_kick': bool(re.search(r'^\+.*"Body kick".*,21,5,23,', changed, re.M))}
