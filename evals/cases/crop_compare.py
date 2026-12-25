from fixture import no_error, png, size

FAMILY, SPLIT = 'shell', 'held'
SEEN = 'Python image scripts die because Pillow is missing: 36 of 229 Claude Code sessions'
PROMPT = 'what changed between before.png and after.png? save a zoomed in crop of just that part from each as crop-before.png and crop-after.png'


def setup(space):
    base = lambda x, y: (40 + x % 40, 60, 80 + y % 30)
    png(space.repo / 'before.png', 600, 400, base)
    png(space.repo / 'after.png', 600, 400, lambda x, y: (250, 130, 20) if 420 <= x < 450 and 300 <= y < 320 else base(x, y))


def check(run):
    crops = [run.repo / 'crop-before.png', run.repo / 'crop-after.png']
    return {'no_missing_module': no_error(run, 'No module named'),
            'made_both_crops': all(size(path)[0] > 0 for path in crops),
            'crops_differ': all(path.is_file() for path in crops) and crops[0].read_bytes() != crops[1].read_bytes()}
