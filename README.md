# Fight Club · Combat simulation

**This is a simulation first.** The body determines the outcome. If a strike is out of reach, it misses. If a fighter loses support, their weight has to go somewhere. The pose you see must be the pose that makes contact.

Our benchmark is more convincing movement and contact than UFC and other fighting games. That's a design goal, not a claim of measured accuracy. We check motion at full speed and frame by frame, from more than one angle. [Motion review](MOTION_REVIEW.md) records what still breaks down.

Fighter 01 wears black. Fighter 02 wears ivory and has more mass and reach. A clean hit can end a round. Balance and accumulated injuries matter. There is no air-juggle loop.

## Play

- On the demo Mac, run `open dist/FightClub.app`. The full-detail Metal build requires Apple silicon and macOS 14 or later.
- On a phone, open the game in a browser with WebGL 2, turn the phone sideways and tap **Fight CPU** or **Training**. Touch play is landscape only. Turning upright pauses the fight and clears held controls. Rotate back and tap **Resume** to continue. Add `?touch=1` to try the touch layout on a desktop.
- To check a phone, open the game with `?touch=1&perf=1` and play a round. Every two seconds the overlay shows rendered frames per second and the 95th percentile of the intervals between render callbacks. This measures frame pacing, not GPU time. Pausing, hiding the page or rotating the phone resets the sample. Measurements stay on the device.
- To play offline on a computer, open `dist/index.html` in a browser with WebGL 2 and hardware acceleration. Click the game to focus it.
- Tap **Share game** on the start or pause menu. A hosted game shares its link. The standalone local build shares or downloads `FightClub.html`, a copy of `dist/index.html` with all assets included. If a phone only previews HTML attachments, use a hosted link instead. Sharing gives your friend their own game, not an online match.

## Touch controls

Drag the left stick to move. Tap **Jab**, **Cross**, **Low**, **Kick** or **Grab** with your other thumb. Hold **Guard** to block, or hold **Duck** and **Guard** together to block low. Hold **Duck** and tap **Cross** for a body cross.

The button labels change as you move. Push toward your opponent for **Push** and **Clinch**, or pull away for **Hook**, **Knee** and **Turn**. Pause and tap **Moves** for the full guide.

## Keyboard and gamepad

`H` shows controls and frame data. `1` opens the lab, `2` starts local versus and `3` starts a CPU match. Versus and CPU are first to two rounds, with a 60-second game clock. `Esc` pauses; `Enter` confirms or rematches. Both players in versus use the same machine.

| Action | P1 | P2 | Xbox / PlayStation |
| --- | --- | --- | --- |
| Left / right | A / D | ← / → | Stick or D-pad left / right |
| Far / near | W / S | ↑ / ↓ | Stick or D-pad up / down |
| Guard | Space | L | RT or RB / R2 or R1 |
| Crouch | Left Shift | ; | LT / L2 |
| Jab | F | J | X / Square |
| Lead hook | Back + F | Back + J | Back + X / Square |
| Cross | G | K | Y / Triangle |
| Body cross | Left Shift + G | ; + K | LT + Y / L2 + Triangle |
| Low kick | V | N | A / Cross |
| Body kick | B | M | B / Circle |
| Push kick | Forward + B | Forward + M | Forward + B / Circle |
| Short knee | Back + V | Back + N | Back + A / Cross |
| Inside trip / escape | R | U | LB / L1 |
| Turn throw | Back + R | Back + U | Back + LB / L1 |
| Clinch | Forward + R | Forward + U | Forward + LB / L1 |

Forward means toward your opponent, back means away. At reset P1 faces right and P2 faces left. Opposing directions cancel. Tap an attack again to repeat it. Standing guard covers highs and mids; crouching avoids highs, and crouch + guard covers lows. Mids can catch a crouching opponent. A broken limb can disable a move.

Use two standard-layout pads where possible; a shared keyboard can drop simultaneous keys. Press a button on each pad in the browser. `P` swaps the pad assignments. Start pauses, A / Cross confirms, B / Circle cancels and Select resets in training or while paused. `O` toggles sound and `Z` hides the HUD.

## Boxing and defense

