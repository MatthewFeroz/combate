# Simulation first

Treat Combate as a combat simulation, not an arcade game. Physical credibility takes priority over making a move land, matching another game's frame data or producing a dramatic pose. The goal is to surpass UFC and other fighting games on movement, contact and balance.

## Parallel by default

- At the start of each task, identify dependencies and launch independent work together. Use as many productive parallel workers as the available CPU, memory, tools and approved budget support. Run independent commands, builds and checks concurrently. Serialize only genuine dependencies or access to a shared resource.
- Give each worker the goal, exact checkout and source state, relevant decisions and constraints, reproduction inputs, ownership boundary, verification method and done condition. Share necessary context, never secrets. Require direct observations, remaining gaps and cleanup of its own temporary work.
- Assign one writer per file or shared output. Isolate competing builds and probes, preserving uncommitted work. The main agent owns implementation, design decisions, integration and final verification. Keep progressing while workers run, then reproduce consequential findings and check the combined build.

## Fast iteration

In Matthew’s checkout, use the approved private Boat Linux workers for C++ trials. Start with `./combate boat files` to see the inputs and `./combate boat scan --drill NAME --mirrors --json` for fast measurements. Record verified exchanges with `./combate boat test FOLDER` and the same selection. For repeated runs, open a warm pool with `./combate boat start` and release it with `./combate boat stop`. Check `./combate boat status` before handing off. If the workers are unavailable, report that before putting a heavy workload on this Mac. For other checkouts without remote authorization, `./combate scan` and `./combate test` run locally. See [the agent commands](combat/CLI.md).

Use Python 3.15 when available and the selected interpreter for child scripts. Keep simulations and measurement in C++. Use the installed game for short playback and fitted inspection. Check for source differences with `./combate doctor` before treating an installed result as evidence for the checkout.

Batch changes before building on Matthew’s Mac. Use the installed game for recorded poses. Rebuild without asking when a reproduced gameplay or presentation problem needs new executable code, the relevant Linux replays pass on both fighters, slots and mirrors, and the Mac has spare capacity. Run `./combate build-check --run FOLDER --fix NAME` first. Wait for nominal thermal state, normal memory pressure, light load and no active game or Unreal build. Keep one low-priority two-job package at a time. Skip builds for small tuning, tools or docs. Check the candidate at game speed before switching the shortcuts.

## Simulation checks

- Start with support, mass, momentum and gravity. Carry position and velocity through impacts, releases and landings. Explain any intentional discontinuity.
- Respect each rig's anatomy. Keep the chain connected from the floor through the pelvis, rib cage, shoulder girdle, elbow, wrist and fingers. Preserve segment lengths and joint limits. Let unreachable targets miss.
- Use the same pose for collision and rendering. Fix the motion or constraint that fails, not just the camera, mesh, effects or hitbox. Check the deformed surface against contact points.
- Verify both builds and sides at full speed and on every consecutive frame from startup through contact, hitstop, release and recovery. Inspect multiple angles, including a miss, a block and an interruption when applicable. Check for joint flips, planted drift, penetration and unsupported weight.
- Read `MOTION_REVIEW.md`, check Git status and coordinate with active editors before changing motion. Preserve concurrent work. Report the reproduction, measured change, playback checks, approximations and remaining failures. Never present a timing curve or proxy as a validated physical model.

## Frame guide

Every new or changed move, string, clinch finish or ground action needs a measured card, an Unreal still and a matching replay clip in the same PR. Follow [the guide checks](CONTRIBUTING.md#frame-guide), run `make check-frame-data` and watch the affected clips for each eligible fighter. After the move merges, refresh [GitHub Pages](https://matthewferoz.github.io/fight-club-frame-data/) with `make publish-frame-data` from the updated playable branch. Only the guide and its fictional fighters' rendered media are public. Keep the game repository, source, portrait and Unreal assets private.
