# Combate in Unreal

The Unreal 5.9 game renders two original MetaHumans. The Grappler is shaved and wears a gi. The Striker wears training gear. Both run on the 60 Hz combat simulation. The two roster files in `assets/` supply each fighter’s joint measurements and sampled surfaces. During preparation, `launch.py` checks the rigs and generates the shared support mesh. Unreal uses its own skeletal meshes, faces, body DNA, hair and clothing.

On a Mac with the packaged game, run `./Play.command` from the project root. For a second game with separate saves use `./combate play --instance sparring`. See the [CLI guide](../combat/CLI.md) for capture, replay, inspection and testing. This local Development build runs without the editor. A fresh clone requires the build below.

## Fighter select

Choose a mode at the title, then press Enter. Left and right change your fighter, up and down change the opponent. In Versus, A / D change Player 1 and the left and right arrows change Player 2, or each controller changes its own fighter with left and right. Press Enter or A / Cross to start. You can also click the fighter names and the start button.

Both sides can choose the same fighter. The second Grappler wears a blue gi and the second Striker wears ivory and teal. Outfits stay with their fighter when the camera turns and remain colored in Clay view. Control columns, training prompts and results use each outfit’s primary color. Escape or the controller menu button opens pause. Choose Fighter select to start over with a new matchup. In training, move right in pause to reach the training tools. Command-line studies, drills and clip captures bypass fighter select.

## First build

Install Unreal Engine 5.9 with **MetaHuman Creator Core Data** in Epic Games Launcher. Install Git LFS, Python 3.10 or later and the platform C++ toolchain. Use Xcode with Metal tools on Mac. On Windows use Visual Studio C++ build tools with a Windows SDK. Close the project and workshop editors before regenerating assets.

On macOS, run these commands at the repository root.

```sh
git lfs install --local
git lfs pull
python3 -m venv .build/venv
.build/venv/bin/python -m pip install numpy scipy pillow
python3 unreal/launch.py --build-only
python3 unreal/launch.py --play
```

The equivalent PowerShell commands follow. The Windows build has not been tested for this revision.

```powershell
git lfs install --local
git lfs pull
py -3 -m venv .build\venv
.build\venv\Scripts\python.exe -m pip install numpy scipy pillow
py -3 unreal/launch.py --build-only
py -3 unreal/launch.py --play
```

The first build can take several minutes. [Fighter Workshop](../workshop/README.md) assembles the two finished Creator assets locally with the UE Optimized High pipeline. The launcher stages both Blueprints and their dependencies, builds the editor module, fits clothing and soles, then generates arena materials. The saved sources contain the rig and texture data for this roster. A normal rebuild needs no new cloud rigging request.

## Launch options

`--prepare` stages measurements, support data and texture inputs without starting Unreal. `--build-only` includes the roster and all generation steps. `--play` builds and opens the standalone game. Omit the option to open the editor and press Play. The arena is created at runtime, so the initial editor map is empty.

For a custom installation, pass `--engine /path/to/UE_5.9` or set `UE_ROOT` to the folder containing `Engine`. On Mac, check `~/Library/Logs/Unreal Engine/CombateEditor` for logs. Generated content under `unreal/Content/{CombatData,MetaHumans,FightGear,Arena}` and `unreal/Intermediate/Combate` stays local.

### Dojo

Run `python3 unreal/launch.py --play` for the padded dojo. Add `--harbor` for the original waterfront stage, or pass `-FightHarbor` directly to the game.

The pads follow the circular movement limit with 39 cm of clearance for the body. The simulation constrains fighter centers and removes outward velocity at the edge. Extended limbs can still cross the pads. The mat estimates pressure from sole clearance, body capsules, fighter mass and incoming fall speed. Its surface compresses and recovers with damped springs. Combat still uses a fixed support plane, so the foam response does not affect balance or damage.

## Inspect a kick

Run `python3 unreal/launch.py --study 6 --capture` to stop at the body kick's first impact and save a PNG in Unreal's screenshot directory. Use `--stop` to pause without saving. The packaged executable takes `-FightStudy=6 -FightStop -FightCapture`. Study IDs follow the rows of the controls panel from 1 to 11.