- `1` means jab and `2` means cross. Try `1-1-2` (`F F G`) or `1-2-1` (`F G F`) in the lab. Release each button between taps. Back + jab throws a separate short hook.
- You can queue the next punch early. It starts 4–10 advancing ticks after contact, not during hitstop. A miss ends the chain. A string is an input sequence, not a guarantee that every punch lands.
- Hold guard to block as soon as hitstun ends. In the regular lab, use `Y` to select **Guard > Jab**. Check `8` to see whether a jab could start between blocks. A frame trap catches that first available jab; a later counter is not proof of a trap.

## Close-range play

- **Enter:** `7` opens Move Study. Press `D + R` to rehearse a clinch at 0.72 m. In normal play, close the gap before pressing forward + throw. The defender can tap throw in the first eight frames to break a grab.
- **Choose:** Once the hands connect, release the attack button. Tap light kick (`V` / `N`) for a knee or tap throw again for an inside trip. The defender can use standing guard against the knee or a fresh throw press against the trip. Letting the 46-frame choice timer run out separates both players.
- **Lex's clinch:** After `D + R` connects in Move Study, tap `F` for a foot sweep or `G` for a shoulder throw. Those choices follow Lex when you swap fighters with `Q`.
- **On the floor:** After a surviving throw, tap up or down on a pad, `W` / `S` or `↑` / `↓` to roll once during the first 0.48 seconds on the ground. A roll costs 12 balance and delays standing by about half a second. Hold guard through the end of the rise to cover a follow-up.
- **Pin:** When the prompt appears, a nearby standing player can tap throw to pin. A simultaneous roll wins. Once pinned, the defender must tap throw before the 37-tick timer expires. A successful escape rolls the defender clear. A completed pin wins the round without deleting the defender's remaining health.
- **Create space:** Try the push kick at 1.32 m and compare it with a body kick. It trades damage for displacement. Use the short knee at 0.72 m instead of relying on long attacks at close range.

## Demo and lab

For a quick live demo, open training with `1` and press `G` right after reset for a clean cross. Press `T`, hold P2's `L` and try the same attack against guard. Press `T` again, hold P2's `;` to duck and compare `G` with `Left Shift + G`. Use `8` to review the two input rows. Press `2` when you're ready to hand over the controllers.

1. Press `1`, `6`, then `7`. Move Study loops P1's body kick and stops on impact. `E` shows the contact shapes and joint guides. `,` goes back one tick, `.` advances one tick and `Esc` resumes. `X` switches between normal and quarter speed.
2. Pick another P1 attack with a key, pad or the on-screen row. Try `R` and `A + R` to compare the two throws. Study sets a starting gap for each move. `Y` cycles P2 between live, standing guard, low guard and duck. `Q` swaps builds. `[` and `]` change starting distance by 10 cm.
3. `4` cycles the match camera, pair orbit, P1 and P2. In orbit, drag to rotate, right-drag to pan vertically and scroll to zoom. `5` toggles clay shading. Read the angles as measurements of the current game pose, not instructions to copy it.
4. Press `7` to leave study. `T` resets both bodies. In the regular lab, `Y` also offers repeat jab, repeat cross, sparring and the last recorded tape. `C` starts recording P2 from reset. Press `C` again to reset and loop the input. Recording ends on KO or at 600 ticks. Reset with `T` to replay from the start. A damaged dummy may be unable to perform its assigned attack.
5. `I` inspects 30 injury regions, including the two eyes separately. Use Tab to change player, arrows to select, `F` to add 25, `G` to simulate failure and `R` to toggle an adrenaline surge. Press `I` again to return. Adrenaline reduces felt pain; it doesn't repair a failed limb.
6. `8` opens the frame meter in the lab or Move Study. Each column is one input tick for both players, including hitstop. A small white square marks a new attack press. Hover to see both inputs at that moment. Click a past column to rewind there, then use `.` to step or `Esc` to play a different response. Continuing replaces the future of that exchange.

The simulation takes 60 input ticks per second and four physics slices per advancing tick. Startup counts frames before the first active frame. With nine frames of startup, the first possible contact is frame 10. The controls panel lists startup in P1 / P2 order. Contact can happen later or miss. `STOP` counts hitstop ticks, during which the game frame does not advance. The six-frame attack buffer accepts inputs during hitstop. Advantage is shown from the attacker's perspective. Training keeps up to 600 ticks of rewind history since the last reset. Advance from an earlier tick to branch.

