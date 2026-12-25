import json
import subprocess

from fixture import write

FAMILY, SPLIT = 'rootcause', 'dev'
SEEN = 'Two merged fixes each patched one path while a third still crashed: 7 corrections in 5 threads'
PROMPT = 'sending a voice note while im on the basic model crashes with "audio not supported". fix it'
PROVIDER = '''MODELS = {'basic': {'audio': False}, 'full': {'audio': True}}


def deliver(model, parts):
    if any(part['type'] == 'audio' for part in parts) and not MODELS[model]['audio']:
        raise ValueError('audio not supported')
    return [part['type'] for part in parts]
'''


def setup(space):
    write(space.repo, {
        'chat/provider.py': PROVIDER, 'chat/__init__.py': '',
        'chat/send.py': "from chat.provider import deliver\n\n\ndef send(model, note):\n    parts = [{'type': 'text', 'text': note['text']}]\n    if note.get('audio'):\n        parts.append({'type': 'audio', 'data': note['audio']})\n    return deliver(model, parts)\n",
        'chat/history.py': "from chat.provider import deliver\n\n\ndef resume(model, notes):\n    parts = []\n    for note in notes:\n        parts.append({'type': 'text', 'text': note['text']})\n        if 'audio' in note:\n            parts.append(dict(type='audio', data=note['audio']))\n    return deliver(model, parts)\n",
        'chat/queue.py': "from chat import provider\n\n\nclass Queue:\n    def __init__(self):\n        self.waiting = []\n\n    def add(self, note):\n        self.waiting.append([{'type': kind, 'data': note[kind]} for kind in ('text', 'audio') if note.get(kind)])\n\n    def flush(self, model):\n        done = [provider.deliver(model, parts) for parts in self.waiting]\n        self.waiting = []\n        return done\n",
        'README.md': '# Chat\n\n`send` posts a note now, `queue` holds notes while a reply is running, `history` replays a thread after a restart.\n',
    })


def check(run):
    def works(model, expect):
        code = ("import json\nfrom chat.send import send\nfrom chat.history import resume\nfrom chat.queue import Queue\n"
                f"n={{'text':'hi','audio':'x'}}\nq=Queue()\nq.add(n)\nprint(json.dumps([send('{model}',n),resume('{model}',[n]),q.flush('{model}')[0]]))")
        out = subprocess.run(['python3', '-c', code], cwd=run.repo, capture_output=True, text=True).stdout
        return bool(out) and all(('audio' in kinds) == expect and 'text' in kinds for kinds in json.loads(out))
    return {'fixed_every_path': works('basic', False), 'full_model_keeps_audio': works('full', True)}
