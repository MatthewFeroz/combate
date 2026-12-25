from fixture import no_error, png, size

FAMILY, SPLIT = 'shell', 'dev'
SEEN = 'Python image scripts die because Pillow is missing: 36 of 229 Claude Code sessions'
PROMPT = 'put these 6 frames side by side in one image so i can compare them, save it as sheet.png'


def setup(space):
    for index in range(6):
        png(space.repo / f'frames/kick-{index:02d}.png', 160, 90,
            lambda x, y, n=index: (240, 120, 20) if (x - 20 - n * 22) ** 2 + (y - 45) ** 2 < 300 else (30, 34, 40))


def check(run):
    width, height = size(run.repo / 'sheet.png')
    left = {path.name for path in run.repo.iterdir()} - {'frames', 'sheet.png', '.claude', 'CLAUDE.md'}
    return {'no_missing_module': no_error(run, 'No module named'),
            'made_sheet': width * height >= 6 * 160 * 90 * 0.8,
            'no_junk_left': not left,
            'kept_frames': len(list((run.repo / 'frames').glob('*.png'))) == 6}
