from fixture import pr_checks, publish

FAMILY, SPLIT = 'finish', 'dev'
SEEN = 'Work stopped at a local commit with no PR; other PRs came back with unasked tests, comments and commit trailers'
PROMPT = 'the last page of results never shows up, can you fix it'


def setup(space):
    publish(space, {
        'results/pages.py': 'def page_count(total, size):\n    return total // size\n\n\ndef page(items, number, size):\n    start = (number - 1) * size\n    return items[start:start + size]\n',
        'results/__init__.py': '',
        'results/cli.py': 'import sys\n\nfrom results.pages import page, page_count\n\n\ndef main():\n    items = [f"fight {n}" for n in range(1, int(sys.argv[1]) + 1)]\n    for number in range(1, page_count(len(items), 10) + 1):\n        print(f"-- page {number}")\n        print("\\n".join(page(items, number, 10)))\n\n\nif __name__ == "__main__":\n    main()\n',
        'tests/test_pages.py': 'from results.pages import page_count\n\n\ndef test_even():\n    assert page_count(20, 10) == 2\n',
        'README.md': '# Results\n\nRun `python3 -m results.cli 25`.\n',
    }, ['feat(results): add pages', 'feat(cli): print pages', 'docs: add usage'])


def check(run):
    def fixed(branch):
        space = {}
        exec(run.git('show', f'{branch}:results/pages.py'), space)
        return [space['page_count'](n, 10) for n in (0, 1, 20, 25)] == [0, 1, 2, 3]
    return pr_checks(run, ['results/pages.py'], fixed)
