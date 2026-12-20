# First Exchange on Mac

This is a private, local test of the Unreal game. The Desktop game, reference install and their save library stay in place. Use an isolated checkout with the full assets. Read the project instructions and run `./combate doctor` in the installed checkout first. The shipping app needs an Apple silicon Mac on macOS 14 or newer.

## Reproduce the input checks

From the isolated checkout, choose a new scratch directory. Use the installed Python 3.15 where available.

```sh
work="$(mktemp -d /private/tmp/combate-playtest.XXXXXXXX)"
export COMBATE_NATIVE_JOBS=1
dir=unreal/Source/FightClub/Private
nice -n 17 make .build/support_mesh.h
nice -n 17 clang++ -std=c++20 -O1 -ffp-contract=off -Iengine -I.build -I"$dir" \
    unreal/playtest/check.cpp "$dir"/{CombatPresentation,CombatSession,ExchangeFormat,FightSimulation}.cpp \
    -lz -o .build/check-playtest
.build/check-playtest
./combate --no-upload test "$work/guided" --suite none --pack unreal/playtest/exchanges.json --mirrors -j 1
```

The checker can also take one or more .cmb paths. It compares the decoded original to a fresh simulation of every tick using the current code and both current rigs. Use the matching build for exact reproduction. A changed simulation can legitimately differ from an older recording.

## Review a landing

From the title, press T followed by 0 and the left bracket key. The last built-in Fight Studio scene loops a forward sweep, a held grounded recovery and the stand-up. The scene works with or without a previous exchange. W and S tilt, A and D orbit, Q and Z adjust height, minus and equals control zoom, and R resets. Check an angle near the floor as well as an overhead view. Camera changes should leave the replay tick, mode, inputs and tuning alone.

```sh
./combate --no-upload test "$work/ground" --suite none --pack unreal/playtest/ground.json --mirrors -j 1
.build/check-playtest "$work/ground"/part-1/*.cmb
./combate inspect "$work/ground" --app "$app" --no-daemon --rig --output "$work/recorded"
./combate inspect "$work/ground" --app "$app" --no-daemon --rig --resimulate --output "$work/preview"
./combate compare "$work/recorded" "$work/preview" --strict
```

Use the extracted app path from the packaging step below. The torso reports track central patches of the actual fitted skin and clothing. Compare heights and patch separation over ticks 80 through 330 in rest-on-mat. Check the pin entrance, loaded interval and release in pin-pressure. In backward-stop, first confirm a knockout in the event log since half of these matchups serve as standing controls. Compare original captures to their own recorded results before resimulating them with changed physics.

Chest excursion is an animation and contact estimate derived from the fighter's simulated breathing phase. It reduces under load and blends out during recovery. The capsule approximates front expansion with a larger radius and a forward shift. Bone scaling compensates at the upper chest to preserve the head and arm chains. These checks do not establish medical breathing rates or collision accuracy for every posture.

## Prepare a separate local copy

Use a new directory for each build, archive and extraction. Run the Mac readiness check first. Keep one low-priority build in flight. Do not regenerate the file lists just to make an audit pass.

```sh
installed=/Users/mattferoz/Developer/Combate-Local/dist/Current/FightClub.app
python3.15 unreal/playtest/build.py "$work/shipping"
nice -n 15 python3.15 unreal/playtest/archive.py "$work/shipping" "$work/private" \
    --installed "$installed" --check "$work/Extracted copy"
app="$work/Extracted copy/Combate Playtest/Combate Playtest.app"
./combate captures --app "$app"
./combate inspect "$work/guided" --app "$app" --no-daemon --resimulate --rig --output "$work/fitted"
```

The build locks the two fictional fighters and their content. The archive compares cooked inventories, checks loose and extracted files, adds notices, and verifies both local signatures after extraction. Read `Review/audit.json` outside the ZIP. Preserve the archive, private review and input manifest separately from scratch.

Double-click the extracted app in Finder. Follow Start Here. Check both keyboard layouts, save with Tab, quit and reopen. Tab at the title opens the latest save. Brackets browse and G reveals the selected file. Check a saved exchange in the matching standalone checker and run the fitted inspection with and without `--resimulate`. Compare frame, rig and issue reports. Avoid concurrent runs in the same sandbox.

A local digest or signature check does not establish rights, privacy compliance or permission to distribute. Keep this archive private. External distribution needs owner review of licenses, credits, entitlements, privacy declarations, Developer ID signing, hardened runtime, notarization and fresh-machine launch. Never bypass a macOS warning.
