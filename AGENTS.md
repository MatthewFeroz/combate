# Combate

Call the game and project **Combate** in every conversation, document, and interface.

## Simulation first

Treat Combate as a combat simulation, not an arcade game. Physical credibility takes priority over making a move land, matching another game's frame data or producing a dramatic pose. The goal is to surpass UFC and other fighting games on movement, contact and balance.

## Verify gameplay changes before packaging

1. Start with the smallest C++ test that reproduces the problem. For a case in a scenario pack, run `./combate scan --suite none --pack PACK --mirrors --case CASE --json` locally. Repeat `--case` for both player slots and nearby controls. Hold inputs constant and compare the same measurements before and after each change. A scan checks the simulation without recording a replay.
2. Once the focused test passes, run `./combate verify-move MOVE --mirrors` in memory. Check both fighters, blocks, misses and interruptions. If the result depends on motion or contact, inspect the relevant saved poses at game speed and around impact and recovery. Reuse matching captures and the installed game for fitted checks.
3. Report the measured result and remaining gaps as soon as the focused checks finish. Batch full regressions, Unreal builds and frame-guide media updates for the finished change set. Keep Resolve, clip exports and Mac packaging out of routine verification unless Matthew explicitly requests them.

## Parallel by default

- At the start of each task, identify dependencies and launch independent work together. Use as many productive parallel workers as the available CPU, memory, tools and approved budget support. Run independent commands, builds and checks concurrently. Serialize only genuine dependencies or access to a shared resource.
- Give each worker the goal, exact checkout and source state, relevant decisions and constraints, reproduction inputs, ownership boundary, verification method and done condition. Share necessary context, never secrets. Require direct observations, remaining gaps and cleanup of its own temporary work.
- Assign one writer per file or shared output. Isolate competing builds and probes, preserving uncommitted work. The main agent owns implementation, design decisions, integration and final verification. Keep progressing while workers run, then reproduce consequential findings and check the combined build.

- The coordinator starts independent GPT-6.3 Astra delegates together for useful review questions. Give each a move or a specific question and a separate output path. Keep one writer for the queue and one owner of the Boat pool. T3 runs the agents. Boat runs the simulations and CPU previews. Never copy agent credentials to workers.
- For multiple moves from one source snapshot in Matthew’s authorized checkout, use `./combate review NEW_DIR short-knee cross jab --mirrors --all-angles --boat`. Review the private kit and available capacity with `--dry-run` first. Share the per-move results listed in `review.json` with the delegates. Reuse existing results. If Boat has no included capacity, report it and keep the local fallback to small batches. Never change billing. Omit `--boat` in other checkouts.
- For an older or isolated source tree, use the prepared checkout’s `./combate render --bundle NEW.tgz --source CHECKOUT`, extract privately into a fresh directory and run the same local review there. Keep the simulation, fighter rigs and replay decoder together. Never use a different revision’s decoder to judge a capture.

## Fast iteration

For larger C++ batches in Matthew’s checkout, use the approved private Boat Linux workers. Start with `./combate boat files` to see the inputs and `./combate boat scan --drill NAME --mirrors --json` for fast measurements. Record verified exchanges with `./combate boat test FOLDER` and the same selection. For repeated runs, open a warm pool with `./combate boat start` and release it with `./combate boat stop`. If you used Boat, check `./combate boat status` before handing off. If the workers are unavailable, report that before putting a heavy workload on this Mac. For other checkouts without remote authorization, `./combate scan` and `./combate test` run locally. See [the agent commands](combat/CLI.md).

Use Python 3.15 when available and the selected interpreter for child scripts. Keep simulations and measurement in C++. Use the installed game for short playback and fitted inspection. Check for source differences with `./combate doctor` before treating an installed result as evidence for the checkout.

To keep builds and checks out of the way of other work, use `nice -n 15` alone. Do not wrap them in `taskpolicy -b` or set `COMBATE_NATIVE_JOBS=1`. Together they slowed a cold `./combate verify-move` from 2 to 22 seconds.

Reserve Mac packaging for a batch of changes ready for playtesting or release, or for an explicit request from Matthew. For those builds, proceed without asking when a reproduced gameplay or presentation problem needs new executable code, the relevant Linux replays pass on both fighters, slots and mirrors, and the Mac has spare capacity. Run `./combate build-check --run FOLDER --fix NAME` first. Wait for nominal thermal state, normal memory pressure, light load and no active game or Unreal build. Keep one low-priority two-job package at a time. Skip builds for small tuning, tools or docs. Check the candidate at game speed before switching the shortcuts.

## CPU previews and Fight Studio

Use CPU previews first for motion, contact, animation and game feel. Record with `./combate verify-move MOVE --record NEW_DIR --mirrors --all-angles`. Play `NEW_DIR/preview/index.html` at game speed and inspect the sheet and event ticks. For changes, repeat with `--before BASE_DIR`. Every selected trial is verified. Only the first is rendered unless you request `--all-captures`. Use `./combate render CAPTURE.cmb --output NEW_DIR --all-angles` for a specific case. CPU face, clothing and skinning are approximate. Use Unreal for final fitted, facial, audio and gameplay acceptance.

- **One focused track per thread:** Keep move biomechanics, cloth/gi tailoring, and unrelated engine fixes in separate threads/worktrees. Do not mix multiple heavy tracks into one long-running thread.
- **Orient first:** Run `./combate doctor` before trusting any running window or Desktop build. For parallel feature work, isolate your branch with `./combate workspace start --snapshot <base> <branch>` (and `./combate workspace test` / `combine`) instead of editing another agent’s active checkout.
- **Try move numbers before editing them:** `./combate moves` lists each strike, its values and allowed ranges. `./combate verify-move jab --mirrors --set startup=13 recovery=8 --json` tests an edit in memory in about a second and returns `[shipped, edited]` pairs for every matchup. Add `--record DIR` for captures that open in the Fight Studio move editor with the edit loaded. `--write` changes `engine/Fight.hpp` only if every trial passes. Tell Matthew before changing how a move plays.
- Use `verify-move MOVE --mirrors` for exact jump ticks in memory. Add `--record DIR --metrics-only` for verified replays and per-tick traces. Use `--before DIR` for deltas. Avoid one-off scripts for metrics the CLI already reports.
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

When preparing a PR, refresh the measured cards, Unreal stills and matching replay clips once for all new or changed moves, strings, clinch finishes and ground actions. Include them in that PR. Follow [the guide checks](CONTRIBUTING.md#frame-guide), run `make check-frame-data` and watch the affected clips for each eligible fighter. After the move merges, refresh [GitHub Pages](https://matthewferoz.github.io/combate/) with `make publish-frame-data` from the updated playable branch. This repository is public. Keep personal portraits, credentials, private reviews and local captures out of Git. Publish only the checked guide and its referenced media to the `gh-pages` branch.
