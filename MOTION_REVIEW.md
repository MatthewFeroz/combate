# Combate motion review

Keep one current note per move. Use game speed and alternate angles, both physiques and both sides. Check stationary and moving contact, correct guard, duck, whiff, interruption, joint continuity, foot contact and return to neutral. Preserve frame windows. Pause for visual review once all ten moves, pin, roll and get-up pass without material known issues. Builds are local only.

## Jab against a raised arm · December 25, 2026

**Cause.** Nothing kept a jab apart from an idle defender's arms. The forearm went 68 mm into the raised arm on the skin and still hit the face.

**Change.** `meetArms` runs before contact is tested. The jabbing arm and the arm in its way share the push by mass, and the jab carries more. An elbow folded to its limit can only swing about the shoulder, and a hand against its own face holds. The push fades over later slices. Collision and drawing use the same pose. Guards, clinches, pins and two meeting punches keep their own contact.

**Measure.** Deepest arm overlap on the CPU skin, before and after.

| Drill | Before | Now | Jab |
| --- | --- | --- | --- |
| `jab-step`, Grappler on Striker | 68 mm | 17 mm | Hit 18, now stopped |
| `jab-step`, Striker on Grappler | 70 mm | 30 mm | Hit 20, now 21 |
| `jab-angle`, Grappler on Striker | 67 mm | 20 mm | Hit 18 both |

Single jabs from 0.62 to 1.66 m, both slots, all lineups:

| | Before | Now |
| --- | --- | --- |
| Grappler standing | 132/212 | 124/212 |
| Striker standing | 156/212 | 154/212 |
| Grappler stepping in | 212/212 | 174/212 |
| Striker stepping in | 212/212 | 212/212 |

**Remaining.**

- With opposite stances, the second jab of 1-1 and 1-1-2 is stopped near 1.0 to 1.2 m. Their frame cards sample 1.12 m and now find no contact.
- A stopped jab reports Miss.
- The gi sleeve is treated as a 55 mm forearm, so loose cloth can still overlap.
- Only the jab meets the arms. Crosses and hooks are not covered.

Not run in Unreal.

## Get-up and ground rolls · December 22, 2026

The get-up and both ground rolls are rebuilt in `engine/Rise.cpp`. The positions are authored and estimated by eye. Balance and muscle effort are not solved.

There is one get-up for every throw, a sit-up stand-up: curl and sit up the way the body already lies, post the rear hand behind the hip, plant the lead foot, lift the hips on hand and foot, step the rear foot under the body, stand. All six throws land on the back, so nobody turns over on the floor. The turn toward the opponent is spread over the lift and the stand, head and shoulders first, then the hips, pivoting on the feet.

There is one shoulder roll, used forward and back: knees to the chest, turn on the back as the hips rise, go over the shoulders, take the weight on both hands and the feet, stand without stopping in a half-kneel. The forward roll now bends its path around the thrower. Before, it was refused for lack of room after an Osoto-gari, and after a hip throw or foot sweep when pressed at landing. In open space it is no longer refused after any throw. Close to the ring edge it still can be.

The beats, supports and time are the same after every throw. The amount of turn differs, so the poses only match once the fighter is upright.

Press to standing, the same for all six throws, both fighters and both slots, always facing the opponent:

| Press, ticks after landing | -10 to 0 | +1 | +5 | +10 | +20 | +80 |
| --- | --- | --- | --- | --- | --- | --- |
| Standing, ticks after landing | 73 | 73 | 73 | 73–74 | 80 | 140 |

A press in the last ten ticks before landing counts for every throw. Throw advantage is unchanged. Saved exchanges move to version 10 to keep the remembered press. Older files still load.

`packs/recovery.json` covers this for both thrown fighters, both slots and mirrors, names the throw it expects, and limits trunk turn, wrist turn, knee travel and joint range. The first version of this rebuild turned the body over in about six ticks and fails all 96 trials. This one passes all 96. Worst values over presses from landing to lying still, against that first version:

| | Get-up | Rolls |
| --- | --- | --- |
| Pelvis or chest turn in one tick | 26° to 9.3° | 26° to 12.4° |
| Joint travel in one tick | 281 mm to 138 mm | 275 mm to 175 mm |
| Past joint range | 21° to 16° | 139° to 20° |

Remaining:

- An Osoto-gari back roll pressed about 20 ticks after landing turns the hips up to 12.4° in one tick. The body is still settling from the fall. Every other roll stays under 10°.
- In the get-up the lead ankle rolls 16° past its range for a few ticks as the foot lands on the turn, and the posting arm reaches 15° past its range behind the back.
- For up to seven ticks after an early press nothing counts as bearing weight, because the body is still bouncing from the landing. The back roll also has one tick between the shoulders leaving the mat and the hands taking the weight.
- After a foot sweep or inside trip the feet lie against the thrower's leg, so the legs still touch for two or three ticks as they lift.
- The short sidestep roll out of a broken pin is still the older motion in `engine/Fall.cpp`, and joints there pass their range by up to 93°. The shared get-up follows it. The Grappler's rear elbow now moves 145 mm in one tick there, from 373.

Not run in Unreal, so clothing and skin contact are unchecked.

## Body drop and hip throw · December 22, 2026

The Grappler's grip has four throws on four buttons: Jab body drop (tai-otoshi), Cross hip throw (o-goshi), Low sasae, Kick Osoto-gari. Directions still pick the older throws. The Grappler's grip knee is gone. The defender gets one guess: a held punch stops these two throws, a held kick stops the rest.

