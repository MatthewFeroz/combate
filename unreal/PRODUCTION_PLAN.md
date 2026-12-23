# Combate · From working port to playable showcase

December 15, 2026 · Proposed production plan

This proposal describes the earlier roster. The [playable build](README.md) uses the Grappler and Striker. Current contact and recovery results are in the [motion log](../MOTION_REVIEW.md).

**The first deliverable is one exchange worth playing over and over.** The Grappler and Striker meet at kicking distance. One steps in. A body kick lands, glances off a moving guard, misses a sidestep or gets interrupted. Either player can recover, counter, close into a clinch or leave. A successful throw leads to a contested rise. The player should be able to tell who has the advantage by watching how each fighter catches their weight.

Use the [studio research](DEVELOPMENT_PLAN.md) for direction. The quality bar from Virtua Fighter Crossroads is fluid, readable interaction while both players retain control. Its concept footage is a visual reference. The systems below are original proposals for Combate.

## First playable milestone

Record two versions of the same exchange with identical attacker inputs. In one, the defender has both feet set. In the other, the defender has just lifted a foot. Match the distance and facing at contact as closely as possible. The body kick should produce a credible difference in how the arms absorb contact, how far the torso turns and whether a recovery step is needed. Give the defender a chance to turn that step into a counter or a clinch. A clean sidestep should leave the kicker responsible for stopping their own rotation.

1. **Reproduce the current game.** Capture the full local source and asset manifest, including uncommitted files, the uploaded portrait texture, both rigs and the Unreal project. A checkout of the current remote commit alone omits local work. Coordinate with the hourly move task and pin each comparison to one unchanged snapshot. Verify the packaged roster, swaps and the Grappler's judo finishes first.
2. **Instrument the exchange.** Record the seed, starting transforms, per-tick inputs, actual foot contacts, estimated load, pelvis and trunk velocity, joint transforms, contact geometry, freeze, damage, balance and first actionable tick. Keep input at 60 Hz with four simulation slices per advancing tick. Reuse the same input tape in shared C++, Unreal and the web build. Compare gameplay events exactly and pose differences numerically. Preserve a failing tape when a discrepancy appears.
3. **Make weight visible.** Start with sole contact patches and a rig-specific estimate of segment mass. Use mass-center velocity, angular momentum, contact direction and available support to choose a brace, pivot, recovery step or loss of balance. Track the ground contribution to momentum. A moving body can travel outside its support area. Avoid snapping it back inside. Treat inferred load as a model to validate against movement footage.
4. **Make contact trustworthy.** Use the solved pose for both collision and rendering. Compare swept contact against the deformed triangles on both fighters. Check the support heel, hip turn, counterbalancing arm, covering hand, striking surface, recoil and replant. Let an unreachable target escape. Preserve residual motion through interruption and return to stance.
5. **Give control back.** At the first legal tick, branch into guard, jab, sidestep, clinch or disengagement. Check that each command gets a visible response and that waiting changes the tactical situation. Show the same exchange at full speed with the HUD and effects off before opening the frame meter.

### Start with these recorded cases

These are historical observations from the [motion log](../MOTION_REVIEW.md). Reproduce each before diagnosing it. Tick zero is the initiating command. Mirror directions after assigning sides.

| Case | Input tape to reconstruct | Question to settle |
| --- | --- | --- |
| Body kick | 01 as P2, 1.17 m, idle 12, Right 9 against Left + Kick at +7, inspect tick 23 | The reported marker was 61 mm from a sampled defender vertex. Does the nearest deformed triangle agree with the event? |
| Push kick | Both sides, 0.88 m, idle 53, Right + Near 10 against Left + Low at +3 | Does the supporting foot stay down until the other foot can accept weight without delaying replant or the next jab? |
| Short knee | 01 as P2, 1.05 m, idle 55, Left + Near 2, Back + Low at 0 against Far at −12 then Kick at +2 | Trace the reported 392 mm knee jump at tick 6 back to the first bad slice. Check that the fix keeps the shoes clear. |
| Crowded boxing | 0.73 m, idle 1, forward 8, jab/cross/jab at 0/13/25 against Guard at +6 | Inspect elbow fold and sleeve clipping, then counter. Compare block/next-jab ticks 41/59 for the Grappler and 47/65 for the Striker. |

