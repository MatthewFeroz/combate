# Combate ideas

## Fighter finite state machines · December 19, 2026

[Combat flowcharts](COMBAT_FLOW.md) trace the current rules, a guarded sidestep and a proposed way to organize fighter states.

**Proposal.** Give each fighter a finite state machine (FSM) with a distinct state for every move, block, sidestep and hit reaction. Make it clear which actions can start, interrupt or follow each other.

**What exists.** The [fighter model](../engine/Fight.hpp) stores the current move. The [simulation](../engine/Fight.cpp) derives its phase from timing and fighter conditions. A jab goes through windup, active frames and recovery. A clean hit can put the defender in `Stunned`. Holding guard and absorbing a blocked strike both show `Shield`, with a separate timer for blockstun. Sidesteps use lateral velocity, and the impact determines how much the body recoils and twists.

**Design question.** Which actions need their own transition rules? In training at 1.57 m, holding Guard and Far for 12 ticks moved the two fighters about 22 cm and 19 cm sideways in separate trials. Both stayed in `Shield` for all 12 ticks on either side. Keep guard and footwork independent so a fighter can do both. Start with a guarded sidestep interrupted by a hit. Define when movement and attacks become available again while preserving momentum and foot support.