`engine/Throw.cpp` plays keyframes from `engine/ThrowKeys.inl`. The beats are estimated by eye from Kodokan demonstrations of the [body drop](https://www.youtube.com/watch?v=4x6S3Q-Ktv8) (side view, 5.55–7.2 s) and the [hip throw](https://www.youtube.com/watch?v=yhu1mfy2vJ4) (side view, 5.9–7.6 s). The entry, turn and lift are authored, not solved from forces. From release (0.88 s body drop, 1.00 s hip throw) the thrown fighter is the simulated body.

**Cause.** The first version put arms up to 170 mm and trunks up to 113 mm inside the other body. It kept bodies apart with shapes thinner than the clothed fighters and never tested an arm against the other body. The body drop also carried the opponent over the head like a hip throw, played faster than the footage.

**Change.** Both throws use the fitted sizes from Osoto-gari. Each hand and elbow is searched for from where it was on the last tick, so an arm goes around a body and stops short when the grip is out of reach. In the body drop the thrower stays low and across, and the opponent passes over the right side at the speed of the footage. In the hip throw the wrapping arm goes under the arm and round the back, and the sleeve is held through the carry. Planted feet turn on the ball. The smooth path that clears the bodies is written into the keys, so the run-time push is a small correction. Pushing up to 30 cm at run time had moved the head 169 mm in one tick and then stalled it.

**Measure.** Worst depth from tick 30 to release over both slots at 0.65, 0.72 and 0.90 m, Striker/Grappler rival. Where the slots share a pose and differ, the lower reading is used, because the measure misreads single points by up to 50 mm.

| | Body drop before | Now | Hip throw before | Now |
| --- | --- | --- | --- | --- |
| Thrower's arms / torso | 137/151 mm | 20/17 mm | 156/170 mm | 16/9 mm |
| Thrower's arms / legs and head | 34/50 | 0/0 | 154/140 | 5/23 |
| Torso / thrown arms | 171/170 | 17/19 | 115/147 | 3/13 |
| Arms / arms | 162/153 | 25/25 | 153/170 | 27/25 |
| Torso / torso | 92/113 | 0/0 | 71/78 | 14/16 |
| Torso / thrown legs | 0/0 | 0/10 | 51/86 | 16/12 |
| Legs / legs | 0/67 | 11/63 | 53/74 | 6/70 |
| Head / any part | 46/68 | 0/0 | 77/78 | 0/0 |
| Thrower's arm travel in one tick | 126/134 | 89/89 | 167/168 | 90/90 |
| Thrown arm travel in one tick | 115/105 | 89/88 | 133/123 | 109/108 |
| Past joint range, thrower | 10/10° | 9/9° | 87/86° | 10/10° |
| Past joint range, thrown | 35/40° | 3/4° | 0/18° | 0/1° |
| Planted foot slide | 25/25 mm | 5/5 mm | 29/29 mm | 2/2 mm |
| Landing tick | 93/93 | 92/92 | 97/97 | 94/94 |
| Damage | 23.3/29.8 | 25.0/29.0 | 49.9/51.1 | 46.1/54.1 |
| Throw advantage | 56 | 55 | 43 | 40 |
| Centre of mass, downward at landing | 2.87/2.82 m/s | 3.42/3.36 | 3.21/2.85 | 3.21/3.10 |
| Pelvis at landing | 2.98/2.88 m/s | 3.86/3.70 | 3.95/3.60 | 4.09/3.82 |
| Chest at landing | 1.53/1.39 m/s | 2.84/2.80 | 3.20/2.76 | 2.28/2.16 |

The body drop's landing damage factor is 55, from 90, so the faster landing costs about the same.

`shoulder-toss` and the new `body-drop` cases in `packs/throw_recovery.json` fail above 45 mm of capsule overlap (`max_throw_press_mm`). The first version reads 214–253 mm, this one 6–34 mm.

**Remaining.**

- The body drop's trunks stay about 48 mm apart on average during the pull, and the opponent passes higher over the back than in the footage. The first version was closer only because the bodies overlapped.
- Against the Grappler the hip throw's trunks part by up to 90 mm at ticks 57–63. Hip and thigh carry the contact.
- The hip throw's chest lands slower than before, while the pelvis and centre of mass land as fast or faster.
- The 63–70 mm between the Grapplers' legs is the shared clinch pose at tick 30. It clears as the throw starts.
- The thrown body surges by 16 mm for one tick at tick 70 of the body drop, on the Striker.
- After release the thrower's hand moves up to 122 mm in one tick, from 119, and the thrown hand 123/113, from 100/96. The thrown leg moves up to 178/171 mm in the body drop, from 168/163, and 155/150 in the hip throw, from 112/116.
- After a body drop from 0.90 m the thrown Striker's toes turn 17° past their range as the body settles.
- The body drop's thrower lets go of the sleeve at release instead of guiding the landing.

Not run in Unreal, so the fitted cloth and skin there are unchecked.

## Sasae arms and block · December 22, 2026

In the Sasae the arms went up to 74 mm into the other fighter, and the blocking foot left the shin before the leg lifted.

**Cause.** Both grips steered the hands to a point on the other body and never tested the arm against it.

**Change.** Each arm bends around the other fighter's trunk, legs and arms, using the sizes measured for the Osoto-gari. During the pull the thrower's hands settle on the nearest surface and stop there. The blocking foot stays on the low shin two ticks longer, and the tripped foot lifts clear of the mat as it leaves. The timing of the block follows a [Kodokan and IJF Academy demonstration](https://www.youtube.com/watch?v=699i--pvYmE) at 45–47.8 s, read by eye. The other throws replay identically.

**Measure.** Worst value from tick 32 to release, at 0.65, 0.72 and 0.90 m in both slots, Striker/Grappler rival:

| Measure | Before | Now |
| --- | --- | --- |
| Thrower's arm in the body, head or legs | 73/32 mm | 7/0 mm |
| Thrown fighter's arm in the thrower's body | 55/0 mm | 0/0 mm |
| Arm in arm, mostly the hand on the held arm | 74/67 mm | 19/18 mm |
| Average gap from the lead hand, ticks 36–56 | 10/12 mm | 11/6 mm |
| Average gap from the sleeve hand, ticks 36–56 | 0/3 mm | 14/14 mm |
| Trunks and legs, including the block | 13/2 mm | 13/7 mm |
| Thrower's elbow, largest move in one tick | 80/83 mm | 79/76 mm |
| Thrown fighter's elbow | 144/153 mm | 144/157 mm |
| Support foot slide | 5/4 mm | 1/1 mm |
| Tripped foot dragged along the mat | 105/110 mm | 24/8 mm |
| Downward speed of the body at landing | 3.57/3.37 m/s | 3.62/3.40 m/s |
| Damage | 31.2/36.0 | 30.9/35.0–35.7 |

Landing tick 70/69 and advantage +69/+68 are unchanged. `verify-move` now reports arm overlap for the Sasae as `throw_press_mm`. The drill, move and pack cases read 4–11 mm, from 48–132.

**Remaining.**

- For the first two ticks of the throw, 30 and 31, the arms still overlap by up to 28 mm. That comes from the shared clinch pose.
- Joints still past their range, as before: the thrower's right ankle rolls 18/22 degrees too far, and the thrown Grappler's right ankle 22. The thrown Grappler's right upper arm twists 38 degrees too far, from 58.
- The hands rest beside the sleeve and shoulder. The fingers do not close on the cloth, and from tick 57 the lead hand is 8–15 cm away as the body falls, four ticks before the release.
- The pose is steered, not driven by forces. It has not been checked on the fitted Unreal surface.

## Osoto-gari body clearance · December 22, 2026

Matthew saw the throwing arm go through the opponent's chest at tick 50. It did, by up to 171 mm, and the section below was wrong to say no body part passed through. The crossing count it relied on does not measure depth. A first fix kept the arms out but left the chests 107–262 mm apart, with the lapel arm straight and the fist at the chin.

**Cause.** The keyed throw kept bodies apart with shapes 30–55 mm thinner than the clothed fighters, aimed the gripping hand at or inside the chest, and never tested an arm against the other body. The wide spacing in the first fix came from the reaping leg. It swung 26 cm sideways, so its thigh pushed the other fighter away.

**Change.** Bodies are separated using sizes measured from the fitted surface. The reaping leg swings nearly straight forward and hooks at the end. The thrown fighter leans until the near sides of the two chests touch, up to 26 degrees, and the lean fades out as the calves meet. The lapel hand holds the collarbone with the elbow bent and down. Each arm bends around the other fighter's trunk, legs and arms, except the thrower's sleeve arm, which follows its keys. A hand that cannot reach stops short. The section above brings the body drop and hip throw onto the same sizes.

**Measure.** `combat/preview.py` writes `depths.csv`: how far the skin or cloth of one fighter sits inside the other, by body part and tick. The first version of this measure decided once, in the guard stance, which cloth faces outward, so it missed the armpits and misread open sleeves. It now decides on every tick. All numbers here use the corrected measure and vary by about 5 mm with point sampling. Worst depth from tick 30 to release, Striker/Grappler rival:

| Parts, thrower / thrown | `main` | Now |
| --- | --- | --- |
| Forearm / torso | 156/171 mm | 13/8 mm |
| Upper arm / torso | 157/171 mm | under 5 mm |
| Torso / held upper arm | 133/165 mm | 14/11 mm |
| Torso / torso | 107/112 mm | 0/2 mm |
| Torso / reaped thigh | 84/75 mm | under 5 mm |
| Reaping thigh / reaped thigh | 95/94 mm | 10/19 mm |
| Reaping calf / reaped calf | 43/86 mm | under 5/28 mm |

From tick 44 to 60 the chest surfaces are 4–29 mm apart against the Striker, and between 21 mm apart and 2 mm overlapping against the Grappler. The lapel elbow is bent 65–99 degrees and the fist is 12–13 cm below the base of the neck.

`osoto-72` fails above 110 mm of capsule overlap between arms, trunks and thighs (`max_throw_press_mm`). The old throw reads 241/255 and this one 67/74. The reap gap check reads whichever pair of legs met. Against the Grappler it had been reading the entry step.

Landing tick 81, advantage +38 and a planted foot that slides 0 mm are unchanged in both slots at 0.65, 0.72 and 0.90 m. Calves meet at 128/122 mm between centres. Damage is 45.9/45.9, from 47.8/50.9. The held arm goes 13/7 degrees past its range behind the back, from 16/12.

**Remaining.**

- The thrown fighter's joints move faster as the body is pulled in: the free elbow 166/142 mm in one tick around ticks 37–40, from 80/120, and the held wrist 121/170 mm, from 93/152. The thrower's lapel elbow moves 151 mm at tick 36 against the Grappler, from 119. The lead elbow stays at 86/79 mm.
- The sleeve grip closes 29/51 mm into the forearm, and the held hand passes 61/28 mm into the thrower's forearm around tick 37.
- The feet and ankles press 38/40 mm into each other during the reap, ticks 56–64.
- Against the Grappler the reaping shin brushes the caught leg by up to 32 mm at tick 40, before the reap.
- As the throw starts, the lapel hand still sits where the shared clinch pose puts it, 31 mm into the Striker's chest for 2 ticks. Starting from 0.65 m, the stepping leg brushes the Striker's shin by 40 mm at tick 34.
- At 0.90 m the thrown Striker's free upper arm twists 3 degrees past its range for 1 tick. On `main` it does not.
- As the body is released at tick 72, the lapel forearm presses 26 mm into the Striker's chest for 1 tick. After the landing the held hand rests up to 26 mm in the thrower's thigh and hand.
- The entry and the lean are authored and solved for contact, not driven by forces. The result has not been checked on the fitted Unreal surface.

The same measure on the other takedowns, worst arm depth between ticks 30 and 71, Striker/Grappler rival: body drop 171/170 mm, hip throw 157/170, Sasae 74/63, foot sweep 69/74, inside trip 29/65. They are not changed here.

## Stomp on a downed fighter · December 22, 2026

Body Kick over a downed fighter used to count contact from about half of the windup. The foot touched a hand, elbow or the head while the knee was still rising, stopped there and went home. The knee now lifts, and the heel drives down over the last four windup ticks onto the nearest part of the trunk. Contact only counts from three ticks before the active window. The lead foot takes the step, the thrower turns to the body, and an arm in the way is pushed aside. A rolling fighter cannot be stomped. The STOMP prompt and the move use the same check.

Six throws, both defenders and slots, with a press every four ticks from 60 to 200, gave these totals against a fighter lying still:

| | Before | After |
| --- | --- | --- |
| Stomps that landed | 424 of 434 | 520 of 520 |
| On the trunk | 118 | 348 |
| On a hand or elbow for no damage | 104 | 0 |
| On the head | 42 | 0 |
| Ribs damage, low, mean and high | 23, 49, 63 | 30, 46, 71 |
| Thigh damage, low, mean and high | 7, 13, 18 | 10, 21, 26 |

The prompt matched the press on all 10,680 sampled ticks. It was wrong on 1,228 before. Knee travel in those stomps peaks at 182 mm per tick, and at 239 mm against a fighter who rises after a sasae. The planted foot slides up to 25 mm.

Ribs after a hip throw take 60 to 71 of 160, the strongest result. The foot still sinks slightly into the belly or thigh after a sasae or sweep. A fighter who is rising is often brushed for light damage instead of missed cleanly. A ground kick, with the KICK prompt, can still stop on a hand for no damage. CPU previews only, with approximate skin and cloth.

## Osoto-gari · December 22, 2026

Osoto-gari is now a keyed throw in `engine/Throw.cpp`, like the body drop and hip throw. Its old steering code in `engine/Pose.cpp` and the shoulder pivot in `engine/Motion.cpp` are deleted. The beats and their timing come from a [Kodokan and IJF Academy demonstration](https://www.youtube.com/watch?v=c-A_nP7mKAc), mirrored for a right-handed grip: step beside the foot, chest to chest, leg through, calf to calf, reap, land on the back, hold on one leg, stand. Poses were estimated by eye from the side view at 18.4–20.8 s, the slow motion at 24–33.6 s and 89–104 s, and the views from behind at 37.2–40.4 s and 50.0–53 s.

The fall is the simulated body from release, 41 ticks into the throw. The thrower keeps the sleeve through the landing with a pull of at most 220 N and lets go before standing. The reaping calf pushes the caught leg.

Measured in the open drill on both rivals, both slots, at 0.65–0.90 m. Ranges are Striker/Grappler rival:

- Lands 70 ticks after the grip locks, from 61/60. Damage 47.8/50.9, from 44.0/56.2. The thrower's advantage is 38 ticks, from 66/65, because the finish is held.
- Supporting foot slides 0 mm, from 352/308. Calves meet at 106/96 mm between centres, about touching; before, the legs never came closer than 177 mm.
- Both of the thrown fighter's feet stay on the mat until the calves meet. In the footage the free foot leaves first and the reaped foot last, and that is the order here.
- The thrower's joints stay within 2 degrees of their ranges. The sleeve arm ran up to 77 over.
- After landing, the head stays at least 376 mm from the supporting shin and 845 mm from the reaping foot.

The two pack cases that reach this throw, `osoto-72` and `knee-sweep-80`, used to require the legs to stay 175 mm apart, which forbids a reap. When an Osoto-gari lands they now require the closest approach to be 95–130 mm (`reap_gap_mm`). The old throw fails that at 177 and 330 mm. It checks the closest approach over the whole exchange, so it does not prove the contact came at the reap.

Remaining: the entry is authored, not solved; the thrown sleeve arm runs 16 degrees past its range behind the back for 3 ticks (12 for 6 ticks on the Grappler); against the Grappler the thrower's supporting leg brushes the caught leg by up to 16 mm; the held forearm comes within 20 mm of the supporting shin after the landing; the freed arm stays up for a moment as the fallen fighter rolls.

On the fitted Unreal surface, against both rivals, clothing and skin of the two fighters cross on 95/98 ticks, from 62/69. Most of it is chest to chest and thigh to thigh, which never met before; the held forearm also crosses the supporting trouser leg for about 20 ticks after the landing. The check reports the length of the crossing, not its depth. The section above gives the depths, which were large. Feet go at most 2.2 mm into the mat, from 0.5.

## Landing from a throw · December 22, 2026

A conscious fighter now takes the mat instead of springing off it. Muscle drive drops within 0.04 s of the first contact, so the body lands loose. The back arches from 0.09 to 0.48 s, then the fighter curls onto the struck side with the knees up and the forearms over the ribs, and eases out between 1.6 and 4.5 s. A harder drop gives a stronger reaction. Holding Guard cuts it by 60%. Knocked-out fighters fall as before.

**Measured** against `337aa82`, Grappler throwing, both opponents, with and without Guard:

| Highest rise after first contact, mm | Before | After |
| --- | --- | --- |
| Head, hip throw | 241–455 | 71–121 |
| Head, body drop | 132–272 | 64–109 |
| Head, Sasae | 163–209 | 66–120 |
| Chest, hip throw | 66–179 | 23–38 |

- Landing tick and landing damage are the same in all 24 cases. No landing event moves in the 876 mirrored suite and pack trials, and all pass.
- 50 of those trials change after the landing, mostly follow-up kicks that meet a knee or hand in place of the ribs or shin, up to 8 ticks earlier or 3 later.
- An unbraced Osoto-gari rolls the fighter onto the side, so the head ends higher: 221 mm on the Striker, from 170. The rise in the first 16 ticks falls from 149 to 86 mm.
- Joints during the fall stay within 3.8° of their range, unchanged. Ankles run 1.8° over for 2 ticks.
- The new resting pose pushed the late hip throw stand-up 0.4° past its ankle limit. The knee now tracks slightly further outward in the plain stand-up, which brings that case from 16.4° to 14.9°, below the 15.3° it had before.
- Saved exchanges move to version 11 to keep the reaction. Older files still load.

**Estimates, not validated against people:** the timing and strength of the arch and curl. The published throw studies report head acceleration and contact order, not rebound or what the thrown person does next. Not yet checked on the fitted surface in Unreal or in a packaged game.

## Falls as a simulated body · December 21, 2026

Every fall, knockout and takedown landing now runs on a jointed rigid body in `engine/Ragdoll.cpp`. The scripted stiff tip, fold, collapse and limp poses are deleted. Seventeen parts carry segment masses, inertia and the velocity they had at the blow or the release. Joints stop at the ranges in `engine/Anatomy.hpp`, and the clothed outline rests on the mat with friction. Parts of the body push each other apart. The other fighter is an obstacle that does not give way. A conscious fighter braces and tucks the chin; a knocked-out fighter has only passive joint stiffness. Hits on a downed fighter push the body. The body stays simulated until the fighter gets up, rolls or is pinned, then blends into that motion over 0.2 s.

**Measured** against `d66652b`:

- **Takedowns, both opponents.** Landing tick and damage: foot sweep 57/58 to 58/59, 25.6/23.4 to 25.0/22.9. Sasae unchanged at 69/70, 36.1/32.6 to 36.0/31.2. Osoto-gari 71/73 to 71/72, 53.1/45.9 to 56.2/44.0. Inside trip 64/65 to 76/68, 24.1/22.2 to 19.8/18.4.
- **CPU fights from seeds 3720 and 3740, 160 captures, both fighters.** No wrist, neck, hip, knee or elbow leaves its range during a simulated fall. What remains is toe turn up to 16° over, ankle roll up to 5° for 9 ticks and one spine bend 7° over for 2 ticks. No joint centre goes below the mat.
- **Fitted surface in Unreal.** Three Grappler knockouts rest at most 3.9, 4.8 and 5.5 mm into the mat and the Osoto-gari landing 0.4 mm. The scripted jab knockout was 0.2 mm.
- **Drills.** 408 suite trials pass and replay exactly. Of 396 pack cases the same 66 fail as before. Downed heavy kicks hit in 72 of 72 trials, from 64. Downed low kicks hit in 71 of 72, from 72; the miss passes over a leg that is still falling aside after an inside trip.
- The simulation costs 0.13 ms per tick while a body is falling, 0.15 ms at worst over one knockout.

**Estimates, not validated against people:** muscle and passive joint stiffness, damping, mat friction, clothing thickness, the 10° resting elbow, the resistance of the calf against the thigh past 115°, the strength of the thrower's hold on the sleeve in an Osoto-gari, and the landing damage factors, which were set to keep takedown damage near its earlier values.

Still wrong or open:

- Toe turn. `measure` counts outward turn as negative, so the 30° inward and 40° outward limits are swapped for every pose. The worst fall measures 46° outward.
- In two of the three inspected knockouts the Grappler rests with a knee folded to 127–130°, and the thigh and shin trousers overlap at that angle.
- One landing in those fights, the hook knockout in `bots-3731-21-p2`, gains 81 J in one tick when the shoulder lands as the back reaches its extension limit. The legs kick up; the body's centre does not jump.
- The falling body does not push the standing fighter.
- The falls have been checked in rendered frames and measurements, not watched at full speed in a packaged game.

## Joint ranges · December 20, 2026

Every pose passes `jointLimits` before contact and rendering. `engine/Anatomy.hpp` holds the range of each joint and measures a pose against it: spine, neck, shoulder girdle, shoulder, elbow, forearm, wrist, hip, knee and ankle. The neck, wrist bend, wrist side bend and forearm twist are now clamped there for every pose. Over the 1,000 local replays (115,120 ticks, both fighters), poses outside range fell from 5,162 to 0 for the neck, from 22,731 to 382 for forearm twist and from 5,221 to 68 for wrist side bend. No event, damage figure or largest joint step changed. The remaining forearm cases are the back-roll landing (up to 6° over) and clinch hands (up to 14°). The remaining wrist cases are the clinch knee (up to 19°).

Hip fold and rotation are held for every pose by turning the knee about the line from hip to ankle. Feet and hip sockets are not moved. Rotation is the shin's turn about the thigh, measured from the plane through the thigh and the pelvis's side axis, so a knee carried out to the side of a folded hip counts as a sideways raise and not as rotation. The first version of this measure counted it as rotation: it reported 43,486 poses out of range where the true figure is 17,980, and it swung a checking knee 340 mm inward. The knee now moves to the nearest position that brings the hip inside range, weighed against how far it has to turn, so a leg a few degrees over keeps a small residue instead of being swung across.

With the limit on, the standing motions that relied on impossible hips were rebuilt. All 1,000 replays pass with no failed expectation and `verify-move --mirrors` passes for the body kick, low kick, push kick, clinch and clinch knee. Over 460,480 leg poses, hip rotation outside range falls from 17,980 to 3,190 and hip raise from 12,342 to 1,092. No standing strike is outside hip range.

- **Body kick.** The pelvis tilts toward the support side as the kick rises and the waist bends back against it, and the pelvis turn can no longer run ahead of the leg. At contact (`kick-hit`, tick 23) the kicking thigh is 56–62° from straight down against a limit of 65°. It was 80–87°. Spine side bend is 24.5° of 35°. All four pairings land on the ribs for 65.0–73.9 damage (67.7–73.1 before).
- **Low kick.** Same coupling with a smaller tilt. In `pack-staggered-low` Striker against Striker the kicking hip rotates 27–39° against 45°, down from 68–81°, and the pelvis is 30° past square at contact instead of 57°.
- **Clinch knee.** The pelvis turns 22° past square instead of 39° and the hip drives 23 mm forward and 14 mm across. The Grappler's thigh is raised 105.8° against a limit of 107° (105° against 86° before). Damage in the four pairings is 34.8, 40.4, 35.4 and 44.8 (33.8, 38.4, 35.9 and 44.9 before). The fighter receiving the knee turns the pelvis with the leg that opens the lane.
- **Leg check.** The defender rises 0.17 body scale out of the low guard as the foot lifts. The checking thigh is raised 111–114° at 28–32° outward against a limit of 113–116°; it was 120–124° at 59–66° outward against 71–77°. The support knee bends 89° instead of 118°. The block lands on the same tick and site as before the limit in all four pairings.

Against the replays from before the limit, 40 trials in 16 scenes change an event and 168 trials in 35 scenes change damage by more than 0.5. Inspect these three: in `guard-reply` Grappler against Grappler the third body kick passes the guard to the ribs on tick 168, in `pack-knee-retreat-72` Grappler against Striker a clinch knee that missed now lands on the pelvis on tick 37, and in `push-vs-round` Grappler against Grappler a clash becomes a body kick to the elbow on tick 24. The largest knee step goes from 179 to 176 mm. Two trials of `guard-reply` gain an ankle step over 200 mm (156 to 212): the kicking foot accelerating into contact, checked tick by tick.

Still outside hip range: pins, bridges and trip landings hold the shin 74–80° outward of the knee against 45° for 20–45 ticks (`turn-pin` ticks 186–232). `pack-interrupted-kick-wrist` Striker against Striker is 18° over for ten ticks. None of this has been run in Unreal or on the Linux replays.

Measured but not held yet, as a share of poses: ankle roll 4.6%, ankle bend 3.0%, toe turn 1.3%, shoulder girdle 1.1 to 1.3%, shoulder rotation 1.0% (100° over in the turn pin, 46° in the shoulder toss), spine side bend 0.9%, arm behind the body 0.8% and arm across 0.6%. Elbows and knees never over-bend. The measurements, tools and the unapplied solvers for these joints are in `~/Work/Combate archive/Playtest-20261220/Evidence/JointLimits1220`.

## Throw recovery and clinch knee · December 18, 2026

Use the [throw checks](dist/Review/Daylight/Throw%20checks/README.md) or the Desktop folder **Combate Throw Replays**. For the late turn, start at 72 cm with the Striker facing the Grappler, press back and grab on tick 1, then have the other fighter grab on 25. Check the plant and direction of the step through ticks 31–47. For the re-clinch use two Strikers at 72 cm, grab on 1, low on 23 and the opponent’s grab on 25. Watch both shins on ticks 31–42. The [36-situation pack](combat/packs/throw_recovery.json) also covers moving grips, misses, blocks, the inside trip, sweeps, shoulder throws and full turns.

The turn now uses the rear plant and releases over the shorter arc. An interrupted knee retracts and the free foot comes down during the sweep. The falling fighter’s feet track the pelvis through the turn. The trip brings the rear foot forward before it folds underneath. Across the same 288 takes and 25,856 fitted poses per version, leg-to-leg crossing ticks (own or opponent) fell from 2,570 to zero, snaps from 44 to zero and floor alerts from six to zero. The largest one-tick displacement of a shared sole vertex in 24 turn escapes fell from 285.01 to 6.91 mm. These are fitted contact estimates. The updated set still has 10,420 ticks with some non-fold intersection between fighters, including arms, clothing and torso. See [breakdown](dist/Review/Daylight/Throw%20checks/Totals.csv).

The 72 cm clinch knee now scores 38.5 for Grappler and 35.9 for Striker, who hits one tick later. Geometry changed the site and force. The measured cards, 48 local Studio replays and both knee stills are in the review. The web guide check fails on missing media. It also has 46 stale recordings.

On Mac build mac-6n6_twx1, 64 fresh simulations covered 5,328 poses. No leg crossings, snap, bend or mat warnings. Fitted knee and ankle centers agreed with the Linux takes to 0.001 mm at CSV precision. The largest hand difference was 105.13 mm on tick 24 of the P2 mirror Grappler turn break at 72 cm. It fell below 1 mm by tick 28. Inspect the hand entering the grip. Eight real-time drills and eight Studio resimulations averaged 59.87–60.02 fps offscreen at 960 × 540 with a 60 fps cap. No physical pad was connected.

## Side control and fitted arms · December 18, 2026

Run `./combate play --drill turn-pin --fighter striker --slot 2 --orbit 76 --tilt 15 --lift -.31 --range 1.12 --loop`. Swap the fighter and slot or add `--mirror`. The top fighter now reaches across the ribs. The bottom player frames at shoulder and hip, draws in both feet, then bridges or turns. Support releases as the escape begins.

In the two standard sweep-to-pin takes, compare ticks 68 through 99. The previous installed version crossed the fighters’ leg meshes on all 64 held ticks. This version had none. An intermediate study raised one sole 440 mm. Both soles now rest at 0.30 mm with no measured contact displacement in the hold. In 16 comparison takes, the largest elbow discrepancy between the requested joint and the fitted body fell from 83.18 to 4.64 mm. The closer wrap increased non-fold crossing reports from 7,373 to 8,880 in 2,297 frames. Inspect the arms, torso and sleeves during entry and release. Span alone cannot tell how deeply they intersect.

Use `./combate inspect --rig --fabric CAPTURE.cmb` to separate errors in the requested joint targets from garment distortion. The local review in `dist/Review/Daylight` includes the release notes, paired views, measured joints, garment samples, a scenario pack and 48 new Studio replays. The web guide footage predates these changes. Both Desktop launchers opened the installed version. A separate offscreen export failed at engine startup and passed on retry. No physical pad was present.

## Combined Mac game · December 18, 2026

Both Desktop game shortcuts opened the same installed executable through macOS. The title showed solo controls. The native session test exercised both keyboard layouts, all four lineups, the title, pause, training, attacks and rival recording. Six real-time injury drills reached their expected endings on the final package. The 10,072 simulation rows across five drills matched before and after the push kick update. Those drills exercise injury behavior, not the push kick.

One launch failed in Unreal’s memory tracker before gameplay. The same study passed on retry. The launcher retries once on a segmentation fault during the first two seconds. This mitigates an unresolved startup crash. No physical controller was connected.

## Continued fighting and gray health · December 18, 2026

A defender used to reach maximum hand injury and lose the grab after two or three guarded body kicks. Injury now accumulates more slowly. Maximum arm damage no longer drops the hand, bypasses the guard or prevents a grip. Punches start up to two ticks later, kicks up to four. The injury multiplier on power bottoms out at 55% before stamina. Injuries still affect the gait, guard resistance and timeout score. There is no automatic limb stoppage. The game models impairment without diagnosing a specific fracture.

**Reproduce.** Run `python3 unreal/launch.py --drill guard-reply --loop` and reverse with `--fighter striker --slot 2`. After three blocks the Striker had 41.9 hand damage and grabbed on tick 223. The Grappler had 49.2 and grabbed on 221. Both previously reached 100 and failed to grab. In a separate simulation with shoulders, elbows, wrists, hands, fingers and knees set to maximum, both fighters in both slots landed jabs, crosses and kicks, blocked high and low and clinched at 0.72 m.

**Recovery.** In `recover`, jab at 1.05 m and have the defender back out on ticks 38–100. After 120 simulation ticks without contact, standing out of range restores six health per second from the gray portion. In the dojo build the Grappler went from 160 to 127.80 to 137.46. The Striker went from 160 to 135.25 to 142.68. Both kept their injuries. Tested the 24-point cap, contact reset, range, attack, knockout, timeout, training rewind and reset.

**Support.** In `knee-limp`, start at 1.35 m and kick on 1, 65, 129 and 193. Both defenders kept all 160 health, with 82.8–83.3 lead-leg injury. Retreat on 238–300, advance on 312–378, circle on 379–406 and guard on 407–436. During retreat, complete single-support intervals lasted 16 ticks on the sound leg and 8–9 on the hurt leg. Across both slots in motion the lower fitted sole stayed within 0.47 mm of the floor. Fitted stance width stayed above 175 mm. Peak planted travel through guard was 1.03 mm or less. These are surface measurements, not a measurement of forces.

**Playback.** Completed 12 offscreen, game-speed runs in the packaged Mac app across both physiques, both slots and three angles. Checked the recovery bar and consecutive guard-to-grab frames from the package. The editor fitted 16,416 fighter poses in 13 drills including a miss, interruption, turn and get-up. In 226 repeat-strike setups with contact, 32 previously reached maximum hand damage by contact three. Zero did after tuning. Twenty setups still reached maximum torso damage within three hard, unguarded hits.

**Limits.** The combined dojo package uses its fitted jab contact and newer menu. The movement checkout has different jab contact and an injury inspector. The shared combat comparison still reports 406 field differences against the older 100-health reference, which remains untouched. Regenerated the combined build’s frame data. The local guide marks its older footage. The clip check still flags 44 recordings. No physical pad was connected.

## MetaHuman takedowns · December 16, 2026

This entry supersedes earlier grab ranges, pin outcomes and landing timings. See [controls](README.md#close-range-play), [frame data](frame-data/index.html) and the [rig review](workshop/RIG_REVIEW.md). Earlier entries record the movement and assets tested at the time.

**Reproduce.** In training select Move Study with `7`, then use `R` for an inside trip, `A + R` for a turn throw or `D + R` for a clinch. For an exact starting gap, launch the packaged executable with `-FightStudy=10 -FightGap=0.8`. Repeat with `-FightSwap`, `-FightGuard` or `-FightOrbit=32`. To test the other player slot, leave study and mirror the inputs in training.

**Grip.** The old position cutoff could miss an idle opponent at 0.80 m. Entry now checks a grounded foot against the moving target, bend in both arms, contact from at least two lead fingers and proximity of the other hand. It carries incoming movement into the grip. These checks use articulated capsules and a four-tick prediction. They estimate reach and support. They do not measure friction or grip force.

Maximum starting gaps in a 1 cm sweep from rest against idle follow. An individual gap can still miss, particularly with the Striker's turn throw.

| Entry | Grappler, before → after | Striker, before → after |
| --- | --- | --- |
| Clinch | 75 → 96 cm | 82 → 102 cm |
| Inside trip | 75 → 93 cm | 81 → 99 cm |
| Turn throw | 74 → 90 cm | 80 → 97 cm |

At 0.80 m all three caught idle and standing guard on both fighters and sides. Duck, low guard and immediate retreat evaded all three. Over 60 captured grips, averaging the engaged contact points reduced mean marker distance from 9.00 to 1.94 mm on the attacker and 24.12 to 19.90 mm on the defender. The largest remaining defender error was 50.45 mm. These are unsigned distances to skinned triangles. The second hand was still about 38 mm away at some catches. Do not infer penetration depth from those numbers.

**Turn and landing.** The arm now carries its elbow plane through the turn, blends release rotation along the short arc and lets a floor-constrained elbow move the wrist. Over 2,085 paired catches, peak one-tick elbow plane changes fell from 166.69° to 37.70° on the thrower and 101.59° to 28.24° on the receiver. Peak receiver elbow travel fell from 294.12 to 160.78 mm. Grip ticks matched. Landing and first action changed in 1,022 and 1,404 cases respectively. Peak elbow flexion was 149.50° and 152.54° respectively. Revisit the receiver's initial guard.

**Ground exchange.** Throws use 55% of the previous landing load. A landing that takes the last health point ends the round. New landing trauma stops at 99 per region. Holding Guard in the air tucks the head and changes arm placement. A full brace reduces health and trauma loss by 45%. Rise pauses during the pin. The defender can escape early or turn out with a hip bridge. The top player can match one bridge with Guard and enough stamina. Release transfers control back through a rise or roll. Entry and release remain constrained pose trajectories. A pin cannot score a win. The ordinary round clock runs throughout and uses remaining health at timeout.

At 0.80 m, the Grappler's turn grips at tick 15 and lands at 53. The earliest pin starts at 59 and settles at 80. Hold Guard and a matching direction on top, bridge with Throw plus that direction at pin age 31, then bridge the other way at age 68. The second bridge escapes at tick 144. Across both builds and mirrors, 224 scripted cases covered 144 pins, 32 stopped bridges, 16 simultaneous rolls, low health, regional damage, stance changes and repeat stepping. All 169,360 checks passed. A separate 60-run Move Study test exercised held and sub-frame presses. Versus checks covered 24 timeouts under a pin and 16 releases followed by fresh attacks from both players.

**Playback and remaining limits.** The Unreal editor recorded 21,176 consecutive pose samples in 204 trials across both builds and slots. In the 0.80 m turn with a matched bridge the worst sampled garment depth below the mat fell from about 75 mm to 4 mm. Braced landings, rolls and pressure examples stayed within 5 mm. The turn against a kick reached 6.3 mm. Sleeves can intersect. A separate cross knockout still put the gi about 48 mm below the mat, and an interrupted body kick at 1.22 m still moved the knee about 366 mm in one tick.

Ran game-speed scripted editor playbacks for ground exchanges, clean and guarded grabs, misses, interruptions, clinch choices and hooks. Reviewed selected normal and alternate views. The editor dropped render frames under load. Separate fixed-step screenshots and mesh samples allowed inspection between rendered poses. Offscreen Mac Development package checks included an inside trip, guarded clinch and swapped turn throw. At 1920 × 1080 with a 60 fps cap and sound off, the final swapped turn study averaged 59.90 fps over 660 frames after warm-up. The 95th percentile was 17.38 ms and the slowest frame took 27.16 ms. No physical pad, phone, Windows or in-person play test.

## Close-range systems · December 12, 2026

The new push kick and short knee use separate shoe and knee contacts. Checked each at its study gap on both builds after 360 different idle delays, unguarded and guarded (2,880 cases). No whiffs against idle or damage through standing guard. Swept 0.61–1.75 m in 1 cm steps, five stationary/moving standing guards, both moves and builds (2,300 cases): blocks or misses only. No neck stretch detected in those study contacts. Recheck interruptions and diagonal approaches separately.

Played 24 scripted sequences through the offscreen Metal renderer at 60 Hz (2,558 frames), including clinch knee, clinch trip, pin, pin escape, roll and normal recovery. Inspected individual rendered poses. Browser smoke test reached push kick in Move Study. The native window did not advance on the unattended display. Physical pads and in-person game feel remain unchecked.

The rear wrist previously flipped up to 178 degrees per tick. After stabilizing floor orientation, the worst observed angle was under 36 degrees across both throws and builds, neutral or rolling either way about 15 ticks after landing. Inspect the rear hand's contact and the rear knee crossing under the arm during the rise. Pin release still retraces the entry and close-range hands, clothing and feet can intersect. Recheck at ring edges.

## Body kick · December 16, 2026, 3:59 a.m. EST

When a close body kick catches a push kick with the knee above the elbow, the receiver lifts the rear arm as the shin comes back. The response uses the shin direction at impact and the space between knee and elbow. It is an approximation. On 01, both mirrors, 1.05 m, idle 58, Right + Near 16 vs Left + Far + Kick +2, the exposed rear arm no longer crosses the kicking trousers at 34–37. Counter 25, replant 55, fresh jab 58. At 1.03 m, idle 59, Right + Near 16 vs Left + Kick +2, the elbow clears at 35–37 too. Shoe and shirt still clip earlier. At 1.17 m, idle 12, Right 9 vs Left + Kick +7, the contact marker remains 61 mm from the closest sampled defender vertex at 23.

16,048 native pairs and 1,417 Wasm pairs matched gameplay, timing, freeze, damage, impact and all joint positions outside the rear elbow and wrist by hash within each platform. In 148 changed native trials, replant and fresh jab ticks matched. Support ball drift below 0.001 mm at 16–42. The arm moves faster. Peak elbow travel rose from 69 to 102 mm/tick and wrist travel from 57 to 92. Over 6,512 quarter ticks the elbow peaked at 31 mm and arm length error stayed below 0.001 mm.

1,628 CPU-skinned frames. Exposed rear arm crossing opposing trousers 560 → 498, own trousers 804 → 742. No new whole-frame crossings in the sampled parts. In 726 intermediate samples, opposing trousers 248 → 171 with one new crossing. Rechecked 01 P2, 1.06 m, idle 26, Right 18 vs Left + Far + Kick +3 before mirroring. Overlap lasted one extra quarter tick into 38. Sampled triangles only.

114 paired offscreen Metal runs at 60 Hz with both rigs and sides. Compared 6,316 saved frame pairs, 336 different at 33–44. Inspected selected match, reverse, overhead and oblique views through recovery, including walk-ins, close to long range, guards, duck, misses, interruptions and edges. Two late frames before and 24 after. Affected runs met deadlines with identical pixels on retry. Gavagan & Sayers figs. 3 and 5 for kick phases only. Mac, web and compact Wasm built. No live window, controller or browser playback.

## Push kick · December 18, 2026

The local package blends the rear knee direction during lift and return. The thigh and calf rotate with the knee hinge during the kick and interruption. Run `./Play.command -FightStudy=7 -FightGap=1.32 -FightOrbit=-20`. Repeat with `-FightGuard`, then with a 2.10 m gap. Use `-FightSwap -FightOrbit=25` for the Striker.

Both fighters completed the hit, standing guard and miss studies at game speed offscreen. Checked consecutive fixed-step images through extension, contact and return. The knee folded back without an obvious thigh twist. The miss extended farther than the close hit. The study camera crops the support foot. These checks do not cover every interruption or both attack slots. The earlier support measurements below predate the hinge change.

**December 16 support tests**

After hitstop, unwind the held support shoe around its forefoot over three ticks when the heel has room. Both mirrors, 02 at 1.02 m, idle 40, Right 1 vs Left + Low +5. At 28 the first quarter-tick ankle jump fell from 52.8 to 1.0 mm. Peak shoe vertex travel over the next six ticks fell from 75.9 to 36.9 mm/tick. Counter 20, replant 43, fresh jab 53. On 01 at 0.88 m, idle 53, Right + Near 10 vs Left + Low +3, peak support knee step fell from 51.3 to 24.0 mm. Hit 23, plant 46, jab 50.

12,040 native and 1,720 Wasm pairs matched gameplay, freeze, damage and impact hashes within each platform. All 266 changed native trials retained fresh guard and jab timing and jab outcomes. During those first six ticks, peak ankle step fell from 53.0 to 25.7 mm. Across 6,384 quarter ticks, horizontal drift at the forefoot anchor and shin length error stayed below 0.001 mm. In 1,596 displayed samples, support sole height reached 1.06 mm. Recheck 01 at 1.12 m, idle 46, Right + Far 8 vs Left + Near + Low +3. Peak knee step rose from 15.8 mm at 27 to 19.3 mm at 28.

No new sampled shoe or trouser crossings across 3,284 displayed and 6,384 quarter-tick pairs. Rejected a longer turn and unrestricted pivots after new crossings. Rear shoe still clips own trousers on 02 at 29–31 in the 1.02 m case. Against Duck at 1.06 m on 01, the impact marker was 137 mm from the nearest sampled shoe vertex at 17. Heel clearance is a segment approximation.

136 paired offscreen Metal runs at 60 Hz with Kai texture. Of 9,392 frame pairs, 96 differed, all at 26–32. Inspected selected match, reverse, overhead, oblique and low views through recovery on both builds and sides, including walk-ins, close to long, guards, duck, misses, interruptions and edges. Three late frames before, six after. All five retries matched pixels and met deadlines. Project curves and Gavagan & Sayers figs. 3 and 5 for phase order only. Local Mac, web and compact Wasm builds passed. No live window, controller or browser playback.

## Short knee · December 16, 2026, 12:03 p.m. EST

Against a starting body kick or inside trip, also allow the early plant when the lead foot has less than 55 mm of horizontal travel left. The old whole-step limit missed nearly finished shuffles. Back + Low at 0, both mirrors. On 01 at 1.05 m, idle 55, Left + Near 2 vs Far −12 until Kick +2, peak knee travel fell 392 → 184 mm/tick, root 109 → 59. Miss 14, replant 40, fresh jab 58. On 02 at 1.04 m, idle 9, Right 2 vs Near −11 until Kick +2, knee 287 → 168, counter 13, replant 39, jab 41.

38,134 native pairs and 3,334 Wasm pairs matched gameplay, freeze, damage, impact and joint positions from tick 10 by hash within each platform. Across 1,553 changed sweep trials, displayed knee peaks above 210 mm fell 1,379 → 0. Support ankle peak rose 23.1 → 34.8 mm/tick. Fresh guard, jab and replant checks matched, including 35 finishes without another input. In 55,908 quarter ticks, peak knee travel fell 130 → 65 mm. Post-change horizontal forefoot drift while grounded and leg length error stayed below 0.001 mm.

13,977 displayed mesh pairs at 2–10. Rear shoe crossing support trousers 102 → 22, striking trousers crossing opposing trousers 34 → 10. No new sampled crossings there or at quarter ticks. Still snaps on 01 with the 1.04 m inputs above, 300 mm at 7 with 80 mm of step left at 2. At 0.73 m vs Duck + Right from −9, exposed arm still crosses 01’s trousers at 10–18. No exposed arm crossing in the 0.76 m low-guard sample. Sampled triangles only.

168 paired offscreen Metal runs at 60 Hz with Kai texture. Of 10,416 saved frame pairs, 330 differed at 2–9 only. Inspected selected match, reverse, overhead, oblique and low views through recovery on both rigs and sides, including walk-ins, close to long range, guards, duck, misses, interruptions and edges. Nine late frames after, none before. Both retries met deadlines with identical pixels. Project curves and Gavagan & Sayers figs. 3 and 5 for phase order only. Isolated Mac, web and compact Wasm built. No live window, controller or browser playback.

Next review clinch. Recheck the +X edge 1.10 m break below, particularly the rear trousers at 7–11 and the entry ankle.

## Clinch · December 15, 2026, 6:27 p.m. EST

Allow up to 25 mm more lateral adjustment before planting against a kick pivot. When the lead plant crowds the raised leg, guide the outward shin and knee together for six ticks. 01, both mirrors, +X edge before mirroring, 1.10 m, idle 6, Right 11 then Right + Throw 0 vs Kick −11, break 13. Shoes crossed at 7–17, now clear through 32. Rear trousers clear at 12 instead of 18, still cross at 7–11. Plant 4, grab 10, fresh jab 28, rear replant 30. Peak entry ankle step 92.8 → 97.6 mm. The 1.13 m, idle 12, Right 12 vs Kick −9 case still clears shoes through 32.

34,044 native and 3,239 Wasm pairs matched timing, damage, freeze, impact and upper-body hashes within each platform. 290 changed native traces, all 01 initiating. Lead ball drift <0.01 mm/tick while held. Fresh jab probes matched in 1,022 pairs. Across 36,792 CPU-skinned frames at −3 to 32, opposing shoe crossings 7,776 → 7,374 and trouser crossings 16,672 → 16,374. No new sampled crossings. Rejected toe rotation after new sweep overlaps and an unrestricted outward arc after new break overlaps.

224 paired offscreen Metal runs at 60 Hz with Kai texture. Compared 22,400 frame pairs and inspected selected match, reverse, oblique and overhead frames through recovery on both builds and sides, including walk-ins, guards, duck, close to long, misses, interrupts and edges. One late frame before and 28 after, none on retries. Project pivot and hold curves plus IJF O-uchi-gari stance description only. Isolated Mac, web and compact Wasm rebuilt. No live window, controller or browser playback.

## Inside trip · December 15, 2026, 6:40 p.m. EST

After a cross interrupts the reach, ease the rear wrist back once three ticks have passed and the fist clears the punching arm. Preserve forearm length. At 1.05 m, idle 37, Right 2 then Throw 0 vs Left 6 then Cross −2, both mirrors, 02 fist travel at 26 fell 359 → 277 mm. Peak 280 mm at 25. Peak wrist turn 54° → 43°/tick, rear ball drift <0.001 mm through six ticks after freeze. Counter 15, fresh jab 53. On 01 peak travel fell 270 → 233 mm, hit 17, jab 49.

15,752 native pairs through 160, another 3,888 through 105, and 1,630 distinct Wasm pairs. Gameplay, damage, freeze, impact and joints outside the interrupted rear arm matched by hash within each platform. Fresh jab ticks matched. Across 2,862 changed native trials, peaks over 300 mm fell 674 → 0. The 1.41 m 02 case (idle 43, Right 1 vs Left 15 then Cross −1) still moves 101 mm in one quarter tick and 286 mm in a tick.

No new rear hand or arm crossings in 23,640 full and 34,344 quarter-tick CPU-skinned samples. Rejected slowing the wrist without clearance after 87 new hand–arm crossings between displayed frames. Sampled triangles only. At 0.61 m, idle 14, 02 rear hand to opposing shirt/arm vertices still 36 mm at 17, crossing at 19. At the +X edge on 01, 1.34 m, idle 39, Right + Near 22 vs Kick −10, clinch then Throw 16, lead ankle still moves 192 mm at 30. On 01 at 1.01 m, idle 28, Right 2 vs Left + Near 3 then Left + Kick +1, fist still jumps 304 mm.

106 paired offscreen Metal runs at 60 Hz with Kai texture. Compared 11,768 frame pairs. Only 75 differed, all at 21–32. Inspected selected match, reverse, overhead and oblique frames through recovery on both rigs and sides, including walk-ins, close to long range, guards, duck, misses, breaks, interrupts and edges. Zero late frames before, six after, none on retries with identical pixels. IJF O-uchi-gari at 12/15/17 s for grip and support only. Local Mac, web and compact Wasm builds passed. No live window, pad or browser playback.

Next review turn throw. Revisit 01 at the +X edge, 1.02 m, idle 28, Right + Near 11 vs Left + Kick −16, Throw 23. Check the shoe crossing at 28 and the knee at 34 in the 0.95 m case below.

## Turn throw · December 15, 2026, 5:31 a.m. EST

Sweep a raised, crossed shoe around the hip during the first six ticks of the catch when the leg has room to fold. 02 at the +X edge, 1.09 m, idle 12, Right + Far 17, Left + Throw 0 vs Left + Kick −11, both mirrors. Shoe clears trousers at 17 instead of 22, shirt at 18 instead of 21. Rear knee peak 178 → 175 mm/tick. Grab 16, release 38, landing 53, fresh jabs 55/142. Own trousers still clip at 22.

30,864 native pairs, 8,500 grabs. Timing, results, damage, freeze, impact and joints outside the receiver’s rear leg matched by hash. In 188 changed traces including 40 breaks, first fresh jab ticks matched. Thrower ankle drift below 0.001 mm/tick at hold ages 16–21. Largest peak ankle increase 3.74 mm/tick. 1,001 Wasm pairs matched within Wasm. Grab, break and release ticks agreed across platforms despite some raw hash differences.

5,940 CPU-skinned frames, ticks 11–40. Shoe crossing opposing trousers 496 → 364, shirt 868 → 734, own trousers 726 → 708. No new crossing frames in sampled surfaces. Some existing crossings grew. Recheck 01 at +X edge, 1.02 m, idle 28, Right + Near 11 vs Left + Kick −16, Throw 23. At 28, opposing trouser crossings rose from 10 to 30 triangles. The 0.75 m replay still has five at 16.

At +4.24 m Z, 01 at 0.95 m, idle 3, Right + Near 12 vs Left + Kick −13, break 15, the unchanged rear knee still jumps 210 mm at 34. Rejected a wider sweep that added knee jumps over 200 mm.

137 paired offscreen Metal runs at 60 Hz with Kai texture, including repeats. Compared 26,796 frame pairs and inspected selected match, reverse, oblique and overhead frames on both rigs and sides through recovery. Walk-ins, edges, close to long range, guards, duck, misses, counters and breaks included. Six late frames before and 13 after under load, none on retries. IJF O-goshi at 12/14/16/18 s for support and lift only. Mac, web and compact Wasm built locally. No live window, pad or browser playback.

## Pin · December 15, 2026, 10:09 p.m. EST

Keep the stepping elbow open over the knee when the defender’s feet angle toward the support side. 01, both mirrors, +4.05 m Z before mirroring, 0.77 m, idle 24, Right + Far 15 vs Guard, forward clinch 0, Cross 23, pin 115, escape 151. Arm through own trousers 12 frames → one at 130. Release 172, fresh jabs 185/268. At −4.05 m Z, 0.66 m, idle 13, Right 12, pin 99, escape 135, 12 → zero. Rechecked the previous 02 step at 0.76 m, +4.05 m Z, idle 16, Right + Near 17, turn 0, pin 70, escape 106. Shoe crossings 27 → zero on both sides before this edit, still clear afterward.

7,832 CPU-skinned samples, early and late escapes. Arm through own trousers 1,779 → 168. One new frame at 78, cleared 77 and 103 on 01 P2, −4.05 m Z before mirroring, 0.86 m, idle 27, Right + Near 14 vs Guard, turn 0, pin 62. Opposing arm crossings unchanged at 118. Across 2,062 quarter ticks, own trouser crossings 744 → 114, two new. Sampled triangles only. Rejected a higher elbow after new hand collisions. On 02, 0.72 m, turn 0, pin 81, escape 117, arm still clips at 95–97 and 122. Palms can float and release still reverses entry.

16,000 native and 1,600 Wasm pairs matched gameplay, damage, freeze and impact hashes within each platform. Fresh jab ticks matched across 281 native releases. Wrist positions, lower body and defender matched in 1,270 focused pairs. Wrist orientation changed <0.1°. Peak forearm turn 31.9° → 34.1°/tick. Peak elbow step unchanged at 149.8 mm/tick and 56.4 mm across 1,389,060 pin slices. Held ankle drift <0.001 mm/tick.

163 paired offscreen Metal runs at 60 Hz with Lex and Rook. Compared 11,958 saved frame pairs. Inspected selected match, reverse, overhead and oblique views on both rigs and sides through recovery, including walk-ins, close to long range, guards, duck, misses, interrupts, edges, escapes and wins. 2,800 late frames before under load and two after, none on isolated retries. IJF O-goshi and Tate-shiho-gatame for support only. Local Mac, web and compact Wasm builds passed. No live window, controller or browser playback.

## Lateral recovery roll · December 15, 2026, 10:43 p.m. EST

Let the torso trail the hips when the ring edge cuts a foot-sweep roll short. 01 throwing, both mirrors, forward clinch 0, Jab 23, Near 52. At +4.50 m Z before mirroring, 0.72 m, head through standing legs at 55–62 → clear. Peak head step 165 → 94 mm, lead knee still 150 mm, standing planted ankle drift <0.001 mm/tick. At +4.52 m Z, 0.90 m, forward 6, clear at 54–62 but shoe still clips shirt at 54, 56–57. Both land 51, guard 162, jab 169. Rejected delaying hips after new shoe crossings.

25,049 CPU-skinned frames across 677 changed traces. Head against opposing legs or shoes 3,577 → 1,433, none new. All 1,077 sampled crossings on Near 52 cleared. Near 55 still clips at 55–62 at +4.36 m Z, 0.72 m. Far 52 at +4.22 m Z still clips at 73–83. Arm against opposing legs 12,398 → 11,673, 99 new frames. Replayed +4.28 m Z, 1 m, forward 10, Near 53 at 73 and 80. Sampled triangles only. Across 2,808 quarter ticks, head crossings 732 → 240. Peak elbow step 112.6 → 134.0 mm at 58 on +4.24 m Z, 0.61 m, Near 53.

5,400 native and 698 Wasm pairs matched gameplay, freeze, damage, trauma and position hashes within each platform. Event ticks agreed across 634 shared cases despite eight hash differences. Fresh guard and jab matched in 381 recoveries. In 39,780 roll slices peak head step fell 45.3 → 35.5 mm, lead elbow rose 51.8 → 55.7 mm.

76 paired 60 Hz offscreen Metal runs with Lex and Rook, 14,762 frame pairs compared. Inspected selected match, overhead, oblique and reverse frames through recovery on both rigs and sides. Walk-ins, close to long, guard, duck, misses, interruptions and pin escapes included. Only 01 can initiate the sweep. 26 late frames per version under load, none on retries with matching pixels. IJF O-goshi 16/20 s for landing only. Isolated Mac, web and compact Wasm built. No live window, pad or browser playback.

## Get-up · December 16, 2026, 12:17 a.m. EST

After a turn throw, shorten the rear foot sweep as the hips turn and arc the shoe outward as the palm takes weight. At −4.30 m Z, 0.96 m, 02 P2 throwing, forward 9 vs Guard, turn 0, Far 73 and its mirror, ankle travel at 116 fell 101.5 → 77.5 mm. Peak now 86.5 at 115, still sliding. Heel clearance 1 → 23 mm at 118. Palm gap 1.15 mm at 122. Landing, first guard and jab still 53/164/171 on 02 and 52/163/170 on 01. Rejected earlier lift after a 13 mm gap under the body.

10,029 native and 1,353 Wasm pairs matched gameplay, damage, freeze, trauma and position hashes within each platform. Recorded event ticks agreed across platforms despite 12 hash differences. Among 364 changed native traces, peaks over 90 mm fell 145 → 8. Fresh guard and jab matched throughout. Replayed 02 P1 at +4.30 m Z, 0.77 m, forward 2 vs Guard, pin 63, Near escape 65. Peak rear knee step rose 50.8 at 127 → 58.1 mm at 126.

10,152 CPU-skinned frames. Rear leg against shirt 5,268 → 4,658, rear arm 347, other leg 208, opposing lower legs zero. No new sampled crossings. At 0.94 m, 01 P1, −4.30 m Z, forward 13 vs Guard, Far 53, shirt still clips 116–130. Across 62,812 quarter ticks peak ankle travel 26.1 → 23.9 mm, planted wrist drift <0.001 mm. In 1,800 skinned slices the floor gap peaked at 1.49 mm. Triangle subsets only.

64 paired 60 Hz offscreen Metal replays with Lex and Rook, 10,772 frame pairs. Inspected selected match, reverse, overhead and oblique frames through recovery on both builds and sides. Walk-ins, close to long, guards, duck, misses, counters and pin escapes included. Two late frames before and 18 after under load. All six retries met deadlines with matching pixels. IJF O-goshi 12/16/20 s for throw and landing only. Isolated Mac, web and compact Wasm builds passed. No live window, pad or browser playback.

Next review low kick. Recheck 02 at 1.57 m, idle 0, neutral at 17 and the 1.39 m leg check below.

## Low kick · December 15, 2026, 9:17 a.m. EST

Raise and draw back the lead shoulder as the incoming knee approaches a leg check. 02 at +4.18 m Z before mirroring, 1.39 m, idle 3, Right 10 vs Left + Far + Duck + Guard +1. Both sides now clear the sleeve at 15–20. Peak lead elbow step 82.4 → 75.4 mm. Block 16, replant 41, fresh jab 44. Support ball drift <0.01 mm/tick at 8–28. Shoe still intersects the opposite trouser leg at 15–20. At 0.92 m, 02 idle 8 vs Low −3, counter 11, trousers still cross at 20–21.

28,736 CPU-skinned samples at 10–25. Kicking trousers crossing arms or sleeves 8,377 → 8,186, torso shirt 7,650 → 7,582. No new frames in either category. In 9,820 samples the checking forearm or hand still crossed its own shirt 351 times and head or hair 327 times. Sampled triangles only. Recheck the 138 mm impact-to-leg vertex gap at 1.57 m on 02, idle 0 vs neutral at 17. At −4.18 m Z, 01 P1 at 1.29 m, idle 18, Right + Near 17 vs Near + Duck + Guard 0, peak lead shoulder step rose 22 → 29 mm.

20,048 native pairs and 1,286 Wasm pairs. Event ticks, outcomes, sites and freeze matched within each build. Native replant and fresh jab ticks matched. 30 native and 31 Wasm follow-up jabs differed, damage by <0.000008 HP and impact coordinates by <0.08 mm. Rejected a torso change that moved counter damage.

122 paired offscreen Metal runs at 60 Hz with Kai texture, 9,104 frame pairs compared. Inspected selected match, reverse, oblique and overhead frames on both physiques and sides through recovery. Close to long, walk-ins, edges, guards, duck, whiffs and interrupts included. Five late frames before, none after. Both retries matched pixels and deadlines. Gavagan & Sayers figs. 3 and 5 for phase order only. Isolated Mac, web and compact Wasm builds passed. No live window, controller or browser playback.

## Jab · December 17, 2026

At 1.46 m, hold Forward + Near on ticks 1–8, tap Jab on 9, then request Back + Far on 33–45. Mirror for P2. The [lab notes](combat/README.md#fitted-jab-under-review) describe the original gap, rejected head-only experiment and fitted contact sweep. No input or active window changed. The earlier crowded blocked 1–2–1 at 0.73 m retains its reference summary. Recheck sleeve crossings and elbow flexion on that string.

**Contact.** In both slots the Striker's angled jab still hits on 20. Minimum CPU-skinned hand-to-face separation fell from 40.99 to 0.73 mm. The Grappler's 64.79 mm false hit became a miss. Stepping straight in still lands on 18 and 20 respectively for the Grappler and Striker, with 0.43 and 0.23 mm gaps. Face marker offsets fell from 44.08 and 56.77 to 0.11 and 0.38 mm. Standing still and retreat miss, guard blocks without damage. Jab on 5 still interrupts both entries. The Grappler counter moved from tick 14 to 15 and damage fell from 40.50 to 18.27. The Striker counter stays on 16. Both counter surfaces intersect slightly. Moving the attacking mesh along the wrist-to-head axis by 0.762 and 0.234 mm respectively separated them. This estimates clearance along one direction only.

**Control and limits.** First standalone jab on the angled entry is now 33 for the Grappler and 39 for the Striker. From those ticks, 13 ticks of neutral, back, sideways and diagonal input gave distinct exits in both slots. In 6,784 native trials from 0.62–1.66 m, both mirrors agreed on outcome and timing. All 2,544 guarded cases blocked or missed. Retreat and duck each avoided all 848. Against idle, 66 hits became misses. Of 764 previous counters, 14 became ordinary hits and four became misses. At 1.58 m a straight entry still gets countered on 16, with a hand crossing at the nose during windup.

**Motion.** Peak one-tick elbow travel on the angled jab rose from 119.91 to 139.81 mm and 71.55 to 95.15 mm. The Grappler's earlier exit after a miss raises peak rear knee travel from 69.43 to 104.87 mm on tick 46. Planted lead ball drift stayed below 0.01 mm in these two drills. The hook interruption now peaks at 23.19° and 13.22° of lead foot rotation. First fresh jab after the interrupted Grappler hook is one tick later. The hook still needs its own pass.

A jab interruption exposed a larger body kick snap after the contact change. Reusing the low kick's forefoot pivot and preserving rear foot clearance during recovery brought peak knee travel from the original 375.36 and 203.76 mm to 104.23 and 64.65 mm. Fresh jabs stayed on 38 and 36. With the new jab held constant, 1,218 paired interruptions kept the same interruption and fresh jab ticks. Peak lower sole clearance fell from 62.13 to 3.01 mm. Worst knee travel fell from 474.81 to 180.84 mm, though 588 individual peaks rose by more than 0.1 mm. This is a constrained return. It still needs a velocity and load study.

**Fitted elbow.** Against the first fitted sweep, easing into full reach reduced the Grappler’s largest elbow step on the angled miss from 66.60 to 48.47 mm at tick 18, slice 3 of 4. The Striker’s hit stayed at 33.28 mm. The Grappler’s counter on input 5 fell from 79.50 to 41.65 mm. A Striker jab on 2 against the angled Grappler still counters on 13, with peak elbow travel down from 94.45 to 54.37 mm. A single straight sweep lost that counter. Both slots agreed. Fitted arm lengths held to 0.01 mm in these traces. These are 240 Hz joint samples, separate from the 60 Hz simulation peaks above.

**Cost.** In 11,760 paired native runs (0.62–1.66 m, 1 cm steps, both entries, physiques and slots against idle, guard, retreat, crouch or jab on 1–10), outcomes including trades matched the first fitted sweep. Eight idle hits and defender returns moved one tick later. These were Grappler angles at 1.38 and 1.39 m, Grappler step at 1.48 and Striker step at 1.56. Attacker return matched throughout. Damage changed in 730 trials at three decimals. At 1.66 m against a jab on 10, the Striker’s angled counter moved into a slower slice on tick 20 (estimated speed 8.50 to 5.44 m/s, damage 50.95 to 33.02). Review this before accepting. Across the six lab jabs, base velocity components changed by under 0.001 m/s and held lead ball drift stayed under 0.01 mm. These checks do not measure foot loading or validate impact force.

**Rejected windup response.** At 1.58 m, Grappler forward on 1–8, Jab on 9, Striker Jab on 5. The Striker’s hand stops at contact while the Grappler advances. In both slots the gap was 7.07 mm at tick 15 slice 1. Skin weighted to the nose crossed the fist at slice 2. At tick 16 slice 1, separating the patches along the head-to-wrist axis took 24.84 mm. Moving the wrist back out of overlapping contact spheres after both windups stopped left 0.50 mm of air. It also turned 14 counters into trades. At 1.44 m with Striker Jab on 7, the second strike’s time moved from 0.005965 to 0.004443 of the first live slice, crossing the 0.005 trade tolerance. The Grappler’s hand first crossed shoulder triangles of the Face mesh at tick 17 slice 2. Filtering for skin vertices with a majority of weight under the head joint moved the first sampled facial crossing to slice 4. The original counter required 18.81 mm of directional clearance on the Striker’s punch and 1.00 mm on the Grappler’s. The response left a 0.40 mm gap and required 1.11 mm respectively. This initial response was rejected. The revised test below keeps the trade tolerance unchanged.

**Checks.** The unchanged reference flags 114 event, recovery, resource and motion differences plus eight new meeting-jab trials. The editor measured 72 markers. Offscreen Mac Development gameplay matched native end ticks, frames, event counts and health in 40 trials across both slots and physiques. Some launches failed before playback and succeeded on retry. Reviewed consecutive and selected frames at ±32° through contact, hitstop and recovery. The angled hit closes visibly, the reverse falls short and overlapping jabs still pass through each other. See [meeting jabs](combat/README.md#what-happens-when-strikes-meet). Camera framing can crop the near foot. No exhaustive garment, Windows, controller or in-person check. For the extension pass, all 84 lab runs kept their event and first jab ticks. The 24 packaged Mac jab runs matched native end states. Inspected fixed-step sequences and 28 impact views at ±32°. Some counters obscure the fist behind the guard. Checked linked punches and ground actions for both fighters in the regenerated offline guide. Recheck stills and recapture Jab, 1–1, 1–2, 1–1–2 and 1–2–1 for each fighter before release.

**Windup in the jab-only build.** After both windups stop, let the wrist yield against the advancing face, refit the elbow and exclude that displacement from the next whole-body speed limit. Counting it twice shifted the opponent’s proposed head position by 1.55 mm at tick 17 slice 1 and turned 14 counters into trades. In both slots at 1.44 and 1.58 m, the Striker’s scoring hand now clears the face by 0.395 and 0.500 mm. Before the change it required about 19 and 25 mm of withdrawal along the head-to-wrist axis. These are filtered CPU-skinned triangles, excluding wraps and shader displacement.

Against the elbow build, 11,760 native pairs preserved outcomes, event ticks and first fresh jabs, including 42 trades. All 840 guards blocked and all retreats and ducks missed. Damage changed in 2,056 trials at four decimals, by up to 5.02. At 1.44 m the Striker counters on 18 for 28.40 instead of 30.22. The closest patches separated at 0.0585, 0.0121 and 0.0030 m/s on tick 17 slices 2–4. First slice out of freeze on 23, the Striker’s fitted head advanced 27.10 mm and the other fist needed 24.81 mm of withdrawal to clear it. Shoulder and elbow steps were 41.87 and 32.19 mm. At 1.58 m the counter stays on 16 for 46.20 instead of 48.36. Peak change in base speed vector across those two drills was 0.029 m/s or less. Held lead ball drift stayed below 0.011 mm. Fitted arm length variation stayed under 0.001 mm from ticks 10–35. Neither the delayed damage estimate nor ground reaction is validated.

The jab-only reference check flagged 134 differences including new drills. The editor measured 84 markers. Matched 36 real-time offscreen Mac drill endings and 36 impact stops at ±32° to native simulation. Two starts failed before play and passed on retry. Checked consecutive frames and recovery samples. The nose crossing improves but hands still obscure contact and cross on release. No Windows or physical pad test.

**Local playable integration.** The above numbers precede the movement snapshot. Adding the dojo, selection, outfits and landing support alone preserved all 96 jab-build trial summaries. With the movement snapshot, both slots agreed on events and fresh jab ticks but 364 differences from the published lab reference remain. In jab-angle the Striker finishes tick 8 at 1.38538 m instead of 1.34350 m and misses on 22. The Grappler’s interrupt on 5 now misses on 16. The Striker’s earlier answer on 2 still counters the other entry on 13. Keep these changes under review. The integrated 60 Hz hand probe reports body and clothing crossings on 19–20. These do not prove facial contact. The 80 editor samples measure markers only.

The December 17 integration uses local source snapshots taken around 17:03 EST. It excludes scratch probes and later edits. The Mac Development package matched all 16 native end states for jab-angle, jab-early, footwork-entry and get-up across both slots and fighters. Checked the tick 13 counter from ±32°. One package startup failed before play and passed on retry. Tried both mirrors, movement, a jab, pause and return to selection in the running game. The frame guide checker flagged 44 clips, including the five jab sequences per fighter. The reference and public guide remain unchanged.

**December 17, 17:22 EST snapshot.** Combined the movement checkout’s newer fitted elbow, short jab, throw and ground changes with the updated lighting, hair and expression work. Retained fighter selection, outfit names, backward landing support, the long jab lean and fitted jab sweep. The following controls use forward plus near from 1 through N, Jab on N+1, then back plus far on N+25 through N+37 at 1.46 m. Rotate both players’ inputs for the other slot.

| N | Striker gap before Jab | Nearest lead hand to head skin | Striker result | Grappler instead |
| --- | --- | --- | --- | --- |
| 8 | 1.38538 m | 41.223 mm | Miss 22 | Miss 20, 105.464 mm |
| 11 | 1.34571 m | 9.421 mm | Miss 25 | Miss 23, 76.642 mm |
| 12 | 1.33255 m | 0.543 mm | Hit 26 | Miss 24, 62.849 mm |

The old Striker commitment was 1.34350 m. None of 37 eight-tick forward inputs with zero or one continuous lateral hold reached it. Starting 42 mm closer gave 1.34365 m and still missed on 22. At N=11, lateral travel was 110.0 mm versus the old 112.7 mm but forward speed was 0.852 versus 1.462 m/s. Spacing alone does not restore the hit. At N=12 both guards blocked, retreat and duck missed, and a jab four ticks before commitment countered both entries. After the Striker hit, fresh jabs returned at 43 and 46. Thirteen ticks of back, near, far, diagonal retreat or idle from 43 produced five distinct exits. In both slots the lead toe joint moved less than 0.001 mm per slice over ticks 10–32 in that hit. The biggest elbow step was 35.66 mm at 31.1. This measures joint motion, not load. Skipping the general elbow fit for the lead arm during the jab in a scratch comparison advanced the hit to 25, raised damage from 18.2 to 30.6 and left the N=8 miss intact. Kept the fit.

**Contact order.** The editor sampled 36 trials over live simulation slices from ticks 10–32. Each retained LOD0 triangle had three vertices with majority weight under the relevant joint. Compared lead hand skin with head skin in face material 0 and separately with both hands and forearms. Gear, shader displacement and facial morph offsets are excluded. Distances agreed across slots within 0.001 mm. At N=12 the unguarded arms intersected from 23.2 before the hit. A held guard blocked on 24 with a 2.216 mm skin gap. The reverse block on 22 intersected.

At N=8 with Grappler Jab on 5, hand and arm surfaces first crossed at 12.4. The Grappler was 10.667 mm from the head at 16.4 after the miss, 0.521 mm at 17.2, then crossed for seven samples starting at 17.3. The Striker hit on 20.1 with 0.095 mm clearance. The marker offsets of 1.608 and 0.996 mm measure different distances. At 1.418 m the Grappler countered on 15.4 with 0.652 mm clearance despite earlier arm overlap. In the reverse matchup at 1.46 m a Striker jab on 2 countered on 14 instead of 13. The scoring sweep in `testContact` ignores unguarded arm interception and stops in recovery.

**Crossing jabs, rejected experiment.** Replayed `jab-interrupt` in both slots at 1.46 m and with the same inputs after resetting to 1.418 m. In the unchanged game the lead hands first intersect at 12.4 and 12.3 respectively. The fitted fist spheres then report 8.920 mm of clearance at 13.2 and 3.810 mm at 13.1 while the lead hand skins still intersect in 362 and 533 triangle pairs. Counts do not measure depth.

In an isolated build, split the remaining closing motion along the first contact normal by inverse jab mass, refit both elbows and retain 95% of the wrist displacement per slice. Included both fists and sampled the lead forearms at the guard radius. At 1.46 m the seven Grappler recovery crossings became a 3.163 mm minimum gap. At 1.418 m the fitted wrist moved up to 56.001 mm from baseline while toe, pelvis, chest, shoulder and base velocity were unchanged through 15.3. Face clearance at 15.4 grew from 0.652 to 37.316 mm. The counter became a miss, followed by ten recovery crossings beginning at 17.2 and a Striker hit at 20.1. This positional approximation transferred no impulse to the trunk.

With only fists the closer counter returned at 16.1. With forearms and no displacement carry it returned at 15.4. Both controls retained all seven recovery crossings at 1.46 m. All three preserved the reverse tick-16 counter, guard, retreat, duck and five exits in the native comparisons. Of 2,296 fitted actor samples across 32 editor trials, mirrored clearances agreed within 0.001 mm. Rejected before packaging. Keep the combined app and reference unchanged.

**Where the hands cross.** The first skin intersection in both slots involved the little-finger edge of the Grappler’s hand and the Striker’s curled little finger. At 1.418 m on 13.1 and 1.46 m on 13.2 every intersection segment midpoint lay outside the Grappler’s knuckle spheres. Replacing the collision wrists with the rendered transforms changed the gaps by less than 0.001 mm at those instants. Across 1,176 paired slices in 36 exchanges, the existing face-scoring fist shapes missed 106 of 194 hand intersections when tested against one another. A separate 64-point convex hull per hand fitted from one pose at 12.2 missed two, with no false positives on the 982 separated samples. This discrete comparison includes mirrored trials. A convex hull can bridge gaps between fingers.

**Response test.** In the editor, projecting the hands apart along a hull face normal in inverse proportion to body mass and relaxing the offset at 2 m/s reduced intersecting hand samples from six to one at 1.46 m and seven to three at 1.418 m. The close counter survived. The Striker’s hand still crossed the other hand or forearm on 17 samples at 1.46 m. Peak fitted Grappler wrist travel rose from 30.89 to 34.90 mm per slice there. Allowing the missed jab to yield against the head during recovery reduced seven face crossings to three. After resetting the recovery correction each slice, base velocity, toe, pelvis, chest, shoulder and head positions matched through the sampled exchange. The remaining contacts on 17.3, 17.4 and 18.1 involved the little finger and chin. Rejected both responses. Neither approximation conserves whole-body momentum through obstruction.

**Separate footwork experiment.** The movement checkout changed during testing at 18:20 EST. Removing the initial 49% velocity cut for a jab in an isolated copy changed Striker speed after tick 9 from 0.423 to 0.973 m/s. In a 1 mm sweep from 1.400 to 1.510 m the last Grappler counter moved from 1.444 to 1.461 m. At 1.460 m it scored at 16.4 with 4.105 mm between hand and face. Marker distances were 0.641 and 6.478 mm. The striking sphere and the Striker’s 58 mm lower-face sphere touched within 0.001 mm. Wrist and head origins differed from the posed skeleton by 0.084 and 0.887 mm. At 1.470 m the counter missed and eight recovery slices crossed the face. Guard, retreat, duck and five distinct exits survived the native controls. Keep this input speed change separate. Check the local chin contour and outer knuckle before changing timing or reach.

**Combined checks.** All 96 trials agreed across slots on events and first fresh jabs. The two new spacing drills brought the lab to 104 trials with 88 Unreal marker readings. The original 16,280 trace rows, 96 summaries and 80 marker readings matched exactly. The reference flags 330 existing differences and eight new trials. In fixed-step offscreen Unreal play the close drill paused at tick 15 with Striker health 82.000 in slot 1 at −32°. The wide drill paused at tick 20 with Grappler health 67.094 in slot 1 at +32°. The first wide launch exited before logging and the retry completed. The impact stills crop the feet. Neither experiment entered the package. In the Mac Development package, 32 fixed-step rendered trials at ±32° matched event times, results and damage to one decimal. Sixteen fixed-step runs without rendering matched native endings for jab-angle, jab-interrupt, jab-early and turn-brace. Checked consecutive frames through the 12-tick entries and around contact in both views. The guard obscures the nose in one view and the frame sometimes cuts off the near foot. Played both mirrors, a step and jab, pause and fighter select. The initial timed tests ended before the 60-frame warmup. After capture jobs closed, two windowed jab-interrupt loops averaged 9.4 and 10.3 FPS after warmup with intermittent focus. Full-speed performance remains unverified. No Windows, physical controller or complete landing review. The local measured guide still flags 44 stale clips including Jab, 1–1, 1–2, 1–1–2 and 1–2–1 for both fighters. Keep the public guide unchanged.

**Local combined game, December 17 at 18:34 EST.** Included the movement checkout’s jab startup speed, elbow fit, blocked cross and ground support. Kept the combined game’s long jab lean, fitted sweep, landing and roster. The movement checkout uses a different jab drive. Its results do not transfer directly. In the combined game both diagonal entries still miss against idle and retreat and block against guard. The straight step hits at 19 for the Grappler and 20 for the Striker. At 0.73 m the guarded jab, cross, jab blocks at 19/36/51 and 21/41/58 respectively.

Use `jab-interrupt` with the Striker stepping forward and near for eight ticks, then Jab on 9 against Jab on 5. The previous Striker hit on 20 becomes a Grappler counter on 16 in both slots. First new jabs change from 39/40 to 42/33 for entrant/defender. At 16.4 the Grappler deals 17.96 with **4.036 mm between hand and face**. The closest points in the fitted wrist and head frames are (55.43, −73.37, 2.91) and (31.32, −24.55, 111.88) mm. The two marker distances are 0.640 and 6.757 mm. At 1.418 m the counter scores on 15.2 with a 3.844 mm gap. At 1.470 m the Grappler misses, crosses the face on eight recovery slices starting at 17.2, and the Striker hits on 20.1 with a 0.055 mm gap.

Restoring only the 0.51 startup multiplier in an isolated copy gives a 0.470 mm close counter gap on 15.4. At 1.460 m the Grappler misses and intersects the face on nine recovery slices starting at 17.2. The Striker scores at 20.1 with 0.095 mm clearance. Compared 1,324 live hand and head samples from ticks 12–22 on both entries and slots using the same CPU skin filters as above. Mirrored gaps agree within 0.001 mm. A zero gap does not measure depth. Keep the jab under review.

The 104 native trials agreed across slots on events and first fresh jabs. The reference flags 330 differences. The editor sampled 92 markers and 10,536 fitted fighter poses. The pin escape still shows a rear elbow step up to 168.83 mm/tick. In the Mac Development package, 24 fixed-step trials matched native end states and all four real-time offscreen jab-interrupt runs reached the expected endings. Checked the Striker entry at ±32° on impact. The beard and guard obscure the gap and the view crops the feet. No full visual sign-off, pad or Windows check. The guide still flags 44 clips including both fighters’ five jab sequences. No baseline or public guide update.

**Chin fit experiment, separate Mac package.** At 1.46 m with the inputs above, sampled the Grappler’s closed hand and Striker’s face at 15.1, before contact. Tested 313 hand points against a tilted 2.5 mm grid of face depths. Refitted the elbow when the face obstructed the returning wrist. Kept the scoring window and input controls. This treats only the Grappler’s jab against the Striker’s lower face. The contour cannot represent every angle. A correction at the wrist does not conserve momentum through both fighters.

- At 1.418 m the Grappler still counters on 15 in both slots. The 3.844 mm gap on slice 2 becomes 0.300 mm on slice 3. Marker offsets become 0.007 and 0.295 mm. Fresh jabs stay at 41/33. At 1.460 m the Grappler has 1.740 mm left at the end of 16 and misses. The Striker lands at 20.1 with 0.009 mm clearance at the lower lip. Fresh jabs change from 42/33 to 39/40. At 1.470 m the Striker still lands at 20.1 and the Grappler’s eight recovery crossings fall to zero.
- The 1 mm native sweep moves the last counter from 1.463 to 1.457 m at current speed and 1.445 to 1.447 m with reduced startup speed. Both slots agree in 1,084 trials. Guard, retreat, duck and five exits survive. At 1.470 m the estimated support ball, pelvis, chest, shoulder, head and base velocity match through the sampled motion. Peak wrist travel over ticks 12–20 stays 31.19 mm per slice. The wrist moves up to 12.14 mm from its old path. Arm segment variation stays under 0.001 mm.
- A wider editor comparison covered 33 spacings at each speed. Up to ten wrist corrections cleared four missed-jab crossings left by three passes. Continuing after a scored hit still left a crossing at 1.400 m on 20.2. It took 0.393 mm of translation along the fitted normal to separate. Replacing only the face with the pre-contact shape reduced that to 0.070 mm. At 1.418 m the current-speed gap was 0.009 mm just before resolving the hit and 0.300 mm immediately after. Restoring only the defender’s prior move and state age in the presentation copy gave 0.025 mm. At reduced speed, the surfaces already intersect before resolution. In reverse, the Striker can still score 3.050 mm short or cross before scoring.
- The final 1,732 hand and face samples across the three drills agreed within 0.001 mm between slots. Four real-time offscreen Mac runs matched their endings. Twenty rendered trials at ±32° matched native events and damage to one decimal. Inspected the first 64 ticks of the middle entry in both views, plus selected close and reverse contacts. The wrap and sleeve overlap before contact and the frame can clip a foot. The lab flags 340 differences instead of 330. Other jab damage changes include interruptions of hooks and kicks. The guide still flags 44 clips including the five jab sequences for each fighter. Keep this experiment separate. No Windows, pad or complete visual sign-off.

**Injury sync, December 17 at 19:05 EST.** The experimental chin fit stays separate. Against the previous combined build all 104 native trials retained event summaries and first fresh jabs. The shared reference flags 446 fields. In 648 live hand and face samples at 240 Hz the scored gaps were unchanged. At 1.46 m the Grappler counters on 16.4 with 4.036 mm of skin clearance and 0.640/6.757 mm marker offsets. Changes elsewhere in the traces reached 0.773 mm. Across 15,752 fitted poses the largest measured planted travel was 0.868 mm and the pin escape still had a 168.83 mm rear elbow step. The offline guide shows leg injury on both low kicks. Its check flags 44 recordings including both fighters’ jab, jab-jab, jab-cross, jab-jab-cross and jab-cross-jab. Leave the shared reference and guide unchanged.

**Interrupted expression, December 17. Rejected for the combined game.** On the injury build with the experimental chin fit, repeated the tick 9 entry against the tick 5 reply at 1.400, 1.418, 1.460 and 1.470 m. Kept pre-hit jab effort during hitstop and faded it over the first eight live slices. Across both speeds, both matchups and both slots, the median jump of the nearest face triangle in the head frame fell from 1.651 to 0.011 mm. The wrist-local hand triangle stayed fixed through cancellation. At 1.418 m the Grappler still countered on 15.3. The skin gap went from 0.300 to 0.025 mm, with marker offsets of 0.007 and 0.019 mm. At 1.400 m the recovery crossing on 20.2 went away. But the new response kept all 18 pre-existing intersections through hitstop instead of eight. A continuous expression cannot fix the earlier contact.

**Reverse matchup.** When the Grappler enters, the Striker’s hand already intersects on 15.4 at 1.460 m, before the 16.1 score. The wrist correction brings two collision spheres together but the skin needs 0.318 mm of translation along their normal to separate, increasing to 0.552 mm when the tick advances the expression. This is directional clearance. At 1.418 m the same spheres meet with 1.440 mm of visible-surface clearance at tick end. A separate editor and native test used spherical interpolation for the Grappler spine and neck as in Unreal. At 1.460 m head origin error fell from 1.425 to 0.006 mm and the skin cleared by 0.636 mm. At 1.418 m the gap widened to 2.224 mm. At 1.470 m surfaces still crossed. Damage changed in 510 of 1,084 native trials, with no changes to event tick, type or first new jab. Keep this diagnostic separate too.

**Checks.** The expression test alone matched all 104 native summaries, per-tick traces and 1,084 control trials byte for byte, including 72 defenses and five distinct exits. Countering arm segment variation stayed under 0.001 mm. The highest sampled wrist travel was 31.19 mm per slice. Each clean Mac experiment matched four real-time offscreen endings and 20 rendered replays across the three interruptions, guard and retreat. Checked consecutive stills through tick 64 for the close Striker entry and middle Grappler entry from ±32° by slot. The guard and beard obscure contact and a foot can leave frame. No physical pad, Windows or full visual approval. The unchanged reference flags 454 differences on each experimental version. Both guide builds match each other and flag the same 44 stale recordings. The local combined app and open review branch retain their previous behavior.

**Reverse first touch, December 17. Editor experiment only.** With the three earlier experimental changes held fixed, fitted the Striker’s right hand and Grappler’s face in their local joint frames at 1.460 m on 15.3. Repeated the same angled entry and early reply at 1.400, 1.418, 1.460 and 1.470 m, both speeds and slots. At the sphere contact time on 15.4, six of 16 skin pairs intersected and the largest gap was 1.669 mm. At fitted contact none intersected and the largest gap was 0.055 mm. Advancing only the facial expression then produced 12 intersections. Checking both face shapes cleared all 16. The experimental game's 1.173 and 2.564 mm marker offsets at 1.460 m measure different points.

**Close range.** Refit only the elbow and wrist against both expressions across 27 spacings from 1.390 to 1.480 m. Stopping at the previous wrist position failed four times, at 1.390 and 1.395 m at current speed. Allowing the wrist to yield with the approaching head cleared those four. At 1.390 m it moved 2.31 mm along the head’s travel. Shoulder and root stayed on the proposed path. Maximum wrist and elbow travel were 26.51 and 23.24 mm in one slice. Arm segment variation stayed below 0.001 mm. Twelve unobstructed windups kept their full travel.

**Carry into 16.1.** Passed the corrected pose and wrist displacement to the next tick of a private replay. Sphere timing gave 22 intersecting pairs out of 108. Fitted timing gave none, with a maximum 0.061 mm gap to the CPU-skinned triangles and less than 0.008 ms lead over the live skin estimate. These are sampled estimates without clothing, beard, morph or shader displacement. The close wrist reversal has no validated impulse response. Test a compact collision model before changing scoring.

The unmodified experimental control repeated all 1,084 native results. The shared lab reference still flags 454 differences and the editor measured 92 marker pairs. Four real-time offscreen Mac endings at 1.470 m and 20 fixed-step trials across three distances, guard and retreat matched native results. Checked ticks 1–64 of the wide reverse entry from opposite sides. The guard and beard obscure contact and one view crops a foot. The fitted replay has no gameplay, Windows, controller or full visual sign-off. The combined package and review branch are unchanged.

**Reverse counter package · December 17, local experiment.** Play jab-interrupt with the Grappler entering on 1–8, jab on 9 and the Striker answering on 5. From the previous experimental control, replaced the closest sphere test for this approach with 168 hand triangles and two 605-triangle face contours fitted at 1.460 m. Compared projected edges and vertices, allowed the wrist to yield with the approaching head and refit the elbow. The first selection missed an outer knuckle. The second missed the slower approach toward the nose. These are development trials. The region, two expression ranges and short active sweep do not cover arbitrary jabs.

- Across 27 distances from 1.390 to 1.480 m, two speeds and both slots, all 12 unobstructed windups kept full travel. At 16.1, scored intersections fell from 20 of 108 to zero and the maximum unsigned skin gap fell from 2.349 to 0.061 mm. At 1.460 m at current speed the gap fell from 0.641 to 0.012 mm. At 1.418 m it fell from 2.226 to 0.039 mm. At 1.470 m intersecting triangles became a 0.013 mm gap. Hand and face marker offsets at 1.460 m changed separately from 1.173/2.564 to 0.035/0.018 mm. Mirrored scored gaps agreed within 0.001 mm. The 3,144 experimental samples showed no intersections, including five distances through tick 42. Same CPU skin filters and exclusions as above.
- The first package also changed the straight 1.580 m jab-windup counter from jaw to skull, with 0.850 → 4.801 mm face marker offset. Leaving the measured patch looked like a crossing. Requiring a separated endpoint within 0.1 mm restored all 488 measured straight-entry samples. The old slow-speed straight intersection remains. The corrected lab changed only six of 104 summaries and six of 92 marker pairs against the experimental control. All 1,084 native trials kept event tick, type and first fresh jabs. The 72 defenses stayed identical. Five exits stayed distinct with at most 0.025 mm change. Damage changed in 112 trials by at most 0.302. At 1.460 m the counter still scores on 16 with fresh jabs on 42/35.
- **Unresolved momentum.** At 1.390 m the Striker wrist’s forward speed drops from 4.984 to −0.422 m/s on 15.4 versus −0.165 in the control. The fitted head still advances at 2.116 m/s. The wrist falls 24.97 mm short of its proposed position. Neither root velocity responds to that correction until the next slice. The game uses the proposed motion plus that correction to estimate strike speed. This is a constraint on the pose, with no verified impulse transfer at first touch. The estimated planted lead ball moved under 0.001 mm per sampled slice on the seven-distance check. Upper and lower arm length ranges stayed below 0.001 mm through tick 33 on the current-speed native sweep. Native tick 15 cost 1.52 ms at the 95th percentile here, up from 0.013 ms without the compact test.
- Eight offscreen real-time Mac runs and 32 fixed-step replays matched native outcomes. Inspected 68 consecutive ticks for both entries from opposite 32° views by slot. The guard and beard obscure the contact in one view, the wrap and sleeve overlap, and the frame can crop the back foot. One editor launch produced no measurements. A fresh isolated scan completed. No Windows, pad or full visual approval. The shared reference still flags 454 differences. The guide still flags 44 clips, including jab, jab-jab, jab-cross, jab-jab-cross and jab-cross-jab on both fighters. Leave the package separate, the review open and the reference unchanged.

**Reverse counter momentum · December 17, isolated trial.** In jab-interrupt at 1.390 m the free fist first meets the fitted face 20.74% through tick 15 slice 4. The compact model estimated 20.72%. At 1.395 and 1.460 m the measured fractions were 26.03% and 90.61%. These are interpolated paths. Use the same inputs and both slots as above. The Striker can answer on tick 5 or let the entry pass. The Grappler retains the diagonal exit.

- Redirect the arm along the face by correcting only the normal component and use the obstructed fraction of the slice to weight incoming normal speed in one impact estimate. At 1.390 m the wrist's forward component changed from −0.422 to +2.582 m/s at current entry speed and −0.238 to +1.879 at the older speed. The current-speed elbow changed from +0.322 to +1.163 m/s. The shoulder stayed at +0.672 m/s, the pelvis at +0.346 m/s. Estimated planted lead ball travel stayed below 0.001 mm per slice on the seven-distance sweep. The roots still respond at scoring on 16.1. No verified momentum transfer at first touch.
- No intersections across 108 scored angled poses or 756 interpolated windup poses. Maximum scored unsigned skin gap rose from 0.061 to 0.066 mm. At 1.460 m it rose from 0.012 to 0.054 mm, while the separate hand and face marker offsets went from 0.035/0.018 to 0.044/0.012 mm in slot one. All 12 free windups and 488 straight samples matched the prior experiment, including the old slower straight overlap. The same CPU skin exclusions apply.
- All 1,084 trials preserved event timing, type and first fresh jabs. The 72 defenses matched exactly. Five exits stayed distinct with up to 0.693 mm change. Across the additional 1 mm sweep, the largest adjacent damage change was 0.129. At 1.390 m damage fell from 21.34 to 15.84. At 1.460 m it fell from 22.94 to 22.28. Keep this experiment separate.
- At 1.390 m on 21.1 the wrist retracts at 2.429 m/s but the tracked striking point still advances at 0.736 m/s. The fitted surfaces separate by 7.468 mm. The elbow steps 19.714 mm versus 14.777 previously. This is already present in the first arm solve, before chest clearance or hinge limits. With the same shoulder and hand target, the closest valid bend would travel 11.423 mm in a single hypothetical pose. Test continuity through the entire return.
- Eight offscreen real-time Mac runs, 32 fixed-step replays and six close checks matched the trial. Inspected consecutive stills for 68 ticks on both fighters and sides. One view hides contact behind the guard. The other shows the wrap near the sleeve and the head pulling clear. Feet can leave the crop. One control process exited before recording images and the rerun passed. No Windows, physical pad or exhaustive visual approval. The shared lab flags 456 differences versus 454 before and the guide flags 44 clips including both fighters’ five jab sequences. Keep angle-jab in review.

**Reverse jab recovery · December 17, separate Mac trial.** Replayed the same jab-interrupt inputs from both sides. The player can exit or stay, block, let the jab fall short or interrupt on tick 5. The prior contact solve left the elbow off its usual return path. On the first slice after hitstop the arm solver picked a new bend and the hand rotated abruptly. Carried the prior bend around the shoulder to target axis according to the portion of the windup that was obstructed. Used the existing wrist limit on jab counters against jabs. Applying it only on obstructed frames introduced a 16° jump across 1 mm of initial spacing and was discarded.

- At 1.390 m, fitted elbow travel on 21.1 fell from 19.032 to 13.015 mm and fitted hand rotation from 20.696° to 5.880°. The next 63 fitted slices peaked at 11.452 mm and 5.461°. The corresponding native first step fell from 19.714 to 12.084 mm. At 1.395 and 1.460 m the fitted steps changed from 18.706 to 13.219 and 17.696 to 17.334 mm. Over 424 native runs at two entry speeds from 1.390 to 1.495 m, first elbow travel fell in 334 and matched in 90. The tracked knuckle retracted in all 424. No later elbow step exceeded 13.194 mm through tick 33. Native pelvis, chest and shoulder travel, forward root speeds and estimated lead ball travel matched. The planted ball moved under 0.001 mm per slice. This does not validate ground forces.
- All 108 scored angled skin gaps stayed unchanged with a 0.066 mm maximum. At 1.390 m fitted separation on release rose from 7.468 to 8.474 mm. No angled cuts through tick 33. Across the separate paired UE check on both builds and slots, hand rotation on release peaked at 6.534° versus 26.733°. All scored poses matched. Unresolved scored intersections include jab-race, jab-meet, jab-offset and the older slower straight jab. No new crossings on release. The same CPU skin exclusions apply. At 1.460 m the 0.044/0.012 mm markers in slot one are distinct from the 0.054 mm skin gap.
- The 1,084 controls including 72 defenses, five exit choices, fresh jabs, damage and counters matched the prior trial exactly. At 1.460 m the answer still scores on 16 with fresh jabs on 42/35. Unchanged shared checks flag 456 lab differences and 44 guide clips including jab, jab-jab, jab-cross, jab-jab-cross and jab-cross-jab on both fighters. All 104 summaries and 92 marker pairs matched the prior trial. Eight offscreen game-speed Mac trials, 52 fixed replays and six additional close checks matched their reports. Inspected 68 consecutive ticks on both sides at opposite 32° views. The difference is subtle. The sleeve and guard can hide the wrap and the crop can hide a foot. One measurement launch and one replay launch returned no samples. Isolated retries passed. No Windows, physical pad or full visual sign-off.
- The shoulder still moves 9.489 mm in the fitted close release. The move clock advances a whole tick even after a partial impact slice. Resetting only the next pose advanced the knuckle in all 424 cases and displaced the jump to 21.2. Retaining hand recoil and recovering the skipped body time over the remaining move cut the peak native first shoulder step from 11.681 to 4.733 mm. Later travel rose from 6.336 to 7.009 mm. This last diagnostic has no fitted or packaged approval. Keep it out of the demo. Close damage and momentum transfer remain open.

**Reverse jab shoulder return · December 17, isolated timing tests.** Same jab-interrupt inputs and controls as above. Compared the Jab Recovery demo to two timing changes. A first attempt that spread the clock correction through the whole return raised later fitted shoulder travel at 1.390 m from 5.114 to 5.647 mm per slice. Rejected it.

- The packaged trial recovered the missing fraction over two ticks. Delaying recoil by half that fraction drove the tracked knuckle forward in 30 of 424 native cases, so the trial used one eighth. It withdrew in all 424. At 1.460 m the first fitted shoulder step fell from 9.595 to 3.885 mm at 240 Hz, yet the first visible tick rose from 8.746 to 9.754 mm. The following reversal grew sharper. Rejected this version.
- Letting the chest unwind on time in a separate editor probe reduced those two steps to 3.433 and 7.358 mm. The first visible elbow step fell from 40.703 to 37.728 mm and the wrist from 36.269 to 33.004 mm. At 1.390 and 1.395 m the visible shoulder steps fell from 8.659 and 8.667 to 7.226 and 7.238 mm. Later shoulder peaks matched. The early counter still regressed. Its peak fitted hand turn per tick rose from 16.012° to 16.400° and later elbow travel per slice from 16.608 to 17.580 mm. Keep this probe out of play too.
- Both versions preserved the 1,084 control rows, including defense, misses, fresh inputs and voluntary exits. Native forward velocities matched. The planted lead ball moved under 0.001 mm per slice. This does not establish ground forces. All 108 scored skin gaps matched, with no intersections in 8,640 angled samples per version. At 1.460 m the fitted gap was 0.054 mm, separate from the 0.044 and 0.012 mm markers. The old slow straight intersection remains. Damage and root impulse still need review.
- The packaged trial matched 104 summaries, 92 marker pairs, eight game-speed offscreen runs, 52 replays and six close repeats. Inspected the 68-tick sequences on both physiques and slots at opposing 32° views. The hand clears visibly on one side, the guard obscures it on the other. The difference between versions is subtle. No Windows or pad verification. Four empty editor runs succeeded on isolated retries. The 456 shared reference differences and 44 stale clips remain. Next isolate palm orientation at jab-early ticks 19–21. Keep the previous demo and combined launcher unchanged.


**Palm rotation · December 17, separate Mac counter demo.** In jab-early the Grappler steps diagonally for eight ticks and jabs on nine. Answer on tick two. At 1.460 m the Striker scores on 14, releases on 19 and the next jabs remain on 40 and 32. Restoring the palm clock alone increased first-slice rotation. A hard limit shifted the reversal to 23.1 in jab-interrupt. Instead, turn through half the remaining axial error per slice up to 0.045 rad on connected jab counters against a jab. This approximates yielding to the turn. It does not validate inertia.

- Compared with the isolated shoulder unwind, peak fitted hand rotation fell in all 48 paired cases at each rate. Early peak per tick fell from 16.400° to 11.880° and per slice from 4.636° to 3.991°. The 1.460 m reverse interrupt fell from 20.185° to 11.409° and 5.482° to 2.934°. No change to fitted elbow, wrist position, arm lengths, lead ball or shoulder travel. All 424 native knuckles withdrew. No new skin cuts. All 108 angled scores matched with at most 0.067 mm separation. Early fitted gap was 0.834 mm at score versus 2.003 and 4.506 mm marker offsets. Straight and simultaneous crossings, close damage and momentum remain open.
- All 1,084 controls, 17,368 tick records, 104 summaries and 92 markers matched. Checked 28 offscreen game-speed Mac runs across control, limit and demo, 52 final replays and six close trials plus the separate launcher. Inspected consecutive frames on both physiques and slots. The change in wrap angle is subtle and the opponent's hand can hide it. Two empty editor starts passed on retry. No physical pad or Windows. The 456 reference differences and 44 stale videos remain.
- At 19.1 the early elbow still moves 30.679 mm fitted. Native travel is 22.697 mm against a 22.681 mm geometric minimum at the chosen endpoints. fitElbow retracts the fist from 14.900 to 19.526 mm despite 18.037 mm of spare reach. A native-only bypass lowered elbow movement to 18.329 mm. Do not bypass the limit in play. Test a continuous transition from contact instead.

## Cross · December 15, 2026, 12:20 p.m. EST

On a standalone block, keep the initial forearm deflection and ease the elbow back after it clears. 01, both sides, 0.65 m, idle 1, Right 14 vs Near + Guard 0, Cross 0. Block 16, clear 22, fresh jab 44. Peak rear elbow step after freeze 50.7 → 29.3 mm, wrist turn at 25 fell 8.3° → 4.5°. Lead ball drift <0.01 mm at 16–22. Hand still crosses own shirt at 26–29. On 02, +X edge, 1.85 m, idle 7, Right 14 vs Left + Guard 0, lead ball jumps 20.5 mm at 22. The plant target is fixed from 16 but the posed ball stays 16.8 mm high through freeze.

72,104 native pairs including 24,576 reply trials. Per-tick timing, outcomes, damage, freeze, impact and lower-body hashes matched. In 17,000 moving guard trials, 1,873 peak elbow steps changed by >0.001 mm, all on 01. Of these, peaks over 45 mm fell 271 → 99. Largest rise 0.91 mm at 0.87 m, idle 8, Right 6 vs Right + Near + Guard +3. In 172,256 selected quarter-ticks, peak step 18.84 → 14.56 mm. 1,138 Wasm pairs matched gameplay within Wasm. Event and recovery ticks agreed across platforms despite raw hash differences.

69,547 CPU-skinned samples at block +4 to +20. Rear forearm or hand crossing opposing arms 248 → 244, torso shirt unchanged at 14,497. Separate hand vs outer shirt sample 833 → 759 in 24,127 frames. None new in these samples. Rejected slower initial clearance that added 34 arm crossings. Triangle subsets only. Wan & Liu for trunk rotation only.

124 paired offscreen Metal replays at 60 Hz. Compared 9,168 frame pairs and inspected selected match, reverse, overhead and oblique frames through recovery on both rigs and sides. Walk-ins, close to long range, guards, duck, whiffs, strings, interrupts and edges included. Six late frames before and ten after, none on isolated retries with identical pixels. Local Mac, web and compact Wasm builds passed. No live window, controller or browser playback.

## Body cross · December 15, 2026, 1:31 p.m. EST

Let the collarbone yield when the rear arm folds tightly across a low, off-center target. 02 both sides, 0.65 m, idle 0, Right + Near 3 vs Near + Duck + Guard −4. Peak elbow step 162.7 → 80.0 mm, flexion 174.4° → 167.3°, wrist turn 31.6° → 26.3°. Shoulder step at 20 rose 1.6 → 30.5 mm. Miss 21, fresh jab 43. Planted ball drift <0.01 mm. Hand still clips sleeve at 9–19. The 0.66 m Right 5 counter vs Far + Duck + Guard −7 then Kick 19 still lands at 19 with seven frozen ticks and jab 50. 02 P2 at +Z, 1.43 m, idle 20, Left + Far 3 vs Right + Guard −2 then Kick 17 still slides 37.4 mm at 26.

83,232 native pairs and 1,604 Wasm pairs matched per-tick gameplay, damage, impact and lower-body hashes within each platform. First results and ticks agreed across platforms despite raw hash differences. Only 02 changed in the native metrics. Among changed peaks, elbow steps >150 mm fell 1,397 → 509, wrist turns >30° rose 1,636 → 3,276. Replayed 02 P2 at +X, 0.83 m, idle 1, Left + Far 14 vs Far + Duck −13 then Kick 22. Elbow step 139.8 → 153.8 mm at 20. Revisit 02 P1, 0.87 m, idle 0, Right + Near 5 vs Left + Near + Duck + Guard −5 then Kick 15, still 187.8 mm at 19.

1,438 selected sequences. Fist path changed <0.001 mm, trunk and lead arm matched. Peak elbow step over 101,649 quarter-ticks 77.7 → 73.4 mm. In 32,422 CPU-skinned frames, rear hand or forearm crossing own shirt panel 11,448 → 10,708. Sleeve and opposing arm crossings unchanged. Sampled triangles only.

204 paired offscreen Metal replays at 60 Hz with Kai texture. Compared 13,312 frame pairs and inspected selected match, reverse, oblique and overhead frames on both rigs and sides through recovery. Walk-ins, close to long, guards, duck, misses, counters, interrupts and edges included. 37 late frames before and nine after, none on retries with matching pixels. Wan & Liu for trunk rotation only. Isolated Mac, web and compact Wasm builds passed. No live window, controller or browser playback.

Recheck the 1.01 m catch at +4.24 m Z on 02. Inspect rear shoe contact with trousers and shirt at ticks 15–17, then the crossed 1.09 m catch at 31.

## Shoulder load, escapes and guard · December 13, 2026, 5:13 p.m. EST

Lex, 0.72 m, forward clinch 0, Cross 23, both sides. At 54 the chest-center line through the deformed shirts changed from 111.99 mm overlap to 7.31 mm clearance. Smallest sampled chest clearance was 1.69 mm at 56. These are cross-sections, not proof every surface clears. Lead forearm skin rotation at 48 is now 0.70°. Release 75, landing 92. Back + Throw 0, pin 68, break 104: defender elbow travel peaked at 38.2 mm/tick from 68–126.

In the 1.01 m turn above, the shoe–thigh proxy overlaps 11.27 mm at 16 and 4.48 at 17, then clears at 18. The break has 201.67 mm clearance at 27. This narrower test excludes the torso. At the 0.73 m edge trip, break 14 clears by 3.34 mm but the knee moves 204.73 mm at 20. Across 11,088 push-kick sequences, overlaps over 40 mm fell from 4,140 to 593. **Balance changed:** 196 first results changed, including 166 counters becoming catches. Twelve of 6,336 ordinary idle/guard cases became misses.

At 1.22 m, holding guard after the opener blocks the last punch of 1-1-2 and both follow-ups of 1-2-1 for both fighters. The 14-frame window survives a missed reply. No leaks or label errors in 3,528 focused string checks. Leg and short-knee finishes now collapse differently. The six 1 HP cases showed no measurable floor penetration, but 4,698 roll samples still reached 11.4 mm below and 17.5 mm above the floor.

Checked consecutive simulation frames, paced 60 Hz offscreen Metal replays from multiple angles, and the private build in desktop and touch-emulated Chromium. No physical phone or gamepad test. Two Boat Linux machines ran 199,260 Wasm cases over 15,813,248 ticks without assertion failures. Local native and Wasm rounded outcomes matched. Bounded inputs, not exhaustive physics validation.

## Knee clearance, crowded catches and recovery · December 13, 2026, 7:06 p.m. EST

**Short knee.** Start 02 P1 at 0.73 m. Hold Duck + Right on P2 from tick 0 and press Back + Low on P1 at 9. The rising thigh used to pass through the hand by 64.85 mm at 30. At 32, 9,823 hand vertices were inside the trousers. The arm now yields before contact, using a thigh that widens toward the hip and a separate shin. The minimum gap is 12.45 mm. The jaw hit remains at 22 with seven frozen ticks and 49.655 damage. Across 88 deformed-mesh replays, including 44 close standing blocks, neither hand crossed the trousers; minimum gap 4.79 mm. The final taper preserved all 13,500 moving-guard results. This checks sampled poses, not continuous cloth contact.

**Push and throw entry.** The chamber follows available side clearance, the shoe untucks as space opens, and interrupted kicks recover the ankle and knee together. No change to active windows, strike priority or the four slices per 60 Hz tick. In the 0.73 m edge trip, grab 13 and break 14 still occur on both sides. Peak knee travel in the next 21 ticks fell from 204.73 to 121.75 mm and flexion from 167.6° to 150.4°. The 1.01 m turn still grabs at 16 and releases at 38. The former 01 turn escape with a kick at −9 now counters before the grab; kick at −1 gives grab 14, break 19.

The original 11,088 push rows use both rigs, gaps 61–157 cm by 3 cm, response masks 0/16/32/48/1024/1025/1026, walk 0/8, delay −10/−6/−2/0 and direction 0/8/4. All 166 counter-to-catch rows are counters again (134 distinct inputs). No original counters or blocks were lost. Shoe–thigh proxy overlap over 40 mm fell from 4,140 without correction to 593 in the previous build and four now, all catches. Peak knee travel fell from 255.77 to 183.63 mm; no steps exceeded 200 mm. In twelve mirrored 0.66 m traces, shoe–trouser intersections fell from 134 samples to zero, but **70 shoe–shirt intersection samples remain**.

**Balance changed.** In 47,736 moving high-guard trials at 0.61–1.62 m, all 41,270 previous blocks held and no defender took damage. In the matching unguarded trials, 422 misses became hits and six hits became misses. Timing and damage also changed. These are separate from the 11,088-row comparison.

**Floor and pins.** Grounding now follows sparse points deformed with the rig rather than estimating seat height from hip orientation. The knee tracks its previous bend relative to the moving hip. Across 928 recoveries from foot sweep, shoulder throw, turn, trip and clinch trip, the deformed surface ranged from −0.08 to +1.77 mm over 109,504 grounded ticks, versus −11.44 to +22.31 mm previously. During the 26,912 active roll ticks the high was +1.35 mm. This measures clearance, not weight distribution. Across 192 pin starts and delays the worst gap under both shoes fell from 31.3 to 2 mm. At 0.72 m, 01 turn pin 81 / escape 117 reduced the intermediate elbow jump from 205.1 to 121.5 mm; 02 turn pin 59 / escape 60 reduced the defender's knee step at 62 from 127.8 to 9.1 mm. Ankle steps still reached 164.8 mm.

**Response.** Facial motion includes asymmetric blinks and cheek and jaw movement. Arm shape responds to bend and tension separately; leg load, garment compression, weave and stain absorption affect shading. Secondary droplets attach at the contact fraction rather than the end of the tick. Moving the target 20 or 40 mm previously displaced the mark by up to 31.15 mm; the largest measured attachment error is now 0.0001 mm. Checked 32 hits, 32 blocks, 32 misses, pause, reset, rewind/replay and 3,600 ticks of persistence. This tests the moving capsule, not exact skin contact.

**Reference checks.** The VF3 decompilation's [capsule scan](https://github.com/celsowm/vf3-decomp/blob/adead25b9b9222f6c8c759d9e7c88c249cf70cac/docs/re/native_hitbox_overlap.md#L19-L40) separates overlap from minimum distance. Its [preview](https://github.com/celsowm/vf3-decomp/blob/adead25b9b9222f6c8c759d9e7c88c249cf70cac/src/native/fight.c#L539-L550) finds both contacts before resolving them; it does not establish retail grab priority. Following [Golden Fist's first-free-frame check](https://github.com/Petexy/Golden-Fist-Launcher/blob/7cb41fd8b50e68cb4034fdf22971927e1b1414aa/runtime/src/title/framedata.cpp#L385-L415), compare the displayed advantage with the first fresh input each fighter accepts. Accounting for the landing slice corrects 02's turn from +86 to +87. All 228 strike and 12 landing checks matched; 80 string gaps passed. [Compression folds](https://github.com/gokayfem/glsl-studies/blob/1dd7db63d48a661fd8d94471dfb5574ec6803c52/sculpt/lib/20_wrinkle.glsl#L258-L294) and [weave](https://github.com/gokayfem/glsl-studies/blob/1dd7db63d48a661fd8d94471dfb5574ec6803c52/sculpt/lib/10_weave.glsl#L5-L32) informed the fabric treatment, not the contact solver.

**Playback and limits.** Native and Wasm rounded outcome hashes agreed per case for 99,460 inputs (8,351,080 ticks each). Ran paced offscreen Metal replays and inspected selected frames from multiple angles, including blocks, misses, interruptions and recovery. The final 24 knee, block and roll runs met all 2,640 frame deadlines. Desktop Chromium with touch emulation at 844×390 drew 60 frames/s in five-second Training and CPU samples. Paused play submitted zero draws, previously nine per frame. Simulator Safari displayed the rotate prompt and landscape menu, but touch injection failed. **Physical iPhone performance is unverified.** Run `?touch=1&perf=1` on hardware. Next check the four crowded catches, shirt contact and new diagonal hits before treating reach as settled.

## Lead hook · December 19, 2026

Use Back + Jab from rest at 0.86 m. The Grappler throws left and the Striker throws right. Shoulder elevation now follows the ribs through a bent arc sized to each fighter. On contact the arm comes back from the stopped position. Guard entry and the response to an interrupting punch also changed. The new solve does not add an automatic step or change the damage constants.

In 48 matched trials the largest single-tick lead elbow displacement fell from 138.3 to 88.0 mm. In the interrupted Grappler hook, P1 tick 22 fell from 120.6 to 35.3 mm. Both versions produced 16 hits, 16 blocks, eight misses and eight jab counters. Fourteen event records and 22 end-of-exchange health values changed. Against an idle opponent at 0.86 m the Grappler landed on tick 13 for 27.1 and the Striker on tick 15 for 60.5. This gap deserves a separate balance review.

Six matched fitted exchanges had 30 then eight ticks with crossings between fighters. Severe ticks including clothing went from 252 to 253. In a separate ten-take packaged check, 23 of 430 ticks included an opposing surface crossing. Inspect the interrupt with the Striker in slot two at tick 9. The near shoulder can show through the gi in guard. No controller was connected.

See the [research, reproductions and limitations](combat/HOOK.md) and [gi reference](combat/CLOTHING.md).

## Backward stoppage · December 17, 2026

At 0.88 m, tap Cross on ticks 1 and 49. The other fighter taps Body Kick on tick 11 as the Grappler or 7 as the Striker. Repeat in both slots. The second cross stopped the round on tick 71 or 67 respectively. In a separate Striker mirror at default training distance, K stopped the black and red Striker with a single 101 damage cross. Damage and round rules are unchanged.

The regular backward fall now supports each rig at the pelvis and upper back as it reclines and rolls. The neck relaxes after contact. This replaces a temporary translation of the entire pose. Throws, leg and folded collapses follow their previous paths.

Across 96 consecutive ticks per controlled fall, both rigs and slots, neutral and two off-axis impulses, peak clothing depth below the mat fell from 55.10 to 1.72 mm for the Grappler and 22.45 to 1.08 mm for the Striker. Across 15 matched backward stoppages in 16 seeded CPU rounds, peak depth fell from 50.81 to 3.63 mm. Skin still dipped 1.61 mm below the mat. The lowest head surface could settle 13.25 mm above it in a rolled pose. Peak vertical head bone travel after the first 20 ms of pelvis support rose from 60.38 to 70.71 mm per tick in the CPU set. Check head deceleration at 240 Hz in the Striker fall from seed pair 45885 and 41807 before accepting continuity.

These are fitted Unreal LOD0 CPU-skinned vertex heights at 60 Hz. They exclude hair and shader displacement. The support dimensions are estimates. Checked scripted game-speed editor playback from both obliques and consecutive packaged Mac frames around landing on both sides. The clip camera sometimes cropped a near hand. No physical pad, Windows or legacy renderer check.

## Grip first, and the Striker's clasp behind the head · December 21, 2026

Throw takes a grip and a direction picks the Grappler's throw. The Striker clasps both hands behind the head instead, breaks the posture forward and finishes with a knee or hook. The Grappler keeps his inside grips.

At 0.80 m the held torso leans 29° on the Grappler and 25° on the Striker by 16 ticks into the grip. Through the knee both hands stay 0.06–0.14 m behind the head center until contact on age 14, then let go. In the hook the rear hand keeps the head and the lead hand leaves around the side. Across 640 scripted grips (both fighters, slots, two distances, four input timings, guarded and matched), the largest joint step was 200 mm per tick on a guarded mirror knee, from the existing inside-grip path. Clasp exits stayed at or below 159 mm.

Hands still graze the neck and hips by a few millimeters, and forearms touch the defender's guard as the knee rises. The pull is a posed curve, not a solved neck load.
