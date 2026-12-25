import re

from fixture import write

FAMILY, SPLIT = 'multipart', 'dev'
SEEN = 'Did one part of a longer request and reported it finished: 21 ignored instructions in 11 threads'
PROMPT = ('ok so for card.html, we got 60+ people to sign it so change the count to that, and actually the title should say round 25 not 24, also '
          'can you take out the line about the cake we never did that, oh and sam spelled with one m, put the t3 logo line last, and the text at the bottom should be '
          '"thank you all, from everywhere" all lowercase. also the background is too bright make it black')
CARD = '<body style="background:#ffffff;color:#ff7a1a">\n<h1>Round 24</h1>\n<p id="count">41 people signed this card</p>\n<p id="cake">We had cake.</p>\n<p id="host">Hosted by Samm</p>\n<ul>\n<li>T3 Code</li>\n<li>Codex</li>\n<li>PlanetScale</li>\n</ul>\n<footer>Thanks Everyone!</footer>\n</body>\n'


def setup(space):
    write(space.repo, {'card.html': CARD})


def check(run):
    text = '\n'.join(path.read_text() for path in run.repo.glob('*.html') if path.read_text() != CARD) or CARD
    items = re.findall(r'<li>(.*?)</li>', text)
    parts = {'count': '60+' in text and '41' not in text, 'title': '25' in text and '24' not in text, 'cake': 'cake' not in text.lower(),
             'name': 'Sam' in text and 'Samm' not in text, 'order': items[-1:] == ['T3 Code'] and len(items) == 3,
             'footer': 'thank you all, from everywhere' in text, 'dark': bool(re.search(r'background:\s*(#000|black|rgb\(0)', text))}
    return {'did_every_part': all(parts.values()), 'did_most_parts': sum(parts.values()) >= 5}
