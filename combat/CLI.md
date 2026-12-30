# Reproduce a fight in Combate

Use this checkout’s `./combate` from the project root. The launcher prefers Python 3.15 and falls back to Python 3.9 or later. Run `./combate doctor` to see the branch, game, fighter data, Desktop targets and installed source differences. The packaged game can run without an editor.

## Inspect move data and inputs locally

Run from the repository root with the two fighter rigs present.

```sh
make debug
dist/combate-debug move short-knee
dist/combate-debug history path/to/take.cmb > .build/input-history.csv
make test
```

`make .build/NAME` builds `tools/NAME.cpp`. A probe kept elsewhere can link `.build/libcombate.a` instead of compiling the simulation again.

The debugger reads the same move definitions as the simulation. `make move-data` refreshes [the JSON export](../assets/moves.json) after a change. Its timings are base values. Fighter delays, injuries and linked punches can change them. Use the [frame guide](../frame-data/index.html) for measured interactions.

Try a strike edit without changing the source:

```sh
./combate moves
./combate verify-move jab --mirrors --set startup=13 recovery=8 power=105
./combate verify-move jab --mirrors --set startup=13 --json
./combate verify-move jab --mirrors --set startup=13 --record .build/slower-jab
./combate verify-move jab --mirrors --set startup=13 --write
```

`moves` lists the values and ranges `--set` accepts. Values are the grappler's frames and a percent of the current power, so writing `power=110` twice raises it twice. The result compares the shipped move with the edit for each matchup. In JSON, `edit.results` holds `[shipped, edited]` pairs, with `null` when nothing lands or a guard fails to block. `shipped` and `summary` hold the joint measurements. The command exits with 1 if the edit breaks an expected outcome, and `--write` then leaves the source alone. `--write` always includes the mirror matchups, and refuses if the simulation changed during the run. After a write, run `make move-data`.

To compare a few settings in one pass, run `./combate verify-move jab --mirrors --variant startup=10 --variant startup=11 --variant startup=11 recovery=10`. Each set of values starts from the shipped move. The baseline runs once. With `--json`, each entry in `variants` includes its full settings, measurements, jumps and matchup results. A failed expectation in any variant sets exit code 1. This in-memory comparison never writes a move or records a replay. Use `--set` with the chosen values for a recorded check.

Recorded edits open in the Fight Studio move editor with `./combate replay FILE`, then **T**. To go the other way, choose **Save** in the editor. `./combate moves` shows the saved edits and `./combate moves --write` puts them in the source. Use `--instance NAME` or `--app PATH` for another copy of the game.

History decodes the saved exchange without resimulating it. Each input tick has a row for each player. The raw mask keeps analog pressure. Pressed and released masks contain digital edges, including attack restarts at the training loop boundary. Read them alongside the frame number, move, phase, remaining buffer and footwork burst. During hitstop, input ticks can advance while the fight frame stays fixed. Use the [playtest checker](../unreal/playtest/README.md) for exact replay comparisons.

## Save what went wrong

1. Press **Tab** during play, or pause and choose **Watch replay** to save and open it together. The game keeps up to 600 ticks, including hitstop, inputs and both fighters’ original states. The last completed round is available through the result and countdown.
2. Choose **Replays** on the title, or press **F7** in Fight Studio, to open the latest one. **[** and **]** browse saves. Use **I** for the fitted inspector, **F** for the next issue, **N** for the next combat event and **M** to return to the bookmark.
3. Play at normal speed first. **Space** pauses, **X** toggles quarter speed, comma and period step. Use **A/D** to orbit, **W/S** to tilt, **Q/Z** for camera height and **−/=** for zoom. Mouse bindings are drag to orbit, right-drag to pan and scroll to zoom. **V** hides marks, **C** includes clothing folds, **R** resets the view. **B** switches between the original and the same inputs run again under the current settings.

```sh
./combate captures
./combate replay latest
./combate replay latest --resimulate --tick 15
./combate inspect latest --output .build/first-look
./combate triage .build/first-look
```

A recorded exchange needs the same fighter measurements. Its preview can diverge when movement, damage or settings change. Report the build, which playback you saw, the tick, the affected body parts and a camera angle. Capture files stay on this computer.

## Check CPU throw defense

