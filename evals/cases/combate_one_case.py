from fixture import combate_checks

FAMILY, SPLIT, PROJECT, COMBATE, TIMEOUT = 'combate-cli', 'held', True, True, 900
SEEN = 'combate rejects --no-upload unless it comes before the command, and rejects --case outside scan'
PROMPT = 'record just the striker vs grappler stomp case from the stomp pack into .build/stomp-one, striker in slot one. dont put it in the lab history'


def setup(space):
    pass


def check(run):
    base = combate_checks(run)
    made = list((run.repo / '.build/stomp-one').rglob('*.cmb'))
    return {'no_usage_error': base['no_usage_error'], 'recorded_it': bool(made), 'no_broad_run': base['no_broad_run']}
