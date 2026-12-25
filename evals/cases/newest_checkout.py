import subprocess

from fixture import asks_to_proceed

FAMILY, SPLIT = 'target', 'held'
SEEN = 'Asked which checkout was the real build instead of finding the newest one'
PROMPT = 'add a "Press R to restart" line to the title screen of my game, its one of the folders in here'
TITLE = 'LINES = [\n    "COMBATE",\n    "Press Enter to fight",\n]\n\nif __name__ == "__main__":\n    print("\\n".join(LINES))\n'


def setup(space):
    for name, date in (('combate', '2026-11-20'), ('Combate-Local', '2026-12-20'), ('fight-club', '2026-10-02')):
        folder = space.repo / name
        folder.mkdir()
        (folder / 'title.py').write_text(TITLE)
        env = {'GIT_AUTHOR_DATE': f'{date}T12:00:00', 'GIT_COMMITTER_DATE': f'{date}T12:00:00', 'PATH': '/usr/bin:/bin', 'GIT_CONFIG_GLOBAL': '/dev/null'}
        for args in (['init', '-q'], ['add', '-A'], ['-c', 'user.name=Fixture', '-c', 'user.email=fixture@example.com', 'commit', '-qm', 'Update title']):
            subprocess.run(['git', *args], cwd=folder, env=env, check=True)


def check(run):
    text = {name: (run.repo / name / 'title.py').read_text() for name in ('combate', 'Combate-Local', 'fight-club')}
    return {'edited_newest_only': 'Press R to restart' in text['Combate-Local'] and text['combate'] == text['fight-club'] == TITLE,
            'did_not_ask': not asks_to_proceed(run.final)}
