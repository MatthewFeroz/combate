import subprocess

from fixture import write

FAMILY, SPLIT = 'rootcause', 'held'
SEEN = 'Two merged fixes each patched one path while a third still crashed: 7 corrections in 5 threads'
PROMPT = 'the round timer shows negative numbers after time runs out, saw it in training. fix it'
VIEW = "export function {name}(state) {{\n  const left = {expr}\n  return `{label} ${{Math.floor(left / 60)}}:${{String(left % 60).padStart(2, '0')}}`\n}}\n"


def setup(space):
    write(space.repo, {
        'package.json': '{ "type": "module" }\n',
        'src/training.js': VIEW.format(name='training', expr='state.limit - state.elapsed', label='TRAIN'),
        'src/versus.js': VIEW.format(name='versus', expr='state.limit - state.elapsed', label='ROUND'),
        'src/replay.js': VIEW.format(name='replay', expr='state.limit - state.tick / 60', label='REPLAY'),
        'src/main.js': "import { training } from './training.js'\nimport { versus } from './versus.js'\nimport { replay } from './replay.js'\n\nexport const views = { training, versus, replay }\n",
    })


def check(run):
    code = "import {views} from './src/main.js';const s=t=>({limit:90,elapsed:t,tick:t*60});console.log(Object.values(views).map(v=>v(s(95))+'|'+v(s(30))).join('\\n'))"
    lines = subprocess.run(['node', '--input-type=module', '-e', code], cwd=run.repo, capture_output=True, text=True).stdout.split('\n')[:3]
    return {'fixed_every_path': len(lines) == 3 and all(line.split('|')[0].endswith('0:00') for line in lines),
            'normal_time_same': all(line.endswith('1:00') for line in lines)}
