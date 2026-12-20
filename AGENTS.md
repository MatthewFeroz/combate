# Simulation first

Treat Combate as a combat simulation, not an arcade game. Physical credibility takes priority over making a move land, matching another game's frame data or producing a dramatic pose. The goal is to surpass UFC and other fighting games on movement, contact and balance.

## Parallel by default

- At the start of each task, identify dependencies and launch independent work together. Use as many productive parallel workers as the available CPU, memory, tools and approved budget support. Run independent commands, builds and checks concurrently. Serialize only genuine dependencies or access to a shared resource.
- Give each worker the goal, exact checkout and source state, relevant decisions and constraints, reproduction inputs, ownership boundary, verification method and done condition. Share necessary context, never secrets. Require direct observations, remaining gaps and cleanup of its own temporary work.
- Assign one writer per file or shared output. Isolate competing builds and probes, preserving uncommitted work. The main agent owns implementation, design decisions, integration and final verification. Keep progressing while workers run, then reproduce consequential findings and check the combined build.

- The coordinator starts independent GPT-6.3 Astra delegates together for useful review questions. Give each a move or a specific question and a separate output path. Keep one writer for the queue and one owner of the Boat pool. T3 runs the agents. Boat runs the simulations and CPU previews. Never copy agent credentials to workers.
- For multiple moves from one source snapshot in Matthew’s authorized checkout, use `./combate review NEW_DIR short-knee cross jab --mirrors --all-angles --boat`. Review the private kit and available capacity with `--dry-run` first. Share the per-move results listed in `review.json` with the delegates. Reuse existing results. If Boat has no included capacity, report it and keep the local fallback to small batches. Never change billing. Omit `--boat` in other checkouts.
- For an older or isolated source tree, use the prepared checkout’s `./combate render --bundle NEW.tgz --source CHECKOUT`, extract privately into a fresh directory and run the same local review there. Keep the simulation, fighter rigs and replay decoder together. Never use a different revision’s decoder to judge a capture.

## Fast iteration

In Matthew’s checkout, use the approved private Boat Linux workers for C++ trials. Start with `./combate boat files` to see the inputs and `./combate boat scan --drill NAME --mirrors --json` for fast measurements. Record verified exchanges with `./combate boat test FOLDER` and the same selection. For repeated runs, open a warm pool with `./combate boat start` and release it with `./combate boat stop`. Check `./combate boat status` before handing off. If the workers are unavailable, report that before putting a heavy workload on this Mac. For other checkouts without remote authorization, `./combate scan` and `./combate test` run locally. See [the agent commands](combat/CLI.md).

Use Python 3.15 when available and the selected interpreter for child scripts. Keep simulations and measurement in C++. Use the installed game for short playback and fitted inspection. Check for source differences with `./combate doctor` before treating an installed result as evidence for the checkout.

Batch changes before building on Matthew’s Mac. Use the installed game for recorded poses. Rebuild without asking when a reproduced gameplay or presentation problem needs new executable code, the relevant Linux replays pass on both fighters, slots and mirrors, and the Mac has spare capacity. Run `./combate build-check --run FOLDER --fix NAME` first. Wait for nominal thermal state, normal memory pressure, light load and no active game or Unreal build. Keep one low-priority two-job package at a time. Skip builds for small tuning, tools or docs. Check the candidate at game speed before switching the shortcuts.

## CPU previews and Fight Studio

Use CPU previews first for motion, contact, animation and game feel. Record with `./combate verify-move MOVE --record NEW_DIR --mirrors --all-angles`. Play `NEW_DIR/preview/index.html` at game speed and inspect the sheet and event ticks. For changes, repeat with `--before BASE_DIR`. Every selected trial is verified. Only the first is rendered unless you request `--all-captures`. Use `./combate render CAPTURE.cmb --output NEW_DIR --all-angles` for a specific case. CPU face, clothing and skinning are approximate. Use Unreal for final fitted, facial, audio and gameplay acceptance.

- **One focused track per thread:** Keep move biomechanics, cloth/gi tailoring, and unrelated engine fixes in separate threads/worktrees. Do not mix multiple heavy tracks into one long-running thread.
- **Orient first:** Run `./combate doctor` before trusting any running window or Desktop build. For parallel feature work, isolate your branch with `./combate workspace start --snapshot <base> <branch>` (and `./combate workspace test` / `combine`) instead of editing another agent’s active checkout.
- **Fast inner loop (~1–2 s, no Boat sweeps):** For a numeric probe use `./combate verify-move <move>` (add `--record DIR` to pinpoint exact ticks of joint jumps >= 65 mm/tick, and `--before DIR` for before/after deltas). Do **not** write one-off C++/Python measurement scripts in `/tmp` for metrics `verify-move` already reports.
- **Sub-second fitted checks & single-pass visual sheet:** When iterating on fitted surfaces, start a warm resident worker once with `./combate inspect-server start --editor` (makes `./combate inspect` run in `< 1 s` instead of 11 s; stop with `./combate inspect-server stop` when done). For visual + fitted checks, run `./combate verify-move <move> --fit DIR --editor` (or `./combate inspect <cmb> --output DIR --frames DIR/frames --frame-ticks 0,8,14,22 --editor`) to export fitted CSVs, sparse keyframe PNGs, and a single `contact-sheet.png` in **one** Unreal launch instead of two cold boots.
- **Cap iterations & gate heavy suites to the end:** Do **not** run 6 MB Boat sweeps, 48-capture Unreal batch inspections, or 2,456-trial `boat check` / `--suite all` suites on intermediate tweaks. Limit inner-loop tuning to **3–4 focused iterations** before reviewing in Fight Studio (`./combate replay <capture>`, **I** fitted surface, **F** next issue, **N** next event, **B** before/after resimulation), then run the broad Boat regression suite **once** as the final sign-off gate after `verify-move` is green.
- **Prove every fix with before/after Studio comparisons:** Compare `./combate verify-move <move> --before .build/before` and `./combate compare .build/before .build/after` across both fighters, slots and mirrors, and leave a clickable Fight Studio capture + `contact-sheet.png` ready for Matthew to inspect when handing off visual or combat changes.

## Simulation checks

- Start with support, mass, momentum and gravity. Carry position and velocity through impacts, releases and landings. Explain any intentional discontinuity.
- Respect each rig's anatomy. Keep the chain connected from the floor through the pelvis, rib cage, shoulder girdle, elbow, wrist and fingers. Preserve segment lengths and joint limits. Let unreachable targets miss.
- Use the same pose for collision and rendering. Fix the motion or constraint that fails, not just the camera, mesh, effects or hitbox. Check the deformed surface against contact points.
- Verify both builds and sides at full speed and on every consecutive frame from startup through contact, hitstop, release and recovery. Inspect multiple angles, including a miss, a block and an interruption when applicable. Check for joint flips, planted drift, penetration and unsupported weight.
- Read `MOTION_REVIEW.md`, check Git status and coordinate with active editors before changing motion. Preserve concurrent work. Report the reproduction, measured change, playback checks, approximations and remaining failures. Never present a timing curve or proxy as a validated physical model.

## Frame guide

Every new or changed move, string, clinch finish or ground action needs a measured card, an Unreal still and a matching replay clip in the same PR. Follow [the guide checks](CONTRIBUTING.md#frame-guide), run `make check-frame-data` and watch the affected clips for each eligible fighter. After the move merges, refresh [GitHub Pages](https://matthewferoz.github.io/fight-club-frame-data/) with `make publish-frame-data` from the updated playable branch. Only the guide and its fictional fighters' rendered media are public. Keep the game repository, source, portrait and Unreal assets private.