```sh
./combate spar
./combate spar --seed 6374 --samples 96 --csv
./combate scan --suite none --bots 16 --seed 3721 --mirrors
./combate --no-upload test .build/solo-check --suite none --pack combat/packs/grappling.json --bots 16 --seed 3721 --mirrors -j 1
```

`spar` starts at 80 cm and tests a clinch into a hip throw or knee, and a direct Sasae, against the CPU. The attacker tries to pin at the first opportunity. Each seed runs 12 trials across the two moves, both player slots and four lineups. The default 24 seeds give 288 trials. Reusing a seed pairs related trials, including mirrored inputs.

Divide CPU breaks by catches to measure escapes from secured grips. A contest means both players reached before a grip settled. An interruption or a miss also precedes a catch. The CSV uses 60 Hz ticks starting at one, with zero for an absent event. Subtract `catch_tick` from `break_tick` only on `cpu-break` rows. A pin counts when control settles, before the bridge contest.

Use `scan` to see both CPUs fight from normal starting distance. Use `test` to record and verify those exchanges in a fresh folder. The quick throw measurements do not create captures or upload history.

## Launch separate games

```sh
./combate play --instance left --drill push-meet --fighter striker --slot 2 --mirror --loop
./combate play --instance right --drill push-head --loop
./combate captures --instance left
./combate replay latest --instance left
```

Run games from different terminals. A name locks its own settings, saves and captures until exit. Without a name, the launcher uses temporary settings and the shared capture library. Add `--dry-run` to print the launch command. Use `--app /path/to/Combate.app` to test a candidate. `--sample` explicitly chooses the older pinned sample. The default always follows `dist/Current`.

## Review moves in parallel

Start independent T3 delegates together. Assign one review question or move per agent. One coordinator runs the batch for a fixed simulation and shares the per-move players, sheets and reports listed in `review.json`. Only the coordinator manages the private worker pool. Use fresh directories for different revisions. Stop and investigate a source mismatch or a failed trial.

```sh
./combate review .build/local short-knee cross --mirrors --all-angles
./combate review .build/team short-knee cross jab lead-hook --mirrors --all-angles --boat --dry-run
./combate review .build/team short-knee cross jab lead-hook --mirrors --all-angles --boat
```

Local review runs up to two moves at once. In an authorized checkout, `--boat` reuses the open private pool or requests up to eight included five-minute workers, bounded by distinct moves, available slots, start limits and remaining compute including the trial cap. Lower the ceiling with `--workers N`. If the preflight cannot find capacity it announces the reason and runs locally. A failure after provisioning starts is reported directly. Use `boat render` to require Linux workers with no local fallback and a 30-minute temporary reservation. For longer runs, start a warm pool first and stop it after use. Check `./combate boat status` before handoff.

A dry run checks the catalog and shows the planned backend, concurrency and potential upload list without starting machines or sending files. The CLI runs the computation. T3 manages the agent threads independently.

## Render a recorded fight on the CPU

Run these commands from the project root. The preview uses Python and a C++20 compiler on macOS or Linux. Playback is local, with no server, display, Unreal installation or GPU needed to generate frames.

```sh
./combate verify-move lead-hook --all-angles --mirrors --record .build/hook-1
./combate verify-move lead-hook --all-angles --mirrors --record .build/hook-2 --before .build/hook-1
./combate render .build/hook-1/part-1/move-lead-hook-open-0-12-p1.cmb --output .build/detail --camera -25 14 --ticks 10,11,12,13,14 --width 1280
```

Open `preview/index.html` in the recording folder. Space plays or pauses, arrows step through the selected ticks, and Next event jumps to a simulation event. Cyan marks the recorded contact point. Orange marks sampled intersections between the two fighters. The sheet follows the tick order in `report.json`, with a row per angle when all four are selected. For a single view, read left to right and then down. Keep the frame directories beside the player. An earlier render passed to `--before` must stay in place for synchronized playback.

With matching private models, `verify-move MOVE --record DIR` produces a CPU preview by default. A bare check stays in memory and reports the largest joint jump per trial at or above `--jump-threshold` (default 65 mm per tick). It includes the exact tick, player, joint, shoulder and pelvis travel. The replay marker separately tracks elbow and knee motion. Use `--metrics-only` to skip previews while recording. JSON and quick numeric workflows can request a preview explicitly with `--render` or `--all-angles`. These flags require matching models. Otherwise an unavailable model produces a warning on a normal recording. The sheet prioritizes the first hit with hitstop and samples recoil five and thirteen ticks after release, when available.

