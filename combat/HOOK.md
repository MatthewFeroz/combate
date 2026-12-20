# Lead hook study

19 December 2026 · Combate · Back + Jab

The old hook sent the fist on an upward diagonal and could pull a stopped arm abruptly toward guard. The current hook brings a bent arm across with the ribs, raises the punching shoulder and keeps the other hand near the chin. The punch uses the Grappler’s left hand or the Striker’s right. A reach outside the fitted arc can miss.

## What the references support

| Evidence | Observation | Decision for the game |
| --- | --- | --- |
| [Tony Jeffries](https://www.youtube.com/watch?v=MJmHnyBjC6s&t=4s), 4 June 2019, 0:04–0:09, 0:12–0:20, 0:23–0:26 and 0:41–0:46 | This is a rear hook following a jab. The punching shoulder covers the chin, the forearm comes across and the rear foot turns. He shows overrotation and a wide swing as mistakes. | Keep the relationship of fist, elbow and shoulder. Use the lead side for the existing move. Do not copy the rear pivot or require a jab first. |
| [Fran Sands, mid-range lead hook](https://www.youtube.com/watch?v=URd4pL3gzbs&t=41s), 16 February 2010, 0:41–0:46 and 1:03–1:04. [Coaching notes](https://www.myboxingcoach.com/punching-mid-range-left-hook/) | The body turns off the lead foot. The other glove stays near the chin. | Drive the arc from the turning trunk. Keep the rear hand ready. |
| [Sands, short lead hook](https://www.youtube.com/watch?v=SGOLFLBxamo&t=22s), 18 April 2010, 0:22–0:35. [Coaching notes](https://www.myboxingcoach.com/punching-short-range-left-hook/) and [AIBA coaching manual, p. 47](https://www.iba.sport/wp-content/uploads/2015/03/AIBA_COACHES_MANUAL-compressed.pdf#page=47) | A compact hook can travel a shorter arc with more elbow bend. | Fit the bend to the distance and limb lengths. A single fixed elbow angle would exclude working ranges. |
| [Stanley et al.](https://doi.org/10.1080/24748668.2018.1525651), 2018. [Dinu and Louis](https://doi.org/10.3389/fspor.2020.598861), 2020. [Gatt et al.](https://doi.org/10.1080/14763141.2021.2006296), 2021 online | In the first study 15 amateurs threw maximal bag punches. Lead-hook peak fist speed was 11.95 ± 1.84 m/s. The second study highlights shoulder contribution in the rear hook. The third measured wrist motion in 29 elite boxers. | Inspect the entire chain and keep wrist bend separate from travel. Bag speed, rear-hook measurements and boxing gloves cannot set a damage multiplier for a bare-hand or wrapped-hand game exchange. |
| [Local gi study](CLOTHING.md#local-gi-reference-paired-with-studio-checks), 19 December 2026, 0:08.40–0:09.50 | At 0:08.80 the wrist emerges, the sleeve hangs below the elbow and the lapel stays seated. | Compare this phase with the Grappler at tick 13. The recording shows a solo gesture with a hoodie under the gi. It supplies no contact force or measured cloth stiffness. |

## How it works

[Motion.cpp](../engine/Motion.cpp) times the turn, pivot, swing and return. [Pose.cpp](../engine/Pose.cpp) uses the actual arm spans and height difference to resolve the arc. The fitted shoulder rises and comes forward with the chest. After impact the stored directions of the stopped arm guide release. Guard entry limits elbow movement during an incoming punch. During ordinary punch stun the arm rotates from its interrupted pose and blends its bend separately. These last two changes can affect other punches.

The timing and rotation limits are approximations. No new step, reach extension, damage multiplier or gi solver was added. The visible piece of skin on the shoulder was present at rest. The lower edge of the head mesh extends into the jacket area. Clothing coverage and elbow folds need their own work.

## Reproduce

Run from the consolidated checkout. The retained captures live under the local review directory. The first command makes a fresh comparison without replacing either recorded set.

```sh
review="dist/Review/Daylight/Lead hook"
./combate verify-move lead-hook --mirrors --drill hook-guard --drill hook-close --before "$review/Before"
./combate compare "$review/Before" "$review/After"
./combate compare "$review/Before/fit" "$review/After/fit"
./combate replay "$review/After/part-1/move-lead-hook-open-0-12-p1.cmb" --loop --tick 0
./combate replay "$review/After/part-1/move-lead-hook-interrupt-0-21-p2.cmb" --tick 9
```

Use **I** to inspect the fitted surface. **B** compares a saved take with a resimulation. Leave it on the recording when viewing the original movement.

## Results and remaining defects

All times use the displayed 60 Hz ticks, with four simulation slices per tick. These are measured changes in the game. A passing replay confirms reproducibility.

| Matched measurement | Before | Installed motion |
| --- | ---: | ---: |
| Largest lead elbow displacement over 48 trials | 138.3 mm | 88.0 mm |
| Guard entry, `hook-guard-0-21-p1`, P2 tick 1 | 138.3 mm | 77.0 mm |
| Interrupted hook, `move-lead-hook-interrupt-0-12-p1`, P1 tick 22 | 120.6 mm | 35.3 mm |
| Peak wrist turn per tick | 39.2° | 26.1° |
| Peak lead elbow flexion | 142.7° | 143.2° |
| Ticks with opposing mesh crossings, six matched editor takes, 422 ticks per version | 30 | 8 |
| Largest opposing intersection span in the open Grappler hook | 122.9 mm | 34.1 mm |
| Peak upper-arm twist in that take | 91.4° | 61.9° |
| Severe ticks including clothing, six editor takes | 252 | 253 |

Each run covered 3,328 ticks with both rigs, slots and mirrors. Each produced 16 clean hits, 16 blocks, eight misses and eight jab counters. Contact timing or location changed in 14 cases. Health changed in 22. The maximum remaining wrist displacement of 100.4 mm occurred on the counter-jab at tick 10. The largest remaining elbow displacement came from the Striker mirror miss.

The current [Grappler card](../frame-data/index.html#grappler-move-lead-hook) reports a 27.1 hit at 0.86 m, down from 47.7. The [Striker card](../frame-data/index.html#striker-move-lead-hook) reports 60.5, up from 43.8. The change follows altered contact. The spread is unresolved and has not been validated against human injury.

The final Linux check searched 8,640 variants and verified 2,072 exact replays over 260,104 ticks. Eight packaged Mac drills ran at 59.97–59.99 fps with separate camera angles for hits, blocks, misses and interruptions. In ten packaged fits from tick 0 through 42, the inspector reported zero bend, snap or mat alerts, 23 ticks with opposing crossings and 223 severe ticks including clothing. At tick 9 of the interrupted Striker hook in slot two, the opposing forearms still intersect. The 252.3 mm skin-to-kit span describes the extent of a crossing, not penetration depth. No physical gamepad was connected.
