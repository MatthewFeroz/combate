# Fight Club in Unreal

The Unreal 5.9 desktop build runs the same C++ simulation, HUD layout, camera math and sound synthesis as the other builds. The playable roster is Fighter 01 in black and fighter 02 in ivory. The internal mesh filenames `kai.mesh` and `rook.mesh` are rig identifiers. Lex's face comes from the uploaded portrait baked into `assets/kai.jpg`. It needs the portrait projection in `RingsideState.h`, separate from the shirt texture.

On the development Mac, launch the packaged game from the repository root with `open dist/Unreal/Mac/FightClub.app`. This local Development build runs without the editor. The original Metal app and the landscape web game are separate builds.

## Start on Windows

Use Unreal Engine 5.9, Visual Studio C++ build tools with a Windows SDK, and Python 3 with Pillow. From the repository root in PowerShell:

```powershell
py -3 unreal/launch.py --play
```

The launcher checks `Epic Games\UE_5.9` under Program Files and your user folder. If the editor is on another drive, use `py -3 unreal/launch.py --engine "D:\Epic Games\UE_5.9" --play`. Texture generation uses `.build\venv\Scripts\python.exe` if present.

## Start on Mac

Use Unreal Engine 5.9, Xcode with Metal tools, and Python 3 with Pillow. The texture generator uses `.build/venv/bin/python` if present. Run from the repository root:

```sh
python3 unreal/launch.py --play
```

## Launch options

`--prepare` works without Unreal and stages the two fighters and textures. `--play` prepares the data, builds `FightClubEditor`, imports changed materials and starts a standalone game window. Omit `--play` to open the editor, then press Play. The arena is created at runtime, so the initial editor map is empty.

For a custom installation, pass `--engine /path/to/UE_5.9` or set `UE_ROOT` to the folder containing `Engine`. On Mac, check `~/Library/Logs/Unreal Engine/FightClubEditor` for logs. Generated content under `Content/FightData`, `Content/FightLook` and `Intermediate/FightClub` is local to this project.

## Inspect a kick

Run `python3 unreal/launch.py --study 6 --capture` to stop at the body kick's first impact and save a PNG in Unreal's screenshot directory. Use `--stop` to pause without saving. The packaged executable takes `-FightStudy=6 -FightStop -FightCapture`. Study IDs follow the rows of the controls panel from 1 to 11.

Press `,` to rewind and `.` to advance one tick. Press `Esc` to resume. Use `4` to cycle camera targets, drag to rotate, right-drag to pan and scroll to zoom. Toggle clay with `5`, impact stop with `6`, Move Study with `7`, the frame meter with `8` and collision guides with `E`. Click an earlier meter column to branch from that tick.

## Controls

Start in training. `1` selects training, `2` local versus, `3` CPU. `Esc` pauses and resumes. `H` shows controls, `P` swaps pad assignments, `O` toggles sound, `I` opens the injury inspector and `C` starts or ends P2 recording. In training, `T` resets, `Q` swaps fighters, `Y` changes the dummy, `[` and `]` change the starting distance and `X` toggles slow motion. `Z` toggles the HUD.

| Action | P1 | P2 |
| --- | --- | --- |
| Move | WASD | Arrow keys |
| Guard / duck | Space / Left Shift | L / Right Shift |
| Jab / cross | F / G | J / K |
| Low / body kick | V / B | N / M |
| Throw / escape | R | U |

At close range, press toward the opponent plus throw to clinch. Lex can choose jab for a sweep or cross for a shoulder throw. Both fighters can choose low kick for a knee or throw for a trip.

Forward plus body kick selects a push kick. Back plus low kick selects a short knee. Back plus throw selects the turn throw. Press throw near a grounded opponent to attempt a pin. Use a fresh sidestep while grounded to roll, or press throw during a pin to escape.

## Rebuild the Mac app

From the repository root after a successful editor build and material import, run the following command. Keep the archive separate from the original Metal build.

```sh
bash "/Users/Shared/Epic Games/UE_5.9/Engine/Build/BatchFiles/RunUAT.sh" BuildCookRun \
  -project="$PWD/unreal/FightClub.uproject" -noP4 -platform=Mac -clientconfig=Development \
  -build -cook -stage -pak -package -archive -archivedirectory="$PWD/dist/Unreal" \
  -map=/Engine/Maps/Entry -unattended -utf8output -NoCodeSign
```

Unreal currently skins the two fighters on the CPU and uploads procedural meshes. The harbor uses a panoramic backdrop and baked water reflections. Contact stains use vertex colors and the simulation's droplet positions. The original renderer's per-pixel cloth shading and live floor reflections are still separate. Phone touch controls remain in the web build.