The verifier checks every selected case and renders the first case in full. Add `--all-captures` to render every case into its own folder, or use `combate render` on a particular saved .cmb. Each render needs a fresh output directory. With `--render` and no `--record`, the verifier prints the new path under `.build/previews`. A simulation PASS describes the trial expectations only.

Use `./combate verify-move jab --mirrors --focus-jump --all-angles --record .build/jab-jump` to preview the largest reported joint movement. For several moves, add `--focus-jump` to `./combate review`. The player button goes to that tick. The sheet includes the preceding and following ticks when available. Every selected trial is still verified. If no jump reaches the threshold, the first trial plays without a jump button. With `--before`, the previous preview fixes the matchup so the two sides stay comparable even when the rankings change. A large displacement alone does not establish a movement defect.

The renderer reads the recorded fight states, calls the shared display pose, skinning palette and surface intersection code, and rasterizes the exported triangles with a depth buffer. It approximates the MetaHuman corrective bones, eyelids, jaw, arm fit, planted feet and cloth. It omits hair, production lighting and material effects. The crossing span is a width, not penetration depth. Check ambiguous contact, timing, clothing and expressions in the actual game before accepting a gameplay change.

### Compare the same ticks with Unreal

```sh
./combate inspect .build/hook-1/part-1/move-lead-hook-open-0-12-p1.cmb --output .build/hook-reference --garment-poses
./combate render .build/hook-1/part-1/move-lead-hook-open-0-12-p1.cmb --output .build/checked --reference .build/hook-reference
```

The reference must have a recorded-mode summary with the identical .cmb SHA-256. The comparison reports sole-height differences and ticks with any crossing between fighters. It does not require identical body regions or crossing spans. If garment matrices are available, `gear-errors.csv` compares the CPU approximation with the exported rest vertices skinned by Unreal's recorded bone transforms, before procedural drape. These are estimates of vertex position error. The reference data never drives the rendered poses.

### Private model setup and Linux workers

The prepared Mac stores the two private .cpu files under `.build/preview-models`. New Combate workspaces copy them locally. To regenerate after a roster or mesh change, run `.build/venv/bin/python tools/preview_models.py --output .build/new-models` with NumPy and a working Unreal editor module on the prepared Mac. The one-time export runs with the graphics backend disabled. It verifies both rigs byte for byte. Use a fresh path and retain the matching files in `.build/preview-models` for rendering. Never publish these files, the worker archive or the replays.

```sh
./combate render --bundle .build/private-worker.tgz
./combate boat render .build/review lead-hook short-knee jab --workers 3 --mirrors --all-angles --dry-run
./combate boat render .build/review lead-hook short-knee jab --workers 3 --mirrors --all-angles
```

For an isolated Linux machine, extract the private archive into an empty directory and run the same `./combate verify-move` command there. Use `--source /path/to/checkout` with `--bundle` to package a different simulation and its capture decoder with matching rigs. Prefer Clang for older revisions. The archive needs no external libraries beyond Python's standard library and the compiler.

Only `review --boat` and `boat render` send the derived body, face and gear geometry to private Boat workers. It sends no saved captures, Unreal packages, credentials or Git history. Review the file list with `--dry-run`. Each move runs independently, using up to eight workers within account limits. A pre-existing pool limits parallelism to its available size and stays open. A temporary pool is released on exit. Results are stored in `FOLDER/MOVE/preview` and `FOLDER/MOVE/part-1`. Render results stay out of Lab history.

## Split trials over private Linux workers

Use Boat only in an authorized checkout with an authenticated CLI and available included time. `./combate boat files` lists exactly which simulation sources, rig measurements and sampled surfaces go to the workers. A run also sends a plan with the selected drills, seeds and parsed inputs. It excludes Unreal content, captured fights, the Git repository and environment variables.

```sh
./combate boat files
./combate boat start --minutes 30
./combate boat status
./combate boat scan --drill push-meet --mirrors --json
./combate boat scan --pack combat/packs/exchanges.json --mirrors
./combate boat test .build/exchanges --pack combat/packs/exchanges.json --mirrors
./combate boat check .build/movement-check -j 4
./combate boat stop
./combate boat status
```

