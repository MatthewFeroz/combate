# Fight Club combat lab

Use one coordinator to turn a specific observation into a playable exchange for the Grappler or Striker. Start independent agents together and share [parallel CPU previews](CLI.md#review-moves-in-parallel) from the same simulation. Keep [the queue](queue.json) and the measured results in Git so the next session can resume with the same inputs.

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

An isolated editor build used the fitted defender's head position at both ends of each 240 Hz sweep. A second version also used the fitted rotation. Both kept the original hand motion and head shape. Outcomes agreed across six jab and four hook drills on both fighters and slots. The Striker hit on tick 21 with intersecting surfaces. The Grappler missed the angled jab and clean hook. The early Grappler counter in `jab-interrupt` also missed. Guard and retreat still worked. We rejected both versions.

In a separate input test, holding back, sideways or both for 13 ticks starting at the first free tick produced distinct exits. On the clean angled jab, movement resumed on tick 37 for the Grappler and 39 for the Striker.

## Fitted jab under review

With scoring disabled after windup, the original Striker still had 5.37 mm to go at the end of tick 20. The hand first intersected the face on the next slice. The Grappler stayed at least 63 mm short during the angled jab. His earlier counter against the Striker was still 15.80 mm short at the end of its active window.

The new jab leans with the weight transfer according to the distance at commitment. It never steers toward a retreat. [JabContact.hpp](../engine/JabContact.hpp) estimates the fitted chest, neck and arm reach from the two roster skeletons. The table uses millimetres in local joint axes. Each fist sphere also identifies the corresponding hand segment for impact marks. The face and curled hand shapes approximate CPU-skinned surfaces. Recheck them after any change to the rig, fist closure or fit. The jab fit eases into full extension over the last 30 mm of available reach and the first 30 mm of excess demand. Collision and Unreal use the same reach limit. A quarter tick that starts or ends in this range or beyond it uses four straight sweeps through intermediate arm and head poses. Elsewhere one sweep suffices. The first touch sets the contact fraction. Guard still uses the original hand and forearm shapes.

At 1.46 m in both slots the Striker scores on tick 20 with 0.73 mm between the nearest hand and face triangles. The marker is 1.86 mm from the attacking surface and 0.11 mm from the face. The Grappler misses on tick 20, staying about 44 mm short. Both can still land by stepping straight in. See the [jab review](../MOTION_REVIEW.md#jab--december-17-2026) for tradeoffs.

### Windup controls

Run `python3 unreal/launch.py --drill jab-race --fighter grappler --slot 2 --orbit -32`. Step straight forward on 1–8 and jab on 9. The opponent jabs on 7 at 1.44 m in `jab-race` or on 5 at 1.58 m in `jab-windup`. In `jab-early`, repeat the 1.46 m angled entry against a jab on 2. Compare both slots and repeat at +32°. The [motion log](../MOTION_REVIEW.md#jab--december-17-2026) separates the windup response from the timing and damage estimates still under review.

The local movement snapshot changes the distance covered during startup. The angled Striker now misses on tick 22. Earlier hit and clearance figures describe the isolated jab build. Keep the original baseline for comparison.

### Local combined build, December 17 at 17:22 EST

Use the local `fight-club/playable-sync` branch to reproduce the combined game. It includes the shared playable branch through the guide check, local combat, fighter selection, mirror outfits and landing support, plus snapshots of the in-progress dojo, hair, facial motion and footwork. New edits in the source checkouts require another snapshot. Keep private review changes separate and retain the lab reference.

Run `python3 unreal/launch.py --drill jab-interrupt --fighter striker --slot 1 --orbit -32`. Repeat in slot 2 at +32°. Change only the drill name to compare the same inputs at three starting distances. The Striker steps diagonally for eight ticks and jabs on 9. The Grappler jabs on 5.

| Drill | Start | Result on the combined branch |
| --- | --- | --- |
| `jab-interrupt-close` | 1.418 m | Grappler counters on 15 |
| `jab-interrupt` | 1.460 m | Grappler misses on 16, Striker hits on 20 |
| `jab-interrupt-wide` | 1.470 m | Grappler misses on 16, Striker hits on 20 |

The [motion log](../MOTION_REVIEW.md#jab--december-17-2026) separates the two experimental arm responses and the later footwork comparison from this build. The close and wide drills require rebuilding from this branch. The original packaged snapshot contains only the middle drill of these three.

## What happens when strikes meet

**Separate body spacing, damage and obstruction.** [Katsuhiro Harada, November 19, 2024](https://twitter.com/Harada_TEKKEN/status/1858779290357391857) describes character-specific body collision, hit detection and attack trajectories in Tekken and Virtua Fighter. The [transcript and illustrations](https://www.eventhubs.com/news/2024/nov/26/tekken-newcomer-what-wrong/) explain a Tekken 7 defect where a large body kept opponents away while a smaller vulnerable volume made the fighter difficult to hit.

- [Sega's VF5 R.E.V.O. World Stage 1.10 notes](https://virtua-fighter.com/revo/en/update/) describe delaying a hitbox by one frame to match the animation and expanding vulnerability during a missed throw. [Sega's guide](https://virtua-fighter.com/en/guide) distinguishes standing and crouching guard and explains why circular attacks can catch evasion. A [Final Showdown community guide](https://fightinggameguide.com/vf5.html) reports that on a same-frame hit the higher damage attack wins, then the slower attack on equal damage. That describes scoring in an older game. It does not establish how Crossroads resolves touching limbs.
- [Tekken 8 v3.03.01, November 12, 2026](https://www.bandainamcoent.com/news/tekken-8-patch-notes-v3-03-01) separates hurtbox changes, a downward hitbox extension against crouching opponents and pushbox changes near walls. [Bandai Namco's 2.02 policy](https://www.tekken-official.jp/tekken_news/?p=1365) removes follow-up tracking after certain missed openers. Wavu's community guides describe [simultaneous jabs trading](https://wavu.wiki/t/Frame) and distinguish [geometric evasion from a rule that ignores an attack class](https://wavu.wiki/t/Attack#Crushing_vs._evasion).

**Fight Club reproduction.** Run `python3 unreal/launch.py --drill jab-meet --fighter grappler --slot 1 --orbit -32`. Repeat with `jab-offset`, slot 2 and orbit 32. Both start at 1.20 m. An isolated editor probe compared LOD0 body triangles around each lead wrist at 240 Hz. Slices are numbered 1–4. Gear and shader displacement are excluded.

| Grappler / Striker jab tick | First sampled hand intersection | Current result in both slots |
| --- | --- | --- |
| 9 / 9, `jab-meet` | Tick 15, slice 3 | Grappler counters on 18 |
| 9 / 7, `jab-offset` | Tick 14, slice 4 | Both score on 18 |
| 9 / 6, timing probe | Tick 14, slice 3 | Striker counters on 17 |

The simulation tests both strikes against eligible targets and stops at the earlier impact. Hits within 0.005 of a slice of that time can trade. There is no general response between the attacking hands. In `jab-meet` the hand surfaces intersected at seven consecutive samples. Just before that, their nearest points were 7.28 mm apart. Following those same triangle points one slice gave about 5.75 m/s of closing speed and 3.77 m/s along the surface. Impact force was not measured.

**Proposed experiment.** Find the first hand or forearm contact, including during windup. If that precedes a scoring target, resolve the closing velocity along the contact normal for both arms together. Allow tangential travel. Refit both arms within joint and support limits, then sweep the remaining time again. A glancing blow can slide past. A direct collision can jam both. Award damage only for the target actually struck. Preserve a trade when both paths still reach vulnerable surfaces. Reject the experiment if swapping slots changes the winner, the wrists stick together, or a clean sidestep starts taking damage.

## What the checks measure

- [Drill definitions](../unreal/Source/FightClub/Private/CombatDrill.h) are shared by the native tool and Unreal training. A row contains name, initial gap in metres, duration, attack and defense. Each input is `{first tick, keys, optional last tick}` with inclusive endpoints. Author the attack from P1 on the left. Moving it to P2 rotates both players' inputs by 180°. Each study must fit the 600-tick training history.
- `.build/combat/ticks.csv` records both players on every 60 Hz tick. The frame clock pauses in hitstop. Positions and velocities describe the simulation base. Joint movement comes from consecutive display poses before MetaHuman fitting. Elbow and foot rotation use the lead side. Knee and ankle travel use the rear side. The foot planner's grounded flag and estimated ball travel do not establish load or slipping.
- `.build/combat/summary.csv` compares both rigs and slots with [baseline.csv](baseline.csv). A is the initiating player and D the other player. Events list tick, source, action, outcome, site and freeze. The jab columns give the first standalone jab after the last event, tested on copies of the fight with the other player neutral. They exclude linked punches. Health is final, stamina is the minimum and the motion columns are peaks. A larger peak by over 0.1 mm or degrees, a resource change over 0.02 points, or any changed event or jab tick calls for review. Those tolerances filter numerical noise.
- `--measure` runs the editor headlessly and writes `.build/combat/contacts.csv`. It measures strikes, blocks and standing catches on the reported tick and prints the largest source and target offsets. Fighter 1 is the Grappler and fighter 2 is the Striker. The slot identifies the player who starts the drill. The source is the player who made contact, which can be the opponent on a counter.
- The source and target distances are unsigned distances from the marker to each CPU-skinned LOD0 triangle surface, in mm. `points_mm` is the distance between the two closest points to that marker. The points can be on unrelated anatomy or hidden triangles. The Face mesh includes shoulder triangles weighted to the clavicle and upper arm. Check skin weights before classifying a crossing as facial contact. Verify the intended surfaces visually. These samples omit shader displacement, animated facial morphs, penetration depth and the path between ticks.

## Research boundaries

[Sega](https://crossroads.virtua-fighter.com/en/) identifies *Virtua Fighter Crossroads*. In [Famitsu](https://www.famitsu.com/article/202606/77387), the producer describes a former boxer using MMA and boxing footwork. In [Automaton](https://automaton-media.com/en/interviews/interrupting-gameplay-for-visual-flair-is-unacceptable-in-a-fighting-game-new-virtua-figther-project-producer-talks-about-the-titles-pursuit-of-reality/), he distinguishes concept footage from playable exchanges and emphasizes player control. These sources establish design priorities. They supply no exact move timings, collision model or animation data.

Create original moves for the game's own fictional fighters. Cite the public observation, its source and any relevant timestamp. Label game-specific choices separately. Use the [movement references](../README.md#motion-references-and-limits) for applicable phases and [rig findings](../workshop/RIG_REVIEW.md) for fitting limits. Keep third-party characters, extracted motions and assets out of the project.

## Coordinator handoff

Use [the run instructions](RUN.md) in the pinned project thread with Codex GPT-6.3 Astra. The proposed cadence is once daily at 09:00 New York time. It is inactive. Any future T3 trigger belongs in that thread with `bindToCurrentThread=true`, `freshSession=false` and `sendMode=queue`. Allow one pending change. Skip stale deliveries instead of catching up in a burst.

> Continue the Fight Club combat lab in this thread. Read combat/RUN.md and carry out one pass on the current study. Use the existing queue, respect any open review and leave a measured handoff.
