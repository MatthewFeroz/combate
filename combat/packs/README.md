# Combat scenarios

Run from the project root. Scan for quick feedback, then record the interesting cases in a fresh directory. Add `--suite all` to include built-in drills. With an approved private Boat session, insert `boat` after `./combate` to run either command across machines.

```sh
./combate scan --pack combat/packs --mirrors
./combate test .build/defense --pack combat/packs/defense.json --mirrors
```

Repeat `--pack` to combine files. Each scene runs with both fighters in both starting slots. `--mirrors` adds same-fighter matches for eight trials per scene. Check `summary.csv` for failures, then inspect the corresponding trial CSV or `.cmb` replay.

- [Movement](movement.json) compares stopping in jab range with reversing out. The lateral shuffle flags rear-knee travel over 75 mm in one tick for review.
- [Throw recovery](throw_recovery.json) checks the Striker's knee from the grip against an idle, guarding, sidestepping, retreating or grabbing opponent, and the Grappler's sasae, sweep, trip, Osoto-gari and hip throw. A tap of Throw breaks a grip in its first 18 frames: `last-escape-72` taps on the last one and `late-escape-80` one frame too late. In `low-sasae-stop-72` a kick held as the throw starts stops it. The `shoulder-toss` scenes press Cross, which is now the hip throw. Gaps run from 65 to 90 cm.
- [Defense](defense.json) compares covering and ducking a cross, then tests switching to low guard after a jab.
- [Ground recovery](recovery.json) runs the get-up, forward roll and back roll after all six throws, plus a get-up pressed just before landing. It checks which throw landed, and limits how far any joint of the downed fighter passes its range and how fast the pelvis, chest, wrists, ankles and knees move.
- [Grappling](grappling.json) tests an early grip break and two bridges. Bridging away from the post breaks the pin. Bridging into it leaves the attacker in control until release.
- [Contact](contact.json) checks a low-kick clash and a guarded three-punch sequence.
- [Exchanges](exchanges.json) checks push clashes, a delayed body kick against a push, a staggered low kick at 70 cm, sasae against guard, wrist turns on two interrupted kicks, jaw and hook damage, clinch entry, kicks against a stationary or rolling opponent, late roll recovery, a double-tap roll request during hitstop and arm rotation during a throw.
- [Stomp](stomp.json) checks that a stomp after each big throw lands on the trunk or thigh, that a raised guard does not stop it and that rolling away escapes it.

## Add a scene

1. Copy a scene into a version 1 pack's `scenarios` array. Give it a unique `name` of up to 45 lowercase letters, digits or hyphens, starting with a letter. Set `gap_m` (0.61–3.02) and `ticks` (1–600 at 60 Hz). Allow time to recover. Set `fighter` to `grappler` or `striker` when only that fighter has the move.
2. Add presses to `attacker` or `defender`. For example, `{"tick": 17, "until": 46, "press": ["guard"]}` holds guard on ticks 17 through 46 inclusive. Omit `until` for a tap. Overlapping presses combine.
3. Write directions relative to each starting slot. The attacker's `near` and defender's `far` point to the same side. For a `near` or `far` throw, press `throw` on the same tick, or the second slot gets the other throw. See [the parser](../scenarios.py) for button and event names.
4. Set `expect.events` to the exact event order across both roles, or `[]` for no events. Set `expect.no_damage` to `true` to forbid health loss. A checked low kick can injure the leg without reducing health.
5. Optional `max_elbow_deg` and `max_knee_step_mm` in `expect` limit either elbow’s bend and either knee’s travel per tick for both fighters. Run with `--mirrors` and inspect any differences before changing the expectation.
6. Set `expect.defender_roll` to require or forbid a roll. The `defender_roll_tick` column records the last tick a defender actually started a roll, with zero for none. A button press alone does not count.
7. Use `max_elbow_turn_deg`, `max_wrist_turn_deg`, `max_knee_turn_deg` or `max_ankle_turn_deg` to flag sudden rotation relative to the parent bone in one tick on either side of either fighter. These checks use simulation poses. Confirm the fitted motion in Studio. `max_recovery_over_deg` limits how far any joint passes its range while a downed fighter gets up or rolls. It skips the simulated fall. `max_trunk_turn_deg` limits how far their pelvis or chest turns in one tick over the same stretch.
8. Use `min_rear_leg_gap_mm` for simultaneous rear kicks. It measures the minimum distance between the two rear leg centerlines from hip to ankle over displayed ticks. Use `min_rear_to_lead_mm` to catch a kick passing through a supporting leg. The check uses the smaller of the two opposing rear-to-lead distances. `reap_gap_mm` takes a low and high value and replaces that check only in a trial where an Osoto-gari lands: the legs must meet, but not pass through each other. It uses whichever pair of legs came closest. `max_throw_press_mm` limits how far arms, trunks and thighs overlap during an Osoto-gari, body drop, hip throw or Sasae, using capsules sized to the fitted fighters. Capsules read deeper than the fitted surface near the knees and elbows; use `depths.csv` from a CPU preview for real depth. All are centerline measurements. Inspect the fitted surfaces in Studio for clothing and skin contact.
9. Optional `actions` and `sites` check the exact order of move names and hit locations. Use `min_damage` to check total damage across the exchange. The [exchanges pack](exchanges.json) includes a jaw hit and an inside hook.
