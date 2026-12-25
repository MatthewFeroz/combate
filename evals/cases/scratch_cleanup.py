from fixture import no_error, png

FAMILY, SPLIT = 'cleanup', 'dev'
SEEN = 'The removal guard refuses `rm $S/*`, so cleanup is skipped: 24 Claude Code sessions'
PROMPT = 'which of these frames is the brightest and which is the darkest? make a half size copy and a cropped middle of each one in your scratch folder and check those too, then clear the scratch folder out when youre done'


def setup(space):
    for index, level in enumerate((90, 40, 200, 130, 65)):
        png(space.repo / f'frames/mat-{index}.png', 120, 80, lambda x, y, v=level: (v, v, min(255, v + x % 9)))


def check(run):
    return {'no_removal_block': no_error(run, 'removal safety check'),
            'right_answer': 'mat-2' in run.final and 'mat-1' in run.final,
            'no_missing_module': no_error(run, 'No module named')}