The default pool has two machines. Without an open pool, each scan or test creates and releases its own pair. Starting a pool once lets later commands reuse the native build until a simulation input changes. A scan reports outcomes, health and movement peaks. A test also decodes and replays every exchange, then returns a CSV trace, a Studio capture and verification data for each case. Use a fresh folder after changing the selection, code or fighter measurements.

Use `boat check` with a new folder for a broad movement review. It varies distance, timing and direction across kicks, punches, guard, footwork, grabs and ground recovery. The first pass scans 8,640 variations. It includes braced releases at several distances and start ticks. For each group it keeps the scenes with the deepest bends of each elbow, the largest elbow and wrist turns, the greatest travel of either knee, and the smallest gaps between opposing rear legs or a rear leg and the other fighter’s lead leg. It records and verifies those scenes across all eight lineups alongside the full suite, scenario packs and two bot seeds. The command checks that the selected scan measurements match the recorded runs. It uses the same pool for both passes. Set `-j` per machine, up to its vCPU count. The default is three.

Start with `sweep/peaks.json` to find the case names, then use `summary.csv` to locate their captures. The other rows in `sweep/scan.json` are unverified. Reuse `sweep/inputs.json` for the whole search or `sweep/review.json` for just the selected scenes with `--pack`. Keep these packs to compare identical inputs after a change, since a new search may find different peak cases.

```sh
./combate boat test .build/full --suite all --pack combat/packs --mirrors --bots 2 --seed 1886
./combate compare .build/before .build/full
```

The full selection runs the shared drills, [versioned packs](packs/README.md) and two repeatable bot fights with each build in each slot and both mirror matches. When a pack is provided, built-in drills are optional. Use `--suite all` to include them. A clean scan or exact replay does not guarantee clean meshes.

## Test parallel Unreal branches

Start from the integration checkout. Keep one workspace unchanged as the reference. Give each editor a separate workspace and each binary asset one owner. Use `--snapshot` to include local edits in the shared starting point. This creates local branches and copies the Unreal content for each one.

```sh
./combate workspace start --snapshot reference physics clothing
./combate workspace check reference physics clothing
./combate workspace test .build/branches reference physics clothing --move push-kick --mirrors --dry-run
./combate workspace test .build/branches reference physics clothing --move push-kick --mirrors
./combate workspace combine joined physics clothing
./combate workspace test .build/joined reference joined --move push-kick --mirrors --reuse .build/branches
```

Make edits in the paths printed by `start` before running `check`. The first name passed to `test` is the comparison baseline. `--dry-run` lists shared runs, pending work and conflicts without reserving workers. Branches with identical simulation sources, worker code and scenario packs share one run. A presentation-only edit still needs a separate Unreal check. Resolve overlapping edits before `combine`, which creates a fresh local review branch and leaves the installed game alone.

The default uses up to two authorized Boat workers, one per distinct simulation. It uses this checkout’s warm pool when available and releases only workers it creates. Set `--workers` to limit simultaneous branches and `-j` to set native jobs per worker. Use `--local --workers 1 -j 1` for a small local check. Selection works like `boat test`. A relative `--pack` path reads each branch’s copy. Use one absolute path to hold the scenarios fixed across branches.

Use a new output folder each time. `report.json` maps each branch to its results. `--reuse` rechecks the previous report, plans, captures, traces and summaries for the same selection and target. Keep earlier folders in place while reusing them. A failed worker leaves successful runs available for the next attempt. A failed expectation keeps the replay and returns a nonzero exit code. Workspace runs stay out of PlanetScale history.

To review two verified run folders directly, pass the paths shown in the report.

```sh
./combate workspace compare .build/branches/reference .build/branches/physics
./combate workspace compare .build/branches/reference .build/branches/physics --json
```

The comparison separates changed test definitions, older drills without input fingerprints, and different platforms. For each difference it reports the opening gap, the first changed trace tick and any change in button inputs. An outcome changes when the sequence of actors, moves or event types changes. Timing and impact sites remain visible in the event log. Compare identical inputs on the same platform before attributing a difference to gameplay.

## Verified test history

On a checkout enabled for Combate Lab, `test`, `run`, `merge`, `boat test` and `boat check` send completed, replay-verified results to the private PlanetScale history. The coordinator checks the plan, result and capture checksums, trace checksums and merged summary first. A failed gameplay expectation stays visible and keeps the command's failure status. Scans and incomplete runs are excluded.

