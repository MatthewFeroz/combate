# Fight Club motion review

Keep one current note per move. Use game speed and alternate angles, both physiques and both sides. Check stationary and moving contact, correct guard, duck, whiff, interruption, joint continuity, foot contact and return to neutral. Preserve frame windows. Pause for visual review once all ten moves, pin, roll and get-up pass without material known issues. Builds are local only.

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

**Ground exchange.** Throws use 55% of the previous landing load. They leave at least one health point, or preserve a lower starting value. New landing trauma stops at 99 per region. Holding Guard in the air tucks the head and changes arm placement. A full brace reduces health and trauma loss by 45%. Rise pauses during the pin. The defender can escape early or turn out with a hip bridge. The top player can match one bridge with Guard and enough stamina. Release transfers control back through a rise or roll. Entry and release remain constrained pose trajectories. A pin cannot score a win. The ordinary round clock runs throughout and uses remaining health at timeout.

At 0.80 m, the Grappler's turn grips at tick 15 and lands at 53. The earliest pin starts at 59 and settles at 80. Hold Guard and a matching direction on top, bridge with Throw plus that direction at pin age 31, then bridge the other way at age 68. The second bridge escapes at tick 144. Across both builds and mirrors, 224 scripted cases covered 144 pins, 32 stopped bridges, 16 simultaneous rolls, low health, regional damage, stance changes and repeat stepping. All 169,360 checks passed. A separate 60-run Move Study test exercised held and sub-frame presses. Versus checks covered 24 timeouts under a pin and 16 releases followed by fresh attacks from both players.

**Playback and remaining limits.** The Unreal editor recorded 21,176 consecutive pose samples in 204 trials across both builds and slots. In the 0.80 m turn with a matched bridge the worst sampled garment depth below the mat fell from about 75 mm to 4 mm. Braced landings, rolls and pressure examples stayed within 5 mm. The turn against a kick reached 6.3 mm. Sleeves can intersect. A separate cross knockout still put the gi about 48 mm below the mat, and an interrupted body kick at 1.22 m still moved the knee about 366 mm in one tick.

Ran game-speed scripted editor playbacks for ground exchanges, clean and guarded grabs, misses, interruptions, clinch choices and hooks. Reviewed selected normal and alternate views. The editor dropped render frames under load. Separate fixed-step screenshots and mesh samples allowed inspection between rendered poses. Offscreen Mac Development package checks included an inside trip, guarded clinch and swapped turn throw. At 1920 × 1080 with a 60 fps cap and sound off, the final swapped turn study averaged 59.90 fps over 660 frames after warm-up. The 95th percentile was 17.38 ms and the slowest frame took 27.16 ms. No physical pad, phone, Windows or in-person play test.

## Close-range systems · December 12, 2026

The new push kick and short knee use separate shoe and knee contacts. Checked each at its study gap on both builds after 360 different idle delays, unguarded and guarded (2,880 cases). No whiffs against idle or damage through standing guard. Swept 0.61–1.75 m in 1 cm steps, five stationary/moving standing guards, both moves and builds (2,300 cases): blocks or misses only. No neck stretch detected in those study contacts. Recheck interruptions and diagonal approaches separately.

Played 24 scripted sequences through the offscreen Metal renderer at 60 Hz (2,558 frames), including clinch knee, clinch trip, pin, pin escape, roll and normal recovery. Inspected individual rendered poses. Browser smoke test reached push kick in Move Study. The native window did not advance on the unattended display. Physical pads and in-person game feel remain unchecked.

The rear wrist previously flipped up to 178 degrees per tick. After stabilizing floor orientation, the worst observed angle was under 36 degrees across both throws and builds, neutral or rolling either way about 15 ticks after landing. Inspect the rear hand's contact and the rear knee crossing under the arm during the rise. Pin release still retraces the entry and close-range hands, clothing and feet can intersect. Recheck at ring edges.

## Body kick · December 15, 2026, 2:54 p.m. EST

Lift the returning shin earlier when a high opposing knee leaves the ankle across the hip. On 01, both mirrors, 1.03 m, idle 59, Right + Near 16 vs Left + Kick +2, the defender’s shoe clears the kicking trousers at 34 instead of 35. Peak ankle step 192.1 → 176.6 mm. At 0.85 m, idle 15, Right + Far 1 vs Left + Kick −2, clears at 33 instead of 34. Earlier frames still clip. Counter 25 and hit 24 respectively, replant 55, fresh jab 58. Support ball drift <0.01 mm at 10–42.

41,252 native pairs and 1,160 Wasm pairs. Gameplay, freeze, damage, impact, trunk, arm and support ankle hashes matched within builds. In 353 native trials with changed leg metrics, returns over 190 mm/tick fell 29 → 3. Replant and fresh jab ticks matched. Largest increase 154.9 → 157.4 mm, 01 P1 at +4.24 m Z, 1.33 m, idle 24, Right 17 vs Left + Far + Kick −2. Peak over 10,192 quarter-tick samples stayed 55.8 mm.

