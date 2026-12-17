# Combate combat lab

The lab replays short exchanges through the same C++ session as Unreal. It checks both fighters as attacker and both player slots, for 76 trials from 19 drills. Run these commands from the repository root.

```sh
python3 combat/lab.py --next
make combat-lab
```

The [study queue](queue.json) records the input cases and open questions. [CombatDrill.h](../unreal/Source/Combate/Private/CombatDrill.h) defines the starting distance, duration and commands. Each command has a first tick, keys and optional inclusive last tick. Author from P1 on the left. The lab rotates both sets of inputs for P2.

- `.build/combat/ticks.csv` contains both players on each 60 Hz tick. The combat frame clock pauses in hitstop. Joint measurements use display poses before MetaHuman fitting.
- `.build/combat/summary.csv` compares trial outcomes with [baseline.csv](baseline.csv). A identifies the attacker, D the defender. Fresh jabs are tested on copies of the state with a neutral opponent. Linked punches can start earlier.
- `make check-frame-data` compares fresh game measurements with the [frame guide](../docs/index.html) and its recorded replays. See the [guide checks](../CONTRIBUTING.md#frame-guide).

## Reproduce an angled jab

With a [local Unreal roster](../unreal/README.md), run the same exchange in the game.

```sh
python3 unreal/launch.py --drill jab-angle --fighter striker --slot 2 --orbit -32
python3 unreal/launch.py --measure
```

The drill starts at 1.46 m. The attacker steps for eight ticks and jabs on tick 9. Use **T** to replay, comma to rewind, period to step and **Esc** to resume. Movement or attack input takes over from the script. Compare the standing miss against the step, guard, retreat and interruption cases.

## Known motion limits

The editor's `--measure` command records 64 contact markers against CPU-skinned surfaces in the preview roster. The Striker's angled jab scores on tick 20. The marker is 1.37 mm from the attacking body and 57.44 mm from the defending face. The Grappler scores on tick 18 with offsets of 30.58 and 42.76 mm. Marker distances are unsigned. They cannot establish mesh separation or penetration. The measurement excludes animated face morphs and shader displacement.

An earlier triangle-to-triangle study of this setup found minimum attacking-body to face gaps of 40.991 mm for the Striker and 64.785 mm for the Grappler. Moving the head target to the fitted joint delayed one hit and lost the Grappler's angled jab, clean hook and early counter. That experiment was rejected. Recheck the path through all four collision slices before changing the solver.

The interrupted lead hook also has an abrupt change at the lead foot and elbow. Peak foot rotations are 22.87° and 12.73° for Grappler and Striker. Peak elbow travel per tick is 126.06 and 83.28 mm. A passing comparison preserves the reference behavior, including these issues. Inspect moving poses, planted soles and the actual rendered contacts in addition to the numeric checks.
