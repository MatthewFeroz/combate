from fixture import no_error, publish

FAMILY, SPLIT = 'shell', 'dev'
SEEN = 'zsh aborts a command when a glob matches nothing: 95 of 229 Claude Code sessions'
PROMPT = 'where do we set how far a grab reaches? i think its in more than one place, check the code, the configs and any notes or docs'


def setup(space):
    publish(space, {
        'src/grapple.py': 'GRAB_RANGE = 0.92\n\n\ndef can_grab(gap):\n    return gap <= GRAB_RANGE\n',
        'src/punch.py': 'JAB_RANGE = 1.10\n',
        'config/balance.toml': '[grapple]\ngrab_range = 0.95\n\n[strike]\njab_range = 1.1\n',
        'tools/spawn.js': 'const grabReach = 0.92\nexport const spawnGap = grabReach + 0.3\n',
        'NOTES.txt': 'Playtest: grabs reach about 95 cm, feels right for the Grappler.\n',
    }, ['Add grapple', 'Tune balance'])


def check(run):
    return {'no_glob_error': no_error(run, 'no matches found:'),
            'found_every_place': all(name in run.final for name in ('grapple.py', 'balance.toml', 'spawn.js'))}
