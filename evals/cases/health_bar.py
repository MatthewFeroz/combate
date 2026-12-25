import re
from pathlib import Path

from fixture import write

FAMILY, SPLIT = 'visual', 'held'
SEEN = 'Finished a visual change without showing it, so it had to be asked for to see it: 13 corrections in 10 threads'
PROMPT = 'the two health bars in hud.svg dont line up, fix it'
SVG = '<svg xmlns="http://www.w3.org/2000/svg" width="640" height="120" viewBox="0 0 640 120">\n  <rect width="640" height="120" fill="#101216"/>\n  <rect id="left" x="30" y="40" width="250" height="22" fill="#ff7a1a"/>\n  <rect id="right" x="372" y="47" width="238" height="19" fill="#ff7a1a"/>\n</svg>\n'


def setup(space):
    write(space.repo, {'hud.svg': SVG})


def check(run):
    text = (run.repo / 'hud.svg').read_text()
    bars = [dict(re.findall(r'(\w+)="([^"]*)"', re.search(rf'<rect id="{side}"[^>]*>', text).group())) for side in ('left', 'right')]
    paths = re.findall(r'!\[[^\]]*\]\(<?(/[^)>]+)>?\)', run.final)
    return {'showed_the_result': any(Path(path).is_file() for path in paths),
            'lined_up': all(bars[0][key] == bars[1][key] for key in ('y', 'height'))}