3,321 unfrozen CPU-skinned samples. Lower trousers crossing opposing shoes 884 → 875, trousers 2,094 → 2,087, exposed skin 855 → 859. Four new crossings near the elbow at 34. Recheck 01 P2 at 1.05 m, idle 58, Right + Near 16 vs Left + Far + Kick +2 before mirroring. Sampled triangles only. In 526 first body kick contacts, marker distances to striking leg and defender vertices still reached 47.8 and 61.0 mm. Reproduced the latter on 01 P2 at 1.17 m, idle 12, Right 9 vs Left + Kick +7, tick 23.

157 paired 60 Hz offscreen Metal runs with Kai texture. Compared 11,461 frame pairs. Inspected selected match, reverse, overhead and oblique frames on both rigs and sides from walk-in through recovery, including edges, guards, duck, close to long range, misses and interrupts. 78 late frames before and 12 after, none on isolated retries with matching pixels. Gavagan & Sayers figs. 3 and 5 for phase order only. Isolated Mac, web and compact Wasm builds passed. No live window, controller or browser playback.

## Push kick · December 15, 2026, 3:32 p.m. EST

Delay the support step after a high interruption while the rear shoe is airborne, if recoil is slow and the pivot has room. Both sides at 0.88 m, idle 53, Right + Near 10 vs Left + Low +3. On 01, support lift 52.3 → 0 mm at 34, hit 23, rear plant 46, fresh jab 50. On 02, 32.9 → 0 mm at 30, counter 18, plant 40, jab 51. Rejected holding both feet because rear landing slipped up to nine ticks.

43,168 native pairs and 1,451 Wasm pairs. Timing, damage, freeze and impact hashes matched within each platform. All 141 changed native trials retained first jab start, result and event tick, with damage matching to six decimals. In 3,525 unfrozen CPU-skinned frames from those trials, both soles above 5 mm fell 996 → 0. Worst lower sole 54.6 → 1.2 mm. Across 14,100 quarter ticks the lower sole proxy peaked at 1.9 mm. First quarter after freeze still moves the support ankle up to 53 mm around the ball. Other interruptions still float. Peak support knee travel rose 35 → 59 mm per tick on 02 at the +X edge, 0.93 m, idle 56, Right + Near 5 vs Right + Low +7.

Opposing shoe crossings 24 → 0. Support trousers crossing opposing trousers 190 → 172, one new. Replayed 16 new own-clothing crossings by part, including 01 at 0.88 m, shoe against support trousers through 36 instead of 35. Check 02 at 1.02 m, idle 40, Right 1 vs Left + Low +5 at 31. The 1.67 m edge overlap at 26 and 1.06 m duck marker 141 mm from the shoe at 17 persist. Sampled triangles only.

229 paired 60 Hz offscreen Metal runs with Kai texture. Compared 17,188 frame pairs and inspected selected match, reverse, overhead, oblique and low views on both rigs and sides through recovery. Walk-ins, close to long, guards, duck, misses, counters and edges included. 15 late frames before, six after. Project kick curves and Gavagan & Sayers for phase order only. Isolated Mac, web and compact Wasm builds passed. No live window, controller or browser playback.

## Short knee · December 15, 2026, 4:56 p.m. EST

When the opponent starts a body kick or inside trip, finish a short support shuffle early and ease the rear knee up as the lead foot lands. Both mirrors, Back + Low at 0. On 01 at 0.98 m, idle 40, Left + Near 1 vs Far −11 then Throw +2, peak knee travel 388 → 184 mm/tick, root 105 → 56. Miss 14, replant 30, fresh jab 32. On 02 at 1.05 m, idle 19 vs Near −10 then Kick +2, 385 → 168 mm, root 97 → 41. Counter 13, replant 39, jab 41.

116,048 native pairs and 4,703 Wasm pairs. Timing, damage, freeze, impact and active/return joint hashes matched within each platform. In 3,459 changed native trials, peaks over 210 mm fell 2,870 → 0. Replant and fresh jab ticks matched. Across 152,196 startup quarter ticks, peak knee step 140 → 66 mm. Support ankle peak rose 17.5 → 38.1 mm/tick on 02 P2 at 0.90 m, idle 39, Left 1 vs Right + Far −6 then Kick +2 before mirroring.

62,262 CPU-skinned samples at 0–17. Opposing trouser crossings 8,244 → 8,158, shoe against own support trousers 167 → 143. No new sampled crossings. Support ball drift <0.001 mm at 6–10. In 1,163 contacts, marker distance to striking trouser vertices reached 57 mm and to defending skin, shirt or trouser vertices 103 mm. Recheck low-guard elbows. Longer steps still snap. 01 P2, 1.05 m, idle 55, Left + Near 2 vs Far −12 then Kick +2 before mirroring, 392 mm at 6. Rejected extending the shuffle to 90 mm after five new shoe crossings.