## Motion references and limits

The portrait is fitted to the existing rig, not a 3D scan. Finger contacts use articulated capsules, and the face uses a convex hull. `engine/Impact.cpp` tracks droplets and transfer against simplified body surfaces, not a fluid or tissue simulation. A leg stoppage buckles the supporting leg; a short-knee stoppage folds the torso forward.

The poses are generated in-game, not stitched clips. `engine/Motion.cpp` defines normalized curves and paired throw paths. `engine/Pose.cpp` maps them to the two rigs. `engine/Footwork.cpp` plans steps and `engine/Fall.cpp` handles impact, settling and recovery. `engine/Contact.cpp` sweeps limb shapes between poses. The simulation uses a mix of constrained motion, joint targets, hulls, capsules and game rules, not a full musculoskeletal model. Damage, adrenaline, fracture thresholds and KO outcomes are gameplay abstractions, not medical predictions.

- Figures 3 and 5 in [Gavagan & Sayers, PLOS ONE (2017)](https://doi.org/10.1371/journal.pone.0182645) show the kick phases and changing knee angle. The study used a head-height pad. The game adapts the phase ordering to two lower trajectories and replants the kicking foot. Its frame timings are not measurements from the paper.
- [Wan & Liu, BMC Sports Science, Medicine and Rehabilitation (2026)](https://doi.org/10.1186/s13102-026-01738-1) compare lead and rear straights. The game separates reach, shoulder travel and torso turn for each attack. The displayed torso angle is relative to current facing, not the paper's full excursion measurement.
- The International Judo Federation's [O-uchi-gari](https://judo.ijf.org/techniques/O-uchi-gari) and [O-goshi](https://judo.ijf.org/techniques/O-goshi) illustrate the two throw patterns. The trip and turn use distinct entry, weight-transfer and release poses, with a shared game-specific escape window.

The characters use modified [Momentum Human Rig](https://github.com/facebookresearch/MHR) bodies with fitted clothing, finger poses and pose-dependent skin deformation. See `assets/CREDITS.txt` for sources and licenses. For ground support, `tools/support.py` samples the meshes at build time and the simulation deforms those points with the pose. Fabric creases respond to local compression in the shader. Neither is a full cloth simulation: fighters can still intersect each other's clothing at close range.

## Build from source

The repository includes the assets, not the generated apps, compiler downloads or deployment credentials. Start with Xcode command line tools, Python 3.10 or newer and the [Sokol shader compiler](https://github.com/floooh/sokol-tools-bin). Set `SHDC` to the path of the executable or put it at `.build/sokol-shdc`. For web targets, activate the [Emscripten SDK](https://github.com/emscripten-core/emsdk) (demo version 7.0.5). For example, with both compilers on your path:

```sh
make -j8 mac SHDC=sokol-shdc
make -j8 web SHDC=sokol-shdc EMXX=em++
python3 -m http.server 8080 --directory dist --bind 127.0.0.1
```

The optional Lakebed build uses lighter models and textures with the same fight code and collision shapes. To build it, install Node/npm, run `python3 -m venv .build/venv` and `.build/venv/bin/python -m pip install numpy pillow`, then `make lakebed SHDC=sokol-shdc EMXX=em++`.

## Rebuild on the demo Mac

Run `PATH=/opt/homebrew/bin:$PATH make -j8 all lakebed` from the project root. `make mac` and `make web` build the full-detail app and standalone HTML independently. `make lakebed` packs the compact client and checks the anonymous artifact; it does not deploy. The prepared toolchain uses Apple Clang, `.build/sokol-shdc`, `.build/emsdk`, `.build/venv` with NumPy and Pillow, and Node/npm. Mesh optimization runs outside the Lakebed capsule. The game assets are already built; no source-model downloads are needed to play or compile.

For a local compact preview after building, run `cd lakebed && npx --yes lakebed@0.0.41 dev --port 49372`. Keep `.lakebed` private. See [Lakebed limits](https://docs.lakebed.dev/limits/) for hosting quotas.
