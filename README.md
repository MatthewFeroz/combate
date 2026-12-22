# Combate · Combat simulation

**This is a simulation first.** The body determines the outcome. If a strike is out of reach, it misses. If a fighter loses support, their weight has to go somewhere. The pose you see must be the pose that makes contact.

Our benchmark is more convincing movement and contact than UFC and other fighting games. That's a design goal, not a claim of measured accuracy. We check motion at full speed and frame by frame, from more than one angle. [Motion review](MOTION_REVIEW.md) records what still breaks down.

The Unreal build uses two original MetaHumans. The **Grappler** wears a white gi and owns the four throws. The taller **Striker** wears red and black training gear and clasps behind the head to knee or hook. Strikes, injury stoppages and the round clock decide the result. Throws land twice as hard on the hardwood around the mat, and a throw there can finish a worn-down fighter. A throw on the mat or a pin alone cannot win.

## Play in Unreal Engine 5.9

See the [Unreal setup](unreal/README.md) for the first build. From a prepared checkout, run `python3 unreal/launch.py --play`. For the private review, open `Combate Playtest.app` in its own folder. [Play.command](Play.command) requires a local install in this checkout’s `dist/Current`. The title screen shows the active keyboard layout. Choose a mode and press Enter, choose fighters and press Enter again.

