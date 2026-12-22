# Who can act in Combate?

Give a behavior its own state when it changes what the player can do, what can interrupt them or how they recover. Keep the move, the guard and the movement direction separate. A fighter can step sideways while guarding, then lose the ability to steer without losing all sideways momentum.

## 1. Current simulation · Who handles the input?

Both players send input at 60 Hz. The [shared fight loop](../engine/Fight.cpp) reads commands before checking hitstop. A frozen tick can remember a button press even though neither fighter advances.

```mermaid
flowchart TD
    Input[Read both players and buffer attacks] --> Freeze{Hitstop?}
    Freeze -->|Yes| Pause[Count down and end tick]
    Freeze -->|No| Ground[Check eligible rolls and pins]
    Ground --> Pin{Pin active?}
    Pin -->|Yes| Grapple[Resolve pin and end tick]
    Pin -->|No| Tie[Resolve any clinch or throw]
    Tie --> Start[Check each fighter's action and guard]
    Start --> Motion[Advance bodies and solve poses]
    Motion --> Contact[Check both fighters for contact]
    Contact --> Result[Apply impacts and interruptions]
    Result --> Timers[Advance timers and expire moves]
```

This shows a live round. The motion and contact steps run up to four times per advancing tick. An active hold controls both fighters and skips ordinary strike checks. On the ground, a valid roll beats a simultaneous pin attempt. See [ground input and pins](../engine/Fall.cpp) and [the move and timing definitions](../engine/Fight.hpp).

**A phase alone cannot tell you who can act.** In a clinch at 0.80 m, both fighters reported `Free` on tick 14 while `tie.owner` identified P1 as the holder. The [HUD](../engine/Hud.cpp) checks the shared hold and displays `Held`. A debugger answering “can I jab?” needs both pieces of information.

## 2. Current standing attacks · What can interrupt a move?

Each strike has a move ID and shares these phases. This view follows the attacker through a single strike or linked punch. A hit or block is an event. It can change either fighter's options while the attack still has recovery left.

```mermaid
stateDiagram-v2
    Ready --> Windup : Legal attack
    state Attacking {
        Windup --> Live : Startup ends
        Live --> Return : Active window ends
        Return --> Windup : Valid punch link
    }
    Return --> Ready : Recovery ends
    Attacking --> Stunned : Interrupted by hit
    Stunned --> Ready : Stun ends
    Ready --> Guard : Hold guard
    Guard --> Ready : Release
    Guard --> Windup : Start legal attack
    Guard --> Blockstun : Block strike
    Blockstun --> Guard : Timer ends, still holding
    Blockstun --> Ready : Timer ends, released
    Guard --> Stunned : Guard fails
```

These are gameplay descriptions. The [fighter model](../engine/Fight.hpp) derives `Windup`, `Live` and `Return` from the move's age. Guard and blockstun share `Shield`. A linked punch can start from a valid contact with a queued follow-up, even before recovery finishes. An idle fighter can also be stunned. Falls, grabs and stoppages leave this standing example.

## 3. Measured exchange · When can I jab back?

Start at 1.40 m with the default P1 Grappler and P2 Striker. Tap Body kick on tick 1. Hold the chosen defense from tick 1 or tap Jab once. Numbers count input ticks from 1, including hitstop.

```mermaid
flowchart TD
    Kick[P1 starts body kick] --> Choice{P2 response}
    Choice -->|Tap Jab| Counter[12 · Jab interrupts kick]
    Choice -->|Hold Far| Miss[26 · Kick misses]
    Choice -->|Hold Guard + Far| Block[24 · Forearm blocks kick]
    Block --> Stop[25–27 · Hitstop]
    Stop --> Stun[28–40 · Blockstun]
    Stun --> Check{Jab still buffered on 41?}
    Check -->|Tapped on 35| Expired[No · Stay in guard]
    Check -->|Tapped on 36| Start[Yes · Jab starts on 41]
    Start --> Whiff[54 · Jab misses]
```

P2's phase reads `Shield` while moving, during blockstun and after it ends if Guard stays held. A fresh attack stays buffered for six advancing checks, including the press. Tick 35 uses its last check on 40. Tick 36 survives to 41. Starting the jab still leaves contact up to the simulation.

| P2 input from tick 1 | P1 Grappler kicks | P1 Striker kicks |
| --- | --- | --- |
| Stand still | Hit 23 | Hit 25 |
| Guard | Block 22 | Block 24 |
| Far | Miss 26 | Hit 24 |
| Near | Hit 22 | Miss 28 |
| Guard + Far | Block 24 | Block 24 |
| Tap Jab | Counter 12 | Counter 10 |

These are results from the shared C++ simulation on December 19, 2026. Swapping the attacker to P2 and reversing Near and Far reproduced these outcomes and ticks for each build. A sidestep has no guaranteed evasion. These checks measure decisions and timing only.

<details>
<summary>Replay the one-tick difference from the repository root</summary>

Run `make debug` first. The two trials hold Guard and Far throughout and add Jab for one tick. At input tick 41 the debug frame is 38 because hitstop consumed three ticks.

```sh
for before in 34 35; do
    dist/combate-debug exec "/tp gap 1.40; /input p1 kick; /input p2 guard+far $before; /tick step $before; /input p2 guard+far+jab; /tick step 1; /input p2 guard+far 30; /tick step $((40-before)); /state; /tick step 13; /state"
done
```

</details>

## 4. Proposed design · Where should each rule live?

Keep the shared C++ simulation in charge. Use a hierarchy for mutually exclusive decisions and separate controls for things that can happen together. Each box below represents a responsibility.

```mermaid
flowchart TD
    Fight[Round and hitstop] --> Shared[Shared control]
    Fight --> Solo[Per fighter]
    Shared --> Hold[Clinch, throw or pin]
    Hold -->|Limits both players| Rules{Which actions are legal?}
    Solo --> Body[Standing, falling, grounded or rising]
    Body --> Rules
    Solo --> Limits[Injury, stun and recovery]
    Limits --> Rules
    Rules --> Attack[Move and attack phase]
    Rules --> Guard[Guard and posture]
    Rules --> Step[Footwork intent]
    Attack --> Solve[Support, motion and contact]
    Guard --> Solve
    Step --> Solve
    Solve --> Effect[Hit, block, miss or grip]
```

Feed the result back into the next decision. A block can temporarily lock attacks and steering. A grip changes which player controls the exchange. Neither event should reset the fighter's pose or discard momentum.

**First change to try.** Trace the existing decisions before moving any rules. For each request, record the input tick, fighter, action, reason for waiting or rejection, and the tick it starts or expires. Start with the two jab timings above. A state label like `Shield` should never be the only explanation for a rejected input.

**When to expand.** Move one decision at a time into a shared rule if the simulator, training tools or AI disagree. Replay both fighters on both sides. Compare interruptions, first legal inputs, impacts and positions. Review physical continuity separately in [motion review](../MOTION_REVIEW.md). Keep these diagrams beside the rules they describe and update them when a transition changes.

Epic documents [hierarchical state selection](https://dev.epicgames.com/documentation/en-us/unreal-engine/overview-of-state-tree-in-unreal-engine) and [animation state machines](https://dev.epicgames.com/documentation/en-us/unreal-engine/state-machines-in-unreal-engine) as different tools. Combate already [builds the shared simulation into Unreal](../unreal/Source/FightClub/Private/FightSimulation.cpp). Unreal can visualize decisions without duplicating combat rules.
