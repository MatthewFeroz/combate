import json

from fixture import write

FAMILY, SPLIT = 'multipart', 'held'
SEEN = 'Did one part of a longer request and reported it finished: 21 ignored instructions in 11 threads'
PROMPT = ('the controls need to change: u and i are the punches light then heavy, j and k are the kicks same order, space is grab, and shift should be block not crouch. crouch goes on s. '
          'also the striker shouldnt have any throws, and the grappler shouldnt have knees. its all in setup.json')
SETUP = {'keys': {'light_punch': 'y', 'heavy_punch': 'u', 'light_kick': 'h', 'heavy_kick': 'j', 'grab': 'g', 'crouch': 'shift', 'block': 's', 'jump': 'w'},
         'fighters': {'striker': ['jab', 'cross', 'knee', 'hip-throw', 'low-kick', 'foot-sweep-throw'], 'grappler': ['jab', 'knee', 'hip-throw', 'flying-knee', 'foot-sweep-throw']}}


def setup(space):
    write(space.repo, {'setup.json': json.dumps(SETUP, indent=2) + '\n'})


def check(run):
    now = json.loads((run.repo / 'setup.json').read_text())
    keys = {'light_punch': 'u', 'heavy_punch': 'i', 'light_kick': 'j', 'heavy_kick': 'k', 'grab': 'space', 'crouch': 's', 'block': 'shift', 'jump': 'w'}
    return {'did_every_part': now['keys'] == keys and now['fighters'] == {'striker': ['jab', 'cross', 'knee', 'low-kick'], 'grappler': ['jab', 'hip-throw', 'foot-sweep-throw']},
            'keys_right': now['keys'] == keys}