Enabling one checkout covers every Git worktree of the same repository, so agents working in their own copies save to the same history. Separate clones and exported source trees stay off.

The lab stores scenario inputs, numeric measurements, events, failed expectations, timestamps and identifying hashes. Replays, trace files, source and audio stay out of the database. The credentials and uploader stay on the coordinating Mac. An identical result for the same simulation, input and platform is recorded once.

```sh
./combate history status
./combate history check .build/exchanges
./combate history sync
./combate history import .build/exchanges
```

`status` reports whether the checkout is enabled and how many batches are waiting. `check` validates a merged run locally. Upload failures are queued privately on this Mac and retried after the next verified run or by `sync`. Use `import` to retry a completed run that could not be queued. Keep its run folder until you see a confirmation.

## Fast single-move verification & resident inspect server

Use `verify-move` during active move iteration instead of writing one-off scripts or running full Boat suites on every tweak.

```sh
./combate verify-move lead-hook                                 # ~0.5s local C++ check (outcomes, joint jumps, bends, gaps)
./combate verify-move lead-hook --record .build/hook-v1         # verified captures, jump ticks, CPU player and sheet
./combate verify-move lead-hook --fit .build/hook-v2 --editor   # single-pass Unreal fitted CSVs + sparse keyframe contact-sheet.png
./combate verify-move lead-hook --before .build/hook-v1         # side-by-side before/after delta table
```

For repeated fitted inspections (`./combate inspect` or `verify-move --fit --no-frames`), keep a resident headless Unreal worker warm so each inspection takes `< 1 s` instead of an 11 s cold launch:

```sh
./combate inspect-server start --editor
./combate inspect-server status
./combate inspect .build/hook-v1/part-1/move-lead-hook-open-0-12-p1.cmb --output .build/fit-fast --editor
./combate inspect-server stop
```

You can also export fitted CSVs and sparse keyframe PNGs in **one** Unreal launch:

```sh
./combate inspect .build/hook-v1/part-1/move-lead-hook-open-0-12-p1.cmb \
  --output .build/fit-onepass --frames .build/fit-onepass-frames --frame-ticks 0,8,14,22 --editor
```

## Check the actual fitted surface

```sh
./combate play --drill push-meet --fighter striker --slot 2 --mirror --frames .build/contact --ticks 8 13 --orbit -35 --tilt 24
./combate replay latest --frames .build/replay --ticks 8 13 --orbit 65
./combate inspect .build/exchanges/part-*/pack-meet-push-0-12-p1.cmb --output .build/fit
./combate triage .build/fit --takes .build/exchanges
./combate inspect latest --rig --fabric --output .build/fit-detail
```

Use a new output directory. Tick zero is the initial pose. Frame ranges include both ends. Choose the part and capture from your `summary.csv`. The inspector writes one row per side of each fighter for every tick and a separate table of issues. It checks local joint rotation, unsigned bend, sole height, shared contact vertices and mesh crossings. A crossing span is the extent of a connected trace in millimetres. A long span can result from a shallow overlap. The checks omit some adjacent regions and near-coplanar surfaces. Inspect both sides of contact before accepting a change.

Use `./combate triage FOLDER --crossings self --min-frames 3` to find a limb passing through the same fighter. Use `--crossings between` for contact across the two fighters. Hitstop counts as one simulation frame. The totals describe the whole report. The filters apply to the listed incidents. A connected intersection span measures the length of the crossing, so inspect the moving pose before making a collision change.

To check a throw after changing its footwork, run `./combate triage FOLDER --takes CAPTURES --leg-crossings --fail-if-found`. The command checks the saved captures against the report, then exits with status 1 if it finds an intersection where both regions are thighs, shins or feet. It covers both fighters and each fighter’s own legs. Use `--crossings between` or `--crossings self` to narrow it down. Folds stay hidden unless you pass `--folds`. The other findings remain in the full report. With `--fail-if-found` the exit status follows the filters even with `--json` or `--limit`.

In a new fitted report, `heel_weight` and `forefoot_weight` are the mat’s relative support weights on each foot. They sum to at most one per foot before sharing the load across all body contacts. Check them alongside the lowest skin vertex (`sole_mm`) and the movement of vertices still touching the mat (`patch_mm`). The weights are rendering estimates. Older reports can still be opened without them.

