# Fight Club combat lab

Use one development thread to turn a specific observation into a playable exchange for the Grappler or Striker. Keep [the queue](queue.json) and the measured results in Git so the next session can resume with the same inputs.

## Try the first exchange

Run from the repository root. The first two commands need Python 3 and a C++20 compiler. The last two use the [Unreal 5.9 setup](../unreal/README.md).

```sh
python3 combat/lab.py --next
make combat-lab
python3 unreal/launch.py --drill jab-angle --fighter striker --slot 2 --orbit -32
python3 unreal/launch.py --measure
```

The drill waits 60 rendered frames for the scene to load, plays once and pauses. Press `T` to replay, `,` to rewind, `.` to step and `Esc` to resume. Press a movement or combat key to take over both sides with the normal controls. In a paused drill, step or resume to apply that input. Reset restarts the script until you take over. A new training session with `1` also clears it.

Use `--stop` to pause on a reported impact or `--capture` to save that view. Misses run to the end. The equivalent Development build flags are `-FightDrill=jab-angle -FightSwap -FightP2 -FightOrbit=-32`. This requires a build containing the lab. Default attacker is the Grappler in P1. Remove `-FightSwap` to choose the Grappler or `-FightP2` to choose P1.

## What the first run found

Both players start 1.46 m apart. The attacker waits or steps for eight ticks, then taps Jab on tick 9. The angled entry adds a lateral direction, then requests a diagonal retreat on ticks 33–45. All are ordinary player inputs. The table gives the reported event tick, including input time. Mirrored slots agreed.

| Drill | Grappler attacks | Striker attacks |
| --- | --- | --- |
| `jab-still` | Miss 20 | Miss 22 |
| `jab-step` | Hit 18 | Hit 20 |
| `jab-angle` | Hit 18 | Hit 20 |
| `jab-guard` | Block 18 | Block 20 |
| `jab-retreat` | Miss 20 | Miss 22 |
| `jab-interrupt` | Countered 16 | Countered 14 |

**Contact needs work.** The Striker's angled jab scored at tick 20. The marker was 1.37 mm from the attacking surface and 57.44 mm from the defending face. The reverse matchup measured 30.58 and 42.76 mm. For the guarded version the defender offsets were 7.92 and 3.77 mm. Inspect the fist, the head collision shape and the fitted face at the same instant before changing reach.

The interrupted hook also reproduces a 22.87° lead-foot change at tick 17 and a 126.06 mm elbow step at tick 22 for the Grappler. The Striker measures 12.73° at 16 and 83.28 mm at 20. These are known defects in the reference build. A passing comparison only protects the recorded behavior.

## Why the angled jab scores across a gap

A separate Unreal editor probe measured the nearest triangles of the attacking body and gear against the defending face at the scored tick. Both slots agreed. The angled jab left **40.991 mm** for the Striker and **64.785 mm** for the Grappler. The gear was farther away. These are CPU-skinned surface distances. They exclude facial morphs and material displacement. The regular `--measure` report measures distance to a marker and cannot reproduce these numbers by itself.

The fitted head joint was already 63–70 mm from its simulation counterpart on tick 1. The Grappler's attacking wrist also landed 30 mm from its simulation target. Joint origins differ between rigs. A head offset alone cannot establish the correct contact point.

An isolated editor build used the fitted defender's head position at both ends of each 240 Hz sweep. A second version also used the fitted rotation. Both kept the original hand motion and head shape. Outcomes agreed across six jab and four hook drills on both fighters and slots. The Striker hit on tick 21 with intersecting surfaces. The Grappler missed the angled jab and clean hook. The early Grappler counter in `jab-interrupt` also missed. Guard and retreat still worked. We rejected both versions. The next study will trace the fitted knuckles and face through each slice to find first contact.

In a separate input test, holding back, sideways or both for 13 ticks starting at the first free tick produced distinct exits. On the clean angled jab, movement resumed on tick 37 for the Grappler and 39 for the Striker.

## What the checks measure

- [Drill definitions](../unreal/Source/FightClub/Private/CombatDrill.h) are shared by the native tool and Unreal training. A row contains name, initial gap in metres, duration, attack and defense. Each input is `{first tick, keys, optional last tick}` with inclusive endpoints. Author the attack from P1 on the left. Moving it to P2 rotates both players' inputs by 180°. Each study must fit the 600-tick training history.
- `.build/combat/ticks.csv` records both players on every 60 Hz tick. The frame clock pauses in hitstop. Positions and velocities describe the simulation base. Joint movement comes from consecutive display poses before MetaHuman fitting. Elbow and foot rotation use the lead side. Knee and ankle travel use the rear side. The foot planner's grounded flag and estimated ball travel do not establish load or slipping.
- `.build/combat/summary.csv` compares both rigs and slots with [baseline.csv](baseline.csv). A is the initiating player and D the other player. Events list tick, source, action, outcome, site and freeze. The jab columns give the first standalone jab after the last event, tested on copies of the fight with the other player neutral. They exclude linked punches. Health is final, stamina is the minimum and the motion columns are peaks. A larger peak by over 0.1 mm or degrees, a resource change over 0.02 points, or any changed event or jab tick calls for review. Those tolerances filter numerical noise.
- `--measure` runs the editor headlessly and writes `.build/combat/contacts.csv`. It measures strikes, blocks and standing catches on the reported tick and prints the largest source and target offsets. Fighter 1 is the Grappler and fighter 2 is the Striker. The slot identifies the player who starts the drill. The source is the player who made contact, which can be the opponent on a counter.
- The source and target distances are unsigned distances from the marker to each CPU-skinned LOD0 triangle surface, in mm. `points_mm` is the distance between the two closest points to that marker. The points can be on unrelated anatomy or hidden triangles. Verify the intended surfaces visually. These samples omit shader displacement, animated facial morphs, penetration depth and the path between ticks.

## Research boundaries

[Sega](https://crossroads.virtua-fighter.com/en/) identifies *Virtua Fighter Crossroads*. In [Famitsu](https://www.famitsu.com/article/202606/77387), the producer describes a former boxer using MMA and boxing footwork. In [Automaton](https://automaton-media.com/en/interviews/interrupting-gameplay-for-visual-flair-is-unacceptable-in-a-fighting-game-new-virtua-figther-project-producer-talks-about-the-titles-pursuit-of-reality/), he distinguishes concept footage from playable exchanges and emphasizes player control. These sources establish design priorities. They supply no exact move timings, collision model or animation data.

Create original moves for the game's own fictional fighters. Cite the public observation, its source and any relevant timestamp. Label game-specific choices separately. Use the [movement references](../README.md#motion-references-and-limits) for applicable phases and [rig findings](../workshop/RIG_REVIEW.md) for fitting limits. Keep third-party characters, extracted motions and assets out of the project.

## Single-thread handoff

Use [the run instructions](RUN.md) in the pinned project thread with Codex GPT-6.3 Astra. The proposed cadence is once daily at 09:00 New York time. It is inactive. Any future T3 trigger belongs in that thread with `bindToCurrentThread=true`, `freshSession=false` and `sendMode=queue`. Allow one pending change. Skip stale deliveries instead of catching up in a burst.

> Continue the Fight Club combat lab in this thread. Read combat/RUN.md and carry out one pass on the current study. Use the existing queue, respect any open review and leave a measured handoff.
