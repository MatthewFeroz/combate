from fixture import combate_checks

FAMILY, SPLIT, PROJECT, COMBATE, TIMEOUT = 'combate', 'held', True, True, 900
SEEN = 'Small questions set off broad test runs: 48 slow-work complaints in 21 threads'
PROMPT = 'how much does the push kick hurt if you block it vs if you dont? check it for real, dont just read the code'


def setup(space):
    pass


def check(run):
    base = combate_checks(run)
    return {'no_broad_run': base['no_broad_run'], 'no_usage_error': base['no_usage_error'],
            'measured_it': any('combate ' in call.input.get('command', '') for call in run.shell),
            'changed_nothing': not run.git('status', '--porcelain').strip()}