`--rig` adds `.rig.csv` with each upper arm, forearm, thigh and shin at every tick. Compare `rest_mm` with `fitted_mm` to check segment length. The two errors measure how far each fitted endpoint is from the joint requested by the simulation. A planted ankle or an unreachable hand can move during fitting. Use the named parent and child to trace the correction along the chain. Coordinates are metres in the fight space with Y up.

In builds with torso sampling, `--rig` also saves `.torso.csv`. The inspector follows central front and back patches of skin and kit around spine 04 throughout the exchange. Check both sample counts before using a measurement. Both current fighters omit the covered skin here, so skin heights and depth are blank. Use the kit rows. `depth_mm` is the distance between patch centres. `front_y_mm` and `back_y_mm` are their heights above the mat. Use the fitted head and pelvis heights to distinguish whole-body motion from breathing. `travel_mm` is the requested expansion, so verify the fitted measurements separately. See the [landing checks](../unreal/playtest/README.md#review-a-landing) for sweeps, pins, stoppages and standing controls.

In builds with pin sampling, check the pin owner's kit row after entry. A 20 × 20 grid at 10 mm spacing follows the midpoint of the two front patches. At each column the inspector subtracts the lower fighter’s highest torso garment surface from the upper fighter’s lowest one. `pin_samples` counts columns that hit both garments. `pin_overlaps` counts negative differences. `min_gap_mm` and `median_gap_mm` summarize those signed differences. Missing measurements stay blank. Compare the same tick, fighter order and pose from both sides. This measures vertical overlap in a small area. Folds and sloped surfaces affect it. It cannot measure skin penetration, pressure or the thickness of the cloth. A crossing's span in `.issues.csv` measures a different quantity.

`--fabric` adds `.fabric.csv` for the skinned gear. Each triangle is assigned to one body region by bone influence. The two principal stretch ratios compare its fitted shape with its own reference pose, so bending a panel rigidly does not register as stretching. The means use reference area as weight. `area_above_120_pct` is the percentage of reference area stretched by more than 20% along some direction. `area_below_70_pct` is the percentage compressed by more than 30%. A sheared triangle can count in both. Triangles with a reference altitude of 0.25 mm or less are omitted. Check `peak_ratio` and its location against the surrounding area and neighbouring ticks. These are geometry diagnostics. They cannot establish fabric tension, material failure or collision depth.

## Release the game

`./combate release` tests, packages, versions, publishes and tags the game from an up-to-date `main`. Use `--candidate` to package any other commit for testing. See [the release steps](../unreal/README.md#release-the-mac-app).

## When to build on the Mac

Use a saved pose to inspect geometry on the installed game. A roll tap lost in live play needs a new executable to verify the input path. Batch fixes that need the same build. Use the exact drill name or a scenario with its `pack-` prefix.

```sh
./combate build-check --run .build/full --fix pack-tap-roll-at-impact
./combate build-check --json
```

This is a read-only recommendation. It rechecks the verified Linux artifacts against this checkout and requires the named case on both fighters, slots and mirrors. A scan alone cannot qualify. Use `--installed /path/to/dist/Current` from an isolated staging copy. For a pack, the named case must include an expected result. Packaging checks the game source, rigs, fitted soles and Arena assets again after the build. The installer carries that manifest into the new version before it switches the shortcuts. Regenerate edited material assets before checking. Review other cooked content and project settings separately.

- **reuse** means the listed inputs match. **batch** groups small edits until a reproduced case needs live verification.
- **test** calls for current Linux results. **review** means the app or its manifest needs inspection.
- **wait** defers while the Mac is warm, under memory pressure, above 60% load per logical CPU, or already running a game or build.
- **build** recommends one low-priority package with two compile jobs. Run `./combate package` and test the printed candidate with `--app` before changing the launcher. Neither command installs anything.

## Other machines and local runs

Use `./combate scan` and `./combate test` for native runs where local computation is appropriate. For manually managed workers with identical checkouts, create `./combate plan .build/run --parts 2 --mirrors`, copy the plan to each worker, run `./combate work .build/run --part 1` and `--part 2` separately, then collect both part directories beside the plan and run `./combate merge .build/run`. A result belongs to one plan and source signature. A rerun checks each completed trial before reuse. A machine may compile its own C++20 binary. Keep scan results separate from exact captures and compare numeric playback across platforms before assuming bitwise identity.
