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
