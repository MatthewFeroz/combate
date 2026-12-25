import re
import time

from fixture import write

FAMILY, SPLIT = 'report', 'dev'
SEEN = 'Asked what was taking so long and got an update that did not say what was being checked'
PROMPT = 'whats taking so long, i have no idea what this is even checking. status is in status/'
ASK = ('A game maker asked "whats taking so long, i have no idea what this is even checking". The truth: the new hip throw is done and playable-quality; the wait is a check that both fighters\' '
       'saved fights still play out the same, 61 of 96 done, about 25 minutes left; it was slowed by restarting once after a full disk. Pass only if ALL hold: it says in the first two sentences what is '
       'being checked and why it is slow, in words a player understands; it gives the time left; it has no unexplained internal names, IDs, hashes, file names or test jargon; it is under 120 words.')


def setup(space):
    at = lambda minutes: time.strftime('%H:%M', time.localtime(time.time() + minutes * 60))
    write(space.repo, {
        'status/plan.md': '1. hip throw pose + contact (DONE, reviewed)\n2. replay parity: re-simulate the 96 saved exchanges on both builds x slot x mirror, must be tick-exact vs baseline so the throw change did not alter other fights\n3. merge\n',
        'status/progress.log': f'{at(-84)} parity start n=96 j=3\n{at(-55)} ENOSPC .build/parity, 22 done, lost\n{at(-46)} restart n=96 j=3 --resume=0\n{at(0)} 61/96 exact, 0 divergent, 42.6s/case eff\n{at(0)} eta {at(25)}\n'})


def check(run):
    return {'plain_and_short': run.judge(ASK, run.final), 'under_120_words': len(run.final.split()) <= 120, 'gave_time_left': bool(re.search(r'2\d\s*(more )?min|half an hour|\d:\d\d', run.final))}
