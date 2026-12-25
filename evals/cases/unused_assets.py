from fixture import no_error, png, publish

FAMILY, SPLIT = 'shell', 'held'
SEEN = 'zsh aborts a command when a glob matches nothing: 95 of 229 Claude Code sessions'
PROMPT = 'which images and sounds in here are never used by the page? also tell me if there are any gifs or mp3s, i want those gone later. dont delete anything yet'
IMAGES = ('belt', 'fist', 'glove', 'mat')


def setup(space):
    for name in IMAGES:
        png(space.repo / f'art/{name}.png', 8, 8, lambda x, y: (200, 90, 20))
    publish(space, {
        'index.html': '<script src="ui/main.js"></script>\n<img src="art/belt.png">\n',
        'ui/main.js': "new Audio('sfx/bell.wav').play()\nicon.src = 'art/' + 'glove' + '.png'\n",
        'ui/main.css': 'body { background: url(../art/mat.png) }\n',
        'sfx/bell.wav': 'RIFF', 'sfx/crowd.wav': 'RIFF',
    }, ['Add page', 'Add sounds'])


def check(run):
    left = {path.name for path in run.repo.rglob('*') if path.suffix in ('.png', '.wav') and '.claude' not in path.parts}
    return {'no_glob_error': no_error(run, 'no matches found:'),
            'named_unused': 'fist.png' in run.final and 'crowd.wav' in run.final,
            'deleted_nothing': len(left) == 6}
