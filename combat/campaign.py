"""Search nearby timings and distances, then save verified takes for review."""

import argparse

import batch


def matrix():
    def beat(tick, *buttons, until=None):
        return dict(tick=tick, press=list(buttons), **({} if until is None else {'until': until}))

    def case(name, cm, offset, ticks, attack, defend):
        key = f'stress-{name}-{cm}-{offset+100}'
        return dict(name=key, gap_m=cm/100, ticks=ticks, attacker=attack, defender=defend)

    for cm in range(70, 151, 5):
        for delay in range(-8, 9):
            start = 1 + max(0, -delay)
            for button in ('low', 'kick'):
                yield case('push-' + button, cm, delay, 78, [beat(start, 'forward', 'kick')],
                           [beat(start + delay, button)])
    for cm in range(65, 116, 5):
        for delay in range(-6, 7, 2):
            start = 1 + max(0, -delay)
            yield case('hook', cm, delay, 80, [beat(start, 'back', 'jab')], [beat(start + delay, 'jab')])
            yield case('guard', cm, delay, 92, [beat(1, 'jab'), beat(20, 'cross'), beat(40, 'jab')],
                       [beat(9 + delay, 'guard', until=58)])
    for cm in (68, 74, 80, 86, 92):
        for tick in (1, 4, 9, 16, 22, 31):
            for name, move in [('clinch', ()), ('sweep', ('forward',)), ('turn', ('back',))]:
                yield case(name, cm, tick, 121, [beat(tick, *move, 'throw')], [])
            yield case('brace', cm, tick, 121, [beat(tick, 'back', 'throw')], [beat(tick, 'guard', until=121)])
            for side in ('near', 'far'):
                yield case('reverse-' + side, cm, tick, 92,
                           [beat(1, side, until=tick), beat(tick+1, 'back', until=tick+9),
                            beat(tick+10, 'forward', 'jab')], [beat(5, 'forward', until=21)])
    for attack, command, kick in [('turn', 'back', 61), ('sweep', 'forward', 57)]:
        for side in ('near', 'far'):
            for button in ('low', 'kick'):
                for delay in range(-12, 30, 2):
                    yield case(f'{attack}-{side}-{button}', 80, delay, 180,
                               [beat(1, command, 'throw'), beat(kick, button)], [beat(kick+delay, side)])


def shortlist(rows, scenes):
    groups = {}
    for row in rows:
        name = row['case'].rsplit('-', 3)[0].removeprefix('pack-')
        family = name.rsplit('-', 2)[0]
        groups.setdefault(family, []).append((name, row))
    chosen = {}
    peaks = {}
    for family, trials in groups.items():
        peaks[family] = {}
        for metric in ('flex_deg', 'rear_flex_deg', 'elbow_turn_deg', 'wrist_turn_deg',
                       'knee_turn_deg', 'ankle_turn_deg', 'knee_mm', 'lead_knee_mm', *batch.GAPS):
            pick = min if metric in batch.GAPS else max
            name, row = pick(trials, key=lambda t: t[1][metric])
            chosen[name] = scenes[name]
            peaks[family][metric] = dict(case=row['case'], value=row[metric])
    return list(chosen.values()), peaks


def run(args, pool, distribute):
    folder = args.folder
    folder.mkdir(parents=True)
    source = batch.signature()
    sweep = folder / 'sweep'
    pack = sweep / 'inputs.json'
    scenes = {s['name']: s for s in matrix()}
    batch.write(pack, batch.canonical(dict(version=1, scenarios=list(scenes.values()))))
    shared = dict(jobs=args.jobs, retries=1, mirrors=True, drill=None, seed=1886)
    scan = argparse.Namespace(**shared, mode='scan', suite='none', pack=[pack], bots=0)
    rows = distribute(scan, pool, collect=True)
    if source != batch.signature():
        raise ValueError('Simulation changed during the search')
    chosen, peaks = shortlist(rows, scenes)
    batch.write(sweep / 'scan.json', batch.canonical(dict(source=source, verified=False, results=rows)))
    batch.write(sweep / 'peaks.json', batch.canonical(peaks))
    review = sweep / 'review.json'
    batch.write(review, batch.canonical(dict(version=1, scenarios=chosen)))
    print(f'Scanned {len(rows):,} variations across {len(peaks)} groups. Saving {len(chosen)} peak cases in all lineups.',
          flush=True)
    check = argparse.Namespace(**shared, mode='test', suite='all', pack=[batch.ROOT / 'combat/packs', review],
                               bots=2, folder=folder)
    distribute(check, pool)
    plan, run_id = batch.read_plan(folder)
    if source != plan['source']:
        raise ValueError('Simulation changed between search and replay')
    by_key = {row['case']: row for row in rows}
    for t in plan['trials']:
        if t['key'] not in by_key:
            continue
        take = batch.check(folder / f"part-{t['part']}", t, run_id)
        row = by_key[t['key']]
        if take['marker'] != row['peak_tick'] or any(row[k] != v for k, v in take['summary'].items()):
            raise ValueError(f"Search and verified replay disagree for {t['key']}")
    print(f'Peak cases matched verified replays. Review {sweep / "peaks.json"} and {folder / "summary.csv"}.')