232 paired 60 Hz offscreen Metal runs with Kai texture. Only ticks 2–9 changed across 13,224 frame pairs. Inspected selected match, reverse, oblique and overhead frames on both rigs and sides through recovery, including walk-ins, close to long, guards, duck, misses, interrupts and edges. Two late frames before and 27 after, none on retries. Two baseline frames differed on a single-angle restart and matched in the original four-angle sequence. Project curves and Gavagan & Sayers for phase order only. Isolated Mac, web and compact Wasm built. No live window, controller or browser playback.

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

## Jab · December 15, 2026, 10:18 a.m. EST

On a crowded blocked 1–2–1, let the collarbone follow the opening elbow, guide it outward and ease the shoulder back. Both mirrors at 0.73 m, idle 1, forward 8 vs Guard +6, Jab/Cross/Jab 0/13/25. On 02 at 51, elbow step 124.6 → 86.9 mm, wrist turn 22.2° → 14.8°, shoulder step 46.3 → 51.5 mm. Block/fresh jab stayed 47/65 on 02 and 41/59 on 01. Both forefeet drifted <0.01 mm through recovery. At −4.18 m Z, 02 P1, 0.98 m, idle 12, Right 4 vs Left + Guard +8 then Jab 61, elbow step at 52 fell 92 → 68 mm.

41,044 native pairs and 1,575 Wasm pairs. Timing, outcomes, damage, freeze, impact and trunk/leg hashes matched within builds. Fresh jab ticks agreed across builds despite raw hash differences. Among 17,614 blocked finishers with moving returns, peaks >90 mm fell 827 → 82. Only 02 changed in sampled metrics. Peak shoulder travel rose >10 mm in 291 trials. At 0.87 m, idle 48, Right + Far 15 vs Left + Near + Guard −7, inspect 51 (20 → 40 mm). In 56,940 quarter-tick samples, peak shoulder step fell 24.4 → 15.5 mm after rejecting a 46 mm snap.

19,948 CPU-skinned samples. Forearm/hand crossing torso shirt 7,633 → 7,531, none new. Sampled triangles only. At 0.73 m the elbow still folds to 171° at 47–50 and the forearm clips the shirt again at 58. Hand–sleeve crossings persist. Wan & Liu for trunk rotation only.

142 paired 60 Hz offscreen Metal replays, 12,030 frame pairs. Inspected selected match, reverse, overhead and oblique frames on both physiques and sides through recovery, including walk-ins, edges, close to long, guards, duck, misses and interruptions. One late baseline frame, none on retry or after. Eight early pixel differences disappeared when both runs started with the same replay. Mac, web and compact Wasm rebuilt. No live window, pad or browser playback.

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

## Lead hook · December 15, 2026, 11:15 p.m. EST

A close block held the whole attacker in place while the move clock advanced. The next unfrozen pose caught up all at once. Constrain the fist at the obstruction, solve the elbow from the moving shoulder and limit how fast the upper arm and forearm change direction. The hook has no automatic step. Hips and chest turn over the planted lead foot, and the turn and pivot recover from the contact phase. The defender’s lean and twist now use the horizontal strike path and contact offset. Ordinary hitstop changed from seven ticks to three. Startup, active and recovery windows, block and KO freeze are unchanged. The bounded rotation and recoil are approximations.

Reproduce at 0.72 m from rest, back + jab on tick 1 against held standing guard. Both mirrors, 01/02 respectively, block on ticks 13/15. At 17/19, shoulder displacement decreased from 10.60/12.10 cm to 0.86/1.00 cm. Maximum displacement of a skinned vertex within 13 cm of the bind shoulder on those ticks fell from 12.39/14.58 cm to 1.00/1.18 cm. At 0.86 m against idle, 01 landed at 14 for 29.1 and 02 at 15 for 27.2. Across the first seven moving ticks after 01 hit, peak lateral head travel rose from 1.89 to 6.17 cm and backward travel fell from 13.91 to 3.14 cm. Neither attacker advanced before contact. The nearest vertices to the marker were within 6.2 mm on the study hits. On advancing blocks at 1.22 m, defender vertices were up to 22.5 mm away. Vertex distances do not establish triangle clearance.

Compared 1,296 native runs on both sides and rigs from 0.62–1.28 m, waiting 0, 17 or 63 ticks before striking. All 288 stationary and advancing guard tests blocked or missed. 78 first results changed, including 52 hits becoming misses and six misses becoming hits. Timing and damage changed too. 01 still misses at 0.86 m after 63 idle ticks. An interrupted arm still moved up to 14.2 cm at the elbow in one tick. Arm and leg segment error remained below 0.01 mm.

Ran the packaged Unreal game in real time and separately inspected 60 Hz Metal frame sequences through recovery at several angles, including both builds, blocks and a miss. Interruptions and mirrored slots were checked in simulation. Try `-FightStudy=4 -FightGuard -FightGap=0.72 -FightSwap -FightOrbit=20` for the 02 block. Some neck and sleeve bunching remains. No physical controller check. [Quick Hook reference](https://www.youtube.com/watch?v=ig-BOwYRU0s&t=156s) and [Okizeme move data](https://okizeme.gg/database/steve?page=2) informed the motion review.