This local integration brings the playtest, CPU previews and frame guide together. Run `./combate doctor` to check which build your shortcuts open. Building the editor module or the [isolated playtest](unreal/playtest/README.md) leaves those shortcuts alone. The [Mac build instructions](unreal/README.md#rebuild-the-mac-app) switch all local launchers together. The public release is separate.

At the end of a solo match, press **R** to retry the finish. The CPU repeats its recorded inputs. Try another defense, then compare both fighters’ health. Press **Esc** for the original score or **Return** for a fresh match. See [finish retry](unreal/playtest/README.md#retry-a-finish).

Choose 2 Players and Training for this takedown drill. Press `7`, then `S + R` for a foot sweep. Release `R` and tap it again when **Pin** appears. P2 can hold `L` to brace on the way down, then tap `U` to escape or use a direction plus `U` to bridge. Press `7` to return to free training. See [ground controls](#close-range-play).

Open the [offline guide](frame-data/index.html) with its neighboring files for this build. The [public guide](https://matthewferoz.github.io/fight-club-frame-data/) is released separately. Choose a fighter and input layout. Tap a move to play or pause the development build recording and expand its details for timing and reach. Input counts as frame 1.

In the [Interaction Lab](frame-data/index.html#grappler-lab/body-kick/140/guard/jab), change the distance, defense and reply. At 1.40 m the Striker blocks the Grappler’s body kick on frame 22 and can act 16 frames earlier. The jab lands on frame 50. Step through the timeline to see how the result changes with another reply. Results depend on the initial pose and spacing.

Compare saved snapshots locally in the lab. With a configured CombateLab client, `node tools/frame_history.mjs` creates a separate private copy under `dist` with the latest paired test results. Keep that copy private. Follow [the guide checks](CONTRIBUTING.md#frame-guide) whenever moves change.

Use the [Combate CLI](combat/CLI.md) to launch a drill, reproduce a saved exchange or split tests across machines. Try `./combate play --drill push-meet --fighter striker --mirror --loop` in the installed game. The [Combat Lab](combat/README.md) also tracks the historical reference exchanges.

## Legacy Metal and web builds

These clients share the combat code and retain the older Fighter 01 and 02 models. They do not load the Unreal characters.

- On the demo Mac, run `open dist/FightClub.app`. The full-detail Metal build requires Apple silicon and macOS 14 or later.
- On a phone, open the game in a browser with WebGL 2, turn the phone sideways and tap **Fight CPU** or **Training**. Touch play is landscape only. Turning upright pauses the fight and clears held controls. Rotate back and tap **Resume** to continue. Add `?touch=1` to try the touch layout on a desktop.
- To check a phone, open the game with `?touch=1&perf=1` and play a round. Every two seconds the overlay shows rendered frames per second and the 95th percentile of the intervals between render callbacks. This measures frame pacing, not GPU time. Pausing, hiding the page or rotating the phone resets the sample. Measurements stay on the device.
- To play offline on a computer, open `dist/index.html` in a browser with WebGL 2 and hardware acceleration. Click the game to focus it.
- Tap **Share game** on the start or pause menu. A hosted game shares its link. The standalone local build shares or downloads `Combate.html`, a copy of `dist/index.html` with all assets included. If a phone only previews HTML attachments, use a hosted link instead. Sharing gives your friend their own game, not an online match.

## Touch controls

Drag the left stick to move. Tap **Jab**, **Cross**, **Low**, **Kick** or **Grab** with your other thumb. Hold **Guard** to block, or hold **Duck** and **Guard** together to block low. Hold **Duck** and tap **Cross** for a body cross.

The button labels change as you move. Push toward your opponent for **Push**, or pull away for **Hook** and **Knee**. Pause and tap **Moves** for the full guide.

## Keyboard and gamepad

The title screen defaults to **1 Player** against the CPU. Use `A` / `D` or left / right to switch between **1 Player** and **2 Players**. Use `W` / `S` or up / down to choose a fight or **Training**, then press `Enter`. You can also click the toggle and your choice. Training uses the selected keyboard layout. On fighter select, use A or D for the left fighter, the arrow keys for the opponent and Enter to start. Esc returns to the title.

`H` shows the current controls and frame data. `Esc` pauses. Choose **Main menu** to change layouts. During play, the shortcuts `1`, `2` and `3` start training, local versus and a CPU match respectively. Matches are first to two rounds with a 60-second clock. Press `Enter` to rematch.

| Action | Solo | Shared P1 | Shared P2 | Xbox / PlayStation |
| --- | --- | --- | --- | --- |
| Left / right | A / D | A / D | ← / → | Stick or D-pad left / right |
| Far / near | W / S | W / S | ↑ / ↓ | Stick or D-pad up / down |
| Guard | Space | Space | L | RT or RB / R2 or R1 |
| Crouch | Left Shift | Left Shift | Right Shift or ; | LT / L2 |
| Jab | U | F | J | X / Square |
| Lead hook | Back + U | Back + F | Back + J | Back + X / Square |
| Cross | I | G | K | Y / Triangle |
| Body cross | Left Shift + I | Left Shift + G | ; + K | LT + Y / L2 + Triangle |
| Low kick | J | V | N | A / Cross |
| Body kick | K | B | M | B / Circle |
| Push kick | Forward + K | Forward + B | Forward + M | Forward + B / Circle |
| Short knee | Back + J | Back + V | Back + N | Back + A / Cross |
| Grab / break / pin | Y | R | U | LB / L1 |
| Throws, holding a grip (Grappler) | WASD | WASD | Arrow keys | Stick / D-pad |
| Knee / hook, holding a grip | J / U (Striker) | V / F (Striker) | N / J (Striker) | A / X (Striker) |

Forward means toward your opponent, back means away. At reset P1 faces right and P2 faces left. Opposing directions cancel. Tap an attack again to repeat it. Standing guard covers highs and mids; crouching avoids highs, and crouch + guard covers lows. Mids can catch a crouching opponent. You can use injured limbs to attack, defend and grab.

Some keyboards drop simultaneous inputs. You can also use two standard-layout pads. Press a button on each pad in the browser. `P` swaps the pad assignments. Start pauses, A / Cross confirms, B / Circle cancels and Select resets in training or while paused. `O` toggles sound and `Z` hides the HUD.

## Boxing and defense

- `1` means jab and `2` means cross. Try `1-1-2` (`U U I`) or `1-2-1` (`U I U`) in solo training. Release each button between taps. Back + jab throws a separate short hook.
- You can queue the next punch early. It starts 4–10 advancing ticks after contact, not during hitstop. A miss ends the chain. A string is an input sequence, not a guarantee that every punch lands.
- Hold guard to block as soon as hitstun ends. In the regular lab, use `9` to select **Guard > Jab**. Check `8` to see whether a jab could start between blocks. A frame trap catches that first available jab; a later counter is not proof of a trap.

## Close-range play

In training press `7`, then `Y` solo or `R` on a shared keyboard to rehearse a grab at 0.72 m. Throw always takes a grip first. It reaches about 0.95 m, standing or walking in, and a miss leaves you open. Which way you are walking does not change it. Duck or step out before contact, or tap Throw in the first 18 frames (0.3 seconds) of the grip to break it.

Once the grip holds, the Grappler has four throws: Jab for the body drop, Cross for the hip throw, Low Kick for [sasae](combat/SASAE.md) and Kick for Osoto-gari. Press the button with Throw or during the grip and the throw starts the moment the grip can no longer be broken. A direction still works: forward for Osoto-gari, back for sasae, down for the foot sweep, up for the inside trip. The defender gets one guess: hold a punch to stop the body drop and hip throw, or a kick to stop the rest.

The Striker has no throws. He clasps both hands behind the head and picks Low Kick for a knee or Jab for a hook. Standing guard stops the knee and ducking slips the hook. The grip lasts 46 frames, then both players separate. These choices follow the fighter when you swap with `Q`.

| Situation | What to do |
| --- | --- |
| Being thrown | Hold Guard before landing. Six airborne ticks give a full brace, reducing health loss by 45% and saving 12 stamina. |
| Landing | Tap or hold a sidestep just before landing or while **Roll** appears. After a neutral sweep, trip or sasae you have about 0.62 seconds. A quick rise shortens that. The game remembers a side input for ten ticks. A roll costs 12 stamina and wins a simultaneous pin attempt. A late roll can still get hit. |
| Getting up | Tap any direction or attack to get up. It takes one second once the fighter is lying still, and is the same after every throw. A tap up to ten ticks before landing counts. With no input, or holding only Duck or Guard, the fighter stays down. |
| Ground kick | Follow the throw, then press Low or Body Kick while **Kick** appears. This is a window to start the kick. The foot still has to reach. A roll or an early rise can avoid it. |
| Standing over the opponent | Face them and tap Throw when **Pin** appears. Entry costs 13 stamina. You get one attempt per fall. |
| On top | Hold Guard to apply pressure. Both players spend stamina. Tap Throw to release. A loose pin starts releasing at 0.9 seconds unless a bridge is in progress. Even with pressure, release starts by 1.9 seconds. |
| Under the pin | Tap Throw during the first 21 ticks after entry to escape immediately. Once settled, use sidestep + Throw to bridge to that side. |
| Contesting a bridge | Hold Guard and match the indicated side through the end of the 24-tick bridge. **Posting** confirms the input. A successful post costs 10 stamina and works once. The defender can tap again for a second escape attempt. |

Use `W` / `S` for P1 sidesteps and `↑` / `↓` for P2. P1 guards with `Space` and throws with `Y` solo or `R` on a shared keyboard. P2 uses `L` and `U`. The regular round clock keeps running on the ground.

## Reading damage

Fighters start with 160 health. Head and body strikes, clean low kicks and hard landings take health immediately. The gray part of the bar shows how much you can get back, up to 30% of the loss and 24 points total. After two seconds without contact, stay on your feet at least 1.70 m apart to recover six points per second. Attacking, stun and grappling interrupt recovery. Even a block restarts the two-second wait. Only solid health counts for surviving the next hit or scoring at timeout.

Injuries last for the round. A hurt knee changes your gait. Low kicks injure the leg and drain stamina. Standing guard leaves the leg open. Hold crouch and guard together to check the kick and protect your health. At timeout each leg costs up to 20 points based on its worst injury. Severe arm and hand injuries weaken punches. You can still punch, kick, guard, clinch and escape at maximum limb damage. Injury adds at most two startup ticks to a punch and four to a kick. Low stamina also limits power and makes your guard easier to break. The fight can still end at zero health or from a critical skull, neck, spine or pelvis injury.

The HUD shows the most affected area in training and highlights major injuries in matches. Adrenaline temporarily reduces pain while injuries remain.

In the Unreal playtest, **F6** starts a fresh training exchange with Infinite HP on or off. While on, both fighters recover health and injuries immediately. Hits still interrupt, move the opponent and cost stamina. **T** preserves the choice. Leaving practice clears it. In the pause menu, go right and then up to select Infinite HP.

**DMG** shows the last hit. **COMBO** adds hits during uninterrupted stun. **STRING** includes linked attacks even when the defender had time to respond. **F WINDOW** counts the frames they had to act. **STAMINA** measures the defender’s immediate loss from the thin bar.

Run `python3 unreal/launch.py --drill recover --loop` for a jab followed by a retreat. Try `guard-reply` for three guarded body kicks followed by a clinch, or `knee-limp` for four low kicks followed by a retreat, re-entry, sidestep and guard. Add `--fighter striker --slot 2` to injure the Grappler instead. The more damaged leg swings lower and spends less time supporting the fighter alone. The pelvis and shoulders follow the shift toward the stronger leg. Similar damage on both sides reduces speed without singling out a leg to favor.

Try `python3 unreal/launch.py --drill leg-reply --loop` and `python3 unreal/launch.py --drill jab-reply --loop`. Both start at 1.05 m. The defender steps in and throws a low kick on the same input tick in each exchange. Use `--fighter striker --slot 2` to reverse the matchup. Any combat input takes over.

## Fight studio

**Save a bug without leaving the match.** Tap **Tab**, **F8** or click the **left stick**. A save includes the last 600 input ticks at most, both fighters and the original poses. The finishing exchange stays available on the result screen and during the next countdown. Choose **F7**, **backslash** or the **right stick** to review. At the title or fighter select, **Tab** opens the latest capture. In a saved replay, **[** and **]** browse the other captures.

Press **I** to inspect both fitted fighters. **F** jumps to the next issue, **V** switches markers, **C** includes clothing folds and **M** returns to the bookmark. **R** resets the camera. The inspector checks joint bends, sudden local rotations, mat contact and intersections. A crossing span measures the extent of the intersection trace. A long trace can come from shallow contact. Review it from another angle before changing the move.

On Mac, open [Fight Studio.command](Fight%20Studio.command) for an example. Or enter **Training**, play an exchange and press **0**. The live fight pauses. The studio holds up to ten seconds since the last reset. Use the arrows beside the scene name to switch between your exchange and 28 repeatable drills.

1. In **Jab and recover**, press **N** for the impact. Reduce Strike damage to 50%. Press **B** to compare the original and the preview at that tick. The original uses the recorded states. The preview runs both players’ recorded inputs again from the same starting state. A different step can cause a miss. An automated opponent repeats its inputs even if the new outcome would have changed its decisions.
2. Use **Space** to play or pause the loop, **X** for quarter speed, **,** and **.** to step, or drag the timeline to seek. Each row shows one fighter. Gold ticks mark events including misses. Drag the scene to orbit, scroll to zoom, and press **E** for contact volumes.
3. Adjust the selected row with the arrow keys or click **-** and **+**. The small vertical marks indicate defaults. Preview settings affect both fighters. **Save** replaces one local preset and **Load** recalls it for preview. **Defaults** restores standard values in the preview.
4. **Enter** applies the settings to future Training inputs and resumes your actual fight where you left it. **Esc** discards the preview. Neither command rewinds the live fight to the preview cursor. Applied settings survive Training resets in this session. CPU and versus always use the standard rules. A new launch starts with defaults.

Walk speed and acceleration affect movement on foot. Strike damage scales lost health, while Strike injuries scales trauma from contact, including recoil to the attacker. Neither slider changes the reach test. Attack cost controls stamina spent on moves. Stamina recovery changes the rate between efforts. Gray health sets the recoverable portion of each new loss, capped at 24 HP. Healing per second changes how quickly that portion returns once recovery is allowed.

## Demo and lab

For this shared-keyboard demo, select **2 Players** on the title screen, select Training, confirm the lineup and press `G` right after reset for a clean cross. Press `T`, hold P2's `L` and try the same attack against guard. Press `T` again, hold P2's `;` to duck and compare `G` with `Left Shift + G`. Use `8` to review the two input rows. Press `2` when you're ready to hand over the controllers.

1. Press `1`, `6`, then `7`. Move Study loops P1's body kick and stops on impact. `E` shows the contact shapes and joint guides. `,` goes back one tick, `.` advances one tick and `Esc` resumes. `X` switches between normal and quarter speed.
2. Pick another P1 attack with a key, pad or the on-screen row. Try `S + R` and `A + R` to compare the foot sweep and sasae. Study sets a starting gap for each move. `9` cycles P2 between live, standing guard, low guard and duck. `Q` swaps builds. `[` and `]` change starting distance by 10 cm.
3. In training, `4` cycles the match camera, pair orbit, P1 and P2. Use `-` and `=` for zoom. In one-player Unreal training, use the arrows to turn and tilt the orbit camera and `R` to recenter. On a shared keyboard the arrows and `R` stay assigned to the fighters. Mouse controls are drag to rotate, right-drag to pan and wheel to zoom. `5` toggles clay shading. The angles measure the game pose.
4. Press `7` to leave study. `T` resets both bodies. In the regular lab, `9` also offers repeat jab, repeat cross, sparring and the last recorded tape. `C` starts recording P2 from reset. In solo training you control P2 with the solo keys while recording. Press `C` again to reset and loop the input. Recording ends on KO or at 600 ticks. Reset with `T` to replay from the start.
5. `8` opens the frame meter in the lab or Move Study. Each column is one input tick for both players, including hitstop. A small white square marks a new attack press. Hover to see both inputs at that moment. Click a past column to rewind there, then use `.` to step or `Esc` to play a different response. Continuing replaces the future of that exchange.

The simulation takes 60 input ticks per second and four physics slices per advancing tick. Startup counts frames before the first active frame. With nine frames of startup, the first possible contact is frame 10. The controls panel lists startup in P1 / P2 order. Contact can happen later or miss. `STOP` counts hitstop ticks, during which the game frame does not advance. The input buffer accepts strikes for six ticks and grabs for ten, including during hitstop. Advantage is shown from the attacker's perspective. Training keeps up to 600 ticks of rewind history since the last reset. Advance from an earlier tick to branch.

## Motion references and limits

Unreal maps the simulation pose to the assembled MetaHuman skeletons and runs their corrective animation. See the [rig review](workshop/RIG_REVIEW.md) for measured differences. Finger contacts use articulated capsules and the face uses a convex hull. `engine/Impact.cpp` tracks droplets and transfer against simplified body surfaces. A knockout can buckle an injured leg. A short-knee stoppage folds the torso forward.

The poses are generated in-game, not stitched clips. `engine/Motion.cpp` defines normalized curves and paired throw paths. `engine/Pose.cpp` maps them to the two rigs. `engine/Footwork.cpp` plans steps and `engine/Fall.cpp` handles impact, settling and recovery. `engine/Contact.cpp` sweeps limb shapes between poses. The simulation uses a mix of constrained motion, joint targets, hulls, capsules and game rules, not a full musculoskeletal model. Damage, adrenaline, injury thresholds and KO outcomes are gameplay abstractions, not medical predictions.

- Figures 3 and 5 in [Gavagan & Sayers, PLOS ONE (2017)](https://doi.org/10.1371/journal.pone.0182645) show the kick phases and changing knee angle. The study used a head-height pad. The game adapts the phase ordering to two lower trajectories and replants the kicking foot. Its frame timings are not measurements from the paper.
- [Wan & Liu, BMC Sports Science, Medicine and Rehabilitation (2026)](https://doi.org/10.1186/s13102-026-01738-1) compare lead and rear straights. The game separates reach, shoulder travel and torso turn for each attack. The displayed torso angle is relative to current facing, not the paper's full excursion measurement.
- The International Judo Federation's [O-uchi-gari](https://judo.ijf.org/techniques/O-uchi-gari) and [O-goshi](https://judo.ijf.org/techniques/O-goshi) illustrate the two throw patterns. The trip and turn use distinct entry, weight-transfer and release poses, with a shared game-specific escape window.

The older clients use modified [Momentum Human Rig](https://github.com/facebookresearch/MHR) bodies and the legacy portrait. See [asset credits](assets/CREDITS.txt). The simulation retains the skeleton measurements and sparse support points from those meshes. Unreal also reads fitted sole measurements. Clothing can still intersect at close range.

## Build the legacy clients

The repository includes the assets, not the generated apps, compiler downloads or deployment credentials. Start with Xcode command line tools, Python 3.10 or newer and the [Sokol shader compiler](https://github.com/floooh/sokol-tools-bin). Set `SHDC` to the path of the executable or put it at `.build/sokol-shdc`. For web targets, activate the [Emscripten SDK](https://github.com/emscripten-core/emsdk) (demo version 7.0.5). For example, with both compilers on your path:

```sh
make -j8 mac SHDC=sokol-shdc
make -j8 web SHDC=sokol-shdc EMXX=em++
python3 -m http.server 8080 --directory dist --bind 127.0.0.1
```

The optional Lakebed build uses lighter models and textures with the same fight code and collision shapes. To build it, install Node/npm, run `python3 -m venv .build/venv` and `.build/venv/bin/python -m pip install numpy pillow`, then `make lakebed SHDC=sokol-shdc EMXX=em++`.

## Rebuild the legacy clients on the demo Mac

Run `PATH=/opt/homebrew/bin:$PATH make -j8 all lakebed` from the project root. `make mac` and `make web` build the full-detail app and standalone HTML independently. `make lakebed` packs the compact client and checks the anonymous artifact; it does not deploy. The prepared toolchain uses Apple Clang, `.build/sokol-shdc`, `.build/emsdk`, `.build/venv` with NumPy and Pillow, and Node/npm. Mesh optimization runs outside the Lakebed capsule. The game assets are already built; no source-model downloads are needed to play or compile.

For a local compact preview after building, run `cd lakebed && npx --yes lakebed@0.0.41 dev --port 49372`. Keep `.lakebed` private. See [Lakebed limits](https://docs.lakebed.dev/limits/) for hosting quotas.