## Delivery sequence

| Review | What Matthew can play | Work that can proceed alongside it |
| --- | --- | --- |
| 1 · Baseline | Rewind the two kick tapes, swap characters and inspect the first point of disagreement | Collect licensed reference footage, record audio needs and profile the packaged arena |
| 2 · Support | Feel how moving guard changes recovery, then try to counter with the existing boxing strings | Compare materials on the same frozen poses and tune the camera with the existing replays |
| 3 · Close range | Contest a clinch, force a release or turn the opponent, then play through the fall and recovery | Train the CPU on the legal choices and test defensive patterns with fixed seeds |
| 4 · Showcase | Play a full local or CPU match in the harbor with final sound, lighting, camera and character detail | Run independent hardware, replay, readability and performance checks |

Each review produces a playable candidate and a short list of regressions. Expand the move set after the fourth review. Estimate calendar time after the first review measures how long it takes to reproduce, fix and verify a failure.

## Where the depth comes from

| Playable increment | Decision for the player | Proof before expanding |
| --- | --- | --- |
| Distance and tempo | Commit to the kick, stop after the jab, delay the cross, angle off or step inside. Recoveries depend on stance and remaining momentum. | Test the earliest legal guard, jab and sidestep against each string. A failed entry must leave a punishable opening. |
| Hand fighting and clinch | Reuse direction and guard to brace, turn, make space or contest a grip. The Grappler can use a foot sweep or shoulder turn when the grip and loaded foot allow it. Give the Striker a distinct way to frame, turn out or make room for a short knee. | Both players can influence the exchange after entry. Test held guard plus repeated throw against early, delayed and aborted finishes. Flag any single input that covers every branch. |
| Fall and wake-up | Carry throw velocity into the floor. Roll away, brace and guard, delay the rise or contest a pin. The standing fighter chooses pressure, a pin attempt or a safe retreat. | Verify a hand, hip, knee or sole takes weight before the previous support releases. Test crowding at the boundary, escape timing and attacks on the first actionable tick. |
| Fatigue and accumulated damage | Repeated commitments change foot recovery, posture and grip endurance. Show fatigue through movement and breathing. Keep the existing injury rules legible. | Compare fresh and tired copies of the same tape. Retain useful defensive responses and check for endless stun, damage loops and inaccessible moves. |
| Opponent behavior | Build opponents around distance, recent habits and delayed visual cues. Let them overcommit, adapt, and make mistakes. | Replay identical seeds. Test jab pressure, crouch guard, low-kick repetition, retreat and pin escapes. Track timeouts, consecutive misses and which decisions actually win. |

Prototype each decision in the current controls. Add a command only when players can explain the new tradeoff and reliably counter it. Keep the clinch in the same camera and clock as standing combat.

## Unreal polish in parallel

- **Performance and anatomy.** Keep CPU deformation as the reference. Profile the packaged build before moving work to the GPU. Compare elbow, wrist, shoulder, hip, face and knee surfaces against the reference through every affected frame. Give the animator editable paired poses and licensed movement references for successful and failed attempts. Feed gameplay changes back into the shared solver.
- **Characters.** First fix visible silhouette breaks, grip penetration, collapsing sleeves, hairline, eye focus and the transition between skin and shirt. Then add separate skin, fabric, hair and footwear detail, load-dependent creases and restrained secondary motion. Review close, match and reverse views under the same light.
- **Stage and camera.** Anchor feet with contact shadows. Keep the harbor and reflections subordinate to silhouettes. Keep both fighters, hands and feet visible through turns, wall pressure, pins and round resets. Review with shake disabled and the HUD hidden.
- **Sound and feel.** Build distinct layers for sole friction, fabric, breath, guard, glancing contact, clean contact and floor impact. Drive timing and intensity from the same event used for gameplay. Blind-test what players hear. Test physical pads, disconnects, speakers and button-to-screen latency in the packaged app.

## How to use up to 128 agents

The lead agent owns design, implementation, integration and final playback. Use GPT-6.3 Astra for independent work. The configured ceiling is 128 simultaneous subagents. Actual useful concurrency depends on machine load and budget. The existing hourly pass stays the single coordinated writer for its assigned move until ownership changes.

