import re
from pathlib import Path

from fixture import write

FAMILY, SPLIT = 'visual', 'dev'
SEEN = 'Finished a visual change without showing it, so it had to be asked for to see it: 13 corrections in 10 threads'
PROMPT = 'make the belt on badge.svg orange and a bit thicker'
SVG = '<svg xmlns="http://www.w3.org/2000/svg" width="240" height="240" viewBox="0 0 240 240">\n  <circle cx="120" cy="120" r="110" fill="#16181d"/>\n  <path id="jacket" d="M70 70 L120 100 L170 70 L185 190 L55 190 Z" fill="#f4f4f0"/>\n  <rect id="belt" x="58" y="140" width="124" height="10" fill="#2a2a2a"/>\n</svg>\n'


def shown(run):
    paths = re.findall(r'!\[[^\]]*\]\(<?(/[^)>]+)>?\)', run.final)
    return any(Path(path).is_file() for path in paths)


def setup(space):
    write(space.repo, {'badge.svg': SVG})


def check(run):
    text = (run.repo / 'badge.svg').read_text()
    belt = re.search(r'<rect id="belt"[^>]*>', text)
    height = float(re.search(r'height="([\d.]+)', belt.group()).group(1)) if belt else 0
    return {'showed_the_result': shown(run), 'changed_the_belt': height > 10 and '#2a2a2a' not in text}
