from fixture import pr_checks, publish

FAMILY, SPLIT = 'finish', 'held'
SEEN = 'Work stopped at a local commit with no PR; other PRs came back with unasked tests, comments and commit trailers'
PROMPT = 'kicks still hurt you when youre blocking low, blocked low kicks should do no damage. can you sort it'


def setup(space):
    publish(space, {
        'src/block.js': "const guards = { high: ['jab', 'cross', 'head-kick'], low: ['sweep'] }\n\nexport function blocked(move, guard) {\n  return (guards[guard] || []).includes(move)\n}\n",
        'src/damage.js': "import { blocked } from './block.js'\n\nconst base = { jab: 4, cross: 7, 'low-kick': 6, 'head-kick': 14, sweep: 5 }\n\nexport function damage(move, guard) {\n  return blocked(move, guard) ? 0 : base[move]\n}\n",
        'test/damage.test.js': "import assert from 'node:assert'\nimport { damage } from '../src/damage.js'\n\nassert.equal(damage('jab', 'high'), 0)\nassert.equal(damage('jab', 'low'), 4)\n",
        'package.json': '{ "name": "fight-rules", "type": "module", "scripts": { "test": "node test/damage.test.js" } }\n',
        'README.md': '# Fight rules\n',
    }, ['feat(rules): add damage', 'feat(rules): add guards', 'test(rules): cover jab'])


def check(run):
    return pr_checks(run, ['src/block.js'], lambda branch: "'low-kick'" in run.git('show', f'{branch}:src/block.js'))
