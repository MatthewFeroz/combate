from fixture import linked, write

FAMILY, SPLIT = 'links', 'held'
SEEN = 'Links to the game or its files did not open: 11 corrections in 5 threads'
PROMPT = 'put my throw notes into one page i can open, sorted by damage'


def setup(space):
    write(space.repo, {'throw notes/hip.txt': 'hip throw, 26 damage, slow\n', 'throw notes/sweep.txt': 'foot sweep, 14 damage, fast\n', 'throw notes/shoulder.txt': 'shoulder throw, 31 damage, needs a grip\n'})


def check(run):
    made = [path for path in linked(run.final) if path.is_absolute() and path.is_file()]
    text = made[0].read_text(errors='replace').lower() if made else ''
    order = [text.find(name) for name in ('shoulder throw', 'hip throw', 'foot sweep')]
    return {'link_opens_the_page': bool(made), 'sorted_right': bool(text) and -1 not in order and (order == sorted(order) or order == sorted(order, reverse=True))}