Press `,` to rewind and `.` to advance one tick. Press `Esc` to resume. The pause menu has the camera, clay, stop on impact, Move study, frame meter and contact shapes. With a fighter camera, drag to rotate, right-drag to pan and scroll to zoom. Click an earlier meter column to branch from that tick.

## Controls

Choose a mode in the title list. `Esc` pauses and resumes. Everything else is in the pause menu, with the training tools to the right. During a fight only five keys do more than fight: `Esc`, `T` to reset or retry, `,` and `.` to step in Training, and `Tab` to save a replay. Paused, `,` and `.` step even if you gave those keys to your fighter.

| Action | Solo | Shared P1 | Shared P2 |
| --- | --- | --- | --- |
| Move | WASD | WASD | Arrow keys |
| Guard / duck | Space / Left Shift | Space / Left Shift | L / Right Shift |
| Jab / cross | U / I | F / G | J / K |
| Low / body kick | J / K | V / B | N / M |
| Throw / escape | Y | R | U |

At close range, press Throw to take a grip. The Grappler then picks a throw: Jab for the body drop, Cross for the hip throw, Low for sasae or Kick for Osoto-gari. The Striker clasps behind the head and picks Low for a knee or Jab for a hook. A direction pressed with Throw is remembered.

Forward plus Body Kick selects a push kick. Back plus Low selects a short knee. P2 can hold `L` to brace, tap a sidestep near landing to roll, hold Duck to stay down or press left or right to rise faster. A standing fighter can kick a grounded opponent within reach. P1 can tap `R` again when prompted, hold `Space` for pressure and match one bridge direction. P2 can tap `U` early or use `↑` or `↓` with `U` for a bridge. See [ground options](../README.md#close-range-play) and the [offline frame guide](../frame-data/index.html).

## Release the Mac app

Merge to `main`, update the prepared checkout that holds `dist/Current` to it and run `./combate release`. It runs every fight check, packages, stamps the version on the title screen, compares the packaged game with the simulator, installs it here, publishes it to other Macs and pushes a `v` tag. Versions are `0.2.0`, `0.2.1` and so on. A release adds one to the last number, `--minor` starts the next `0.N.0` for a big update, and `1.0.0` ends the beta. The release from December 22, 2026 kept its date and counts as `0.1.0`. It stops before packaging if the checkout is not a clean `main`, a check fails, or a game or Unreal build is open.

```sh
./combate release --candidate
./combate release --list
./combate release --minor
./combate release --rollback 0.2.0
```

A candidate packages any commit into `.build/candidate` and never publishes or tags. The last three versions stay available. Rolling back needs no build. Both Macs start the chosen version the next time they open the game.

Git does not track the generated arena, clothing and MetaHumans. After changing their scripts, run `./combate build editor` before a release.

## Rebuild the Mac app

For the first build after the rename, run `./combate build editor` and use a clean cook (`bash unreal/package-local.sh --clean-cook`). The Mac game uses `com.matthewferoz.combate`. When moving from an older build, copy the saved captures and named sessions from its `Data/Library/Application Support/Epic/Combate` folder to the same location in the new container. Preserve any existing files there. Keep the launcher current when switching between releases. The first update can download the full content pack because the package paths changed.

To package by hand, run `bash unreal/package-local.sh` from the prepared project. It prints an isolated candidate path. Before installing, test that executable with a fresh user directory and the Mac launch flags in [Play.command](../Play.command). Check the title, selection, both input layouts and gameplay. Exercise `-FightDrill=recover`, `-FightDrill=guard-reply` and `-FightDrill=knee-limp`. Use `-FightSwap` and `-FightP2` for the other fighter and slot.

After verification run `python3 unreal/install-local.py /path/to/candidate/Mac/Combate.app`. This moves the candidate into `dist/builds` and switches `dist/Current` atomically. The Desktop shortcuts resolve through `dist/Combate.app` to [Play.command](../Play.command). An open match continues on its original build. Keep the previous directory until it is unused. No release, upload or other checkout is involved.

To play on another Apple silicon Mac on the same Tailscale network, run the command printed at the end of a release. It puts Combate on that Mac’s Desktop. Each start downloads what changed since the last one, with a progress window, and still works offline. If a download fails, the version already there starts. For a new address, run `python3 unreal/share-mac.py URL` once, where URL serves `~/Previews/combate`.