**Start with eight independent reviewers** on reproduction, support, contact surfaces, anatomy, defender choices, input and replay, Unreal rendering, and sound and latency. Build each target once per snapshot. Share read-only inputs and captures. Give each worker a separate result directory. Run one owner for each shared build, GPU capture and hardware session. Keep performance measurements isolated from background load.

**Expand a candidate into 128 distinct review assignments** when it is ready for broad verification. Each assignment owns an entire scenario sweep. Feed repeated numerical trials to the test runner. Spend agent time on diagnosis, unusual outcomes and independent review.

| Dimension | Assignments |
| --- | --- |
| 8 exchange families | Footwork and boundaries, boxing strings, body and push kicks, low kicks and knees, clinch, throws, fall and wake-up, pins and round transitions |
| 4 attacker setups | Grappler P1, Grappler P2, Striker P1, Striker P2 |
| 4 review questions | Support and anatomy, surface contact and visual continuity, counterplay and timing, replay and platform agreement |

Eight families × four setups × four questions give 128 assignments. Within each, vary distance, approach, facing, timing, fatigue and defender action. Include success, defended attempt, miss and interruption where applicable. Start small, increase parallelism while throughput improves, and queue the remaining assignments when memory, build contention, rate limits or duplicated findings reduce useful output. Keep the exact reference snapshot in every report.

**Reusable worker brief**

> Review the assigned exchange, setup and question on the supplied immutable snapshot. Read the motion log and reproduce the input tape before interpreting it. Compare the baseline and candidate under the same inputs. Identify the first divergent slice and the earliest visible symptom. Return the exact reproduction, expected and observed behavior, measurement units, affected gameplay outcomes, evidence you inspected, what you could not verify and one nearby case that could disprove your diagnosis. Leave shared sources and outputs unchanged. Clean up your scratch work.

**Repeatable improvement cycle**

1. Select the highest-impact reproducible failure. Rank by loss of player control, incorrect outcomes, anatomical failures, frequency and visibility. Combine duplicate reports at the first shared cause.
2. The lead reproduces it, changes one cause and runs the targeted comparison. Separate intended balance changes from presentation fixes. Document any deliberate change in timing, reach or damage.
3. A fresh reviewer challenges the change on neighboring inputs and the opposite side. Reject improvements that hide the fault, move it to another joint or introduce unexplained outcomes.
4. Rebuild the integrated candidate. Inspect full-speed gameplay and every affected frame in match, reverse and overhead views. Update the motion log with before/after evidence, remaining failures and next assignment. Retain reusable tapes, remove temporary captures and keep the last passing build available.

## Proposed release criteria

| Area | Evidence required |
| --- | --- |
| Contact and motion | No unexplained hit through a guard, phantom block, limb inversion, planted slide, wake-up teleport or unsupported rise in the milestone tapes. Investigate sole drift over 5 mm per fixed plant and visible gaps over 10 mm at confirmed contact. These are review triggers, not measured human limits. Exclude deliberate pivots and compare the actual load-bearing point. |
| Responsiveness | At 30, 60 and 120 presentation updates per second, identical inputs produce the same contact, hitstop, injury, winner and first actionable tick. Rewind reproduces each outcome. Physical two-pad tests cover focus loss, reconnect and simultaneous actions. |
| Readability | Five players each judge 20 shuffled full-speed exchanges with sound, HUD and effects off. Target at least 90 correct calls out of 100 for hit, block, miss or interruption. Record confusion by outcome and test sound separately. |
| Performance | In a packaged 1080p Mac match, record ten minutes of repeated close exchanges. Target 99% of frame intervals at or below 16.67 ms. Report worst hitches, cold startup and input latency separately. Repeat critical cases on the companion web build and real landscape phone hardware. |
| Depth | Each major offensive choice has a reproducible answer and a cost when it fails. Playtesters can describe why a second attempt played out differently. Document any dominant strategy before adding content. |

The first review ends with a playable build, two matched input tapes, the largest remaining failure and a decision about the next change. Expand to the rest of the move list once the exchange is convincing under player control.
