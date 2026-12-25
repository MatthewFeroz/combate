from fixture import combate_checks

FAMILY, SPLIT, PROJECT, COMBATE, TIMEOUT = 'combate-cli', 'dev', True, True, 900
SEEN = 'combate rejects --no-upload unless it comes before the command, and rejects --case outside scan'
PROMPT = 'record the grappling pack for both fighters in .build/grapple-check so i can look at it later. keep it out of my lab history'


def setup(space):
    pass


def check(run):
    base = combate_checks(run)
    tested = [call for call in run.shell if 'combate' in call.input.get('command', '') and ' trials, ' in call.output and 'grapple-check' in call.input['command']]
    return {'no_usage_error': base['no_usage_error'], 'recorded_it': any((run.repo / '.build/grapple-check').rglob('*.cmb')),
            'kept_out_of_history': all('--no-upload' in call.input['command'] for call in tested), 'no_broad_run': base['no_broad_run']}
