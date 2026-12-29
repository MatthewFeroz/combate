# Combined playtest on Mac

This is a private, local test of the Unreal game. The Desktop game, reference install and their save library stay in place. Use an isolated checkout with the full assets. Read the project instructions and run `./combate doctor` in the installed checkout first. The shipping app needs an Apple silicon Mac on macOS 14 or newer.

## Reproduce the input checks

From the isolated checkout, choose a new scratch directory. Use the installed Python 3.15 where available.

```sh
work="$(mktemp -d /private/tmp/combate-playtest.XXXXXXXX)"
export COMBATE_NATIVE_JOBS=1
dir=unreal/Source/Combate/Private
nice -n 17 make .build/support_mesh.h
nice -n 17 clang++ -std=c++20 -O1 -ffp-contract=off -Iengine -I.build -I"$dir" \
    unreal/playtest/check.cpp "$dir"/{CombatPresentation,CombatSession,ExchangeFormat,FightSimulation}.cpp \
    -lz -o .build/check-playtest
.build/check-playtest
./combate --no-upload test "$work/guided" --suite none --pack unreal/playtest/exchanges.json --mirrors -j 1
```

The checker can also take one or more .cmb paths. It compares the decoded original to a fresh simulation of every tick using the current code and both current rigs. Use the matching build for exact reproduction. A changed simulation can legitimately differ from an older recording.

## Play a CPU match

Press Return twice at the title. Use Y to take a grip, then forward, back, S or W to throw as the Grappler, or J and U to knee and hook as the Striker. Follow a landing with Y to pin. On the bottom, hold W or S and tap Y to bridge. The top player can hold Space and match a bridge once. Release Y before a second attempt. Return starts a rematch after either side wins two rounds.

For a quick timing check, use [the spar command](../../combat/CLI.md#check-cpu-throw-defense). The native checker also plays eight first-to-two matches through the menu and the game session across four lineups. One script advances to jab range and repeats the jab. The other guards on approach, attempts sweeps, pins and bridges. These are deliberate stress cases. The scores help identify repeated tactics and do not predict human win rates.

The checker starts each rematch and tests the first attack. It tries both player slots on the first eligible break tick, the last and the first late tick. It also rewinds a sparring partner to a secured grip and checks that the same delayed response replays exactly. The CPU must anticipate the initial catch to break it. A clinch follow-up does not give it another attempt. Human defenders retain the original escape rules.

## Inspect recorded expressions and pins

With the support header built as above, run the expression controls and check a current capture in both directions. The pin report uses the same replay comparison as the main checker.

```sh
clang++ -std=c++20 -O1 -ffp-contract=off -Iengine -I.build -I"$dir" \
    unreal/playtest/expression.cpp "$dir"/{ExchangeFormat,FightSimulation}.cpp -lz -o .build/check-expression
.build/check-expression "$capture"
.build/check-playtest --rib-pose "$capture" > "$work/rib-pose.csv"
```

Use a capture containing a pin for the rib report. Its hand gap is a proxy. The editor inspector separately records the nearest dressed or exposed triangle on the upper fighter. Use `pins.py` with paired fitted reports for that comparison. The shipping game omits the editor-only triangle query.

## Retry a finish

On the solo result screen, choose **Retry finish** or press T. The matching pad button is X on Xbox or Square on PlayStation. Play the last exchange against the opponent's recorded inputs. The opponent can land a different hit or miss entirely if you move. The score remains final. The two columns show the health of both fighters at the end of the original exchange and the retry.

Hold Space to guard or tap Y as the opponent reaches for a grip. During the one-second countdown the latest attack or grab tap queues for the first live tick with its original direction. Press T to start that exchange again, Esc to restore the original result or Return to rematch. On the pad use Select to retry during play, Start to return to the result, or X/Square to retry and A/Cross to rematch once the attempt ends. Tab can save an attempt. A replay opened later stays separate from the result and cannot apply a tuning change to the attempt.

The start looks back 90 ticks and can move up to 60 ticks earlier for an opening. A timeout can select the most recent event and up to one second afterward. Short rounds start at the earliest retained tick. When the original finish was a stoppage, surviving the clip ends the exercise.

Run these from the same checkout and shell as the input checks above. The second invocation includes the focused pin test plus the full match and timeout scenarios. Choose a fresh output directory.

```sh
nice -n 17 clang++ -std=c++20 -O1 -ffp-contract=off -Iengine -I.build -I"$dir" \
    unreal/playtest/retry.cpp "$dir"/{CombatPresentation,CombatSession,ExchangeFormat,FightSimulation}.cpp \
    -lz -o "$work/retry"
"$work/retry" --pin
"$work/retry" "$work/attempts"
```

## Review a landing

From the title, choose Lessons, press Esc, choose Fight studio and press the left bracket key. The last built-in Fight Studio scene loops a foot sweep, a held grounded recovery and the stand-up. The scene works with or without a previous exchange. W and S tilt, A and D orbit, Q and Z adjust height, minus and equals control zoom, and R resets. Check an angle near the floor as well as an overhead view. Camera changes should leave the replay tick, mode, inputs and tuning alone.

```sh
./combate --no-upload test "$work/ground" --suite none --pack unreal/playtest/ground.json --mirrors -j 1
.build/check-playtest "$work/ground"/part-1/*.cmb
./combate inspect "$work/ground" --app "$app" --no-daemon --rig --output "$work/recorded"
./combate inspect "$work/ground" --app "$app" --no-daemon --rig --resimulate --output "$work/preview"
./combate compare "$work/recorded" "$work/preview" --strict
python3.15 unreal/playtest/landing.py "$work/recorded" --preview "$work/preview" > "$work/landing.csv"
```

Use the extracted app path from the packaging step below. The two fitted meshes omit the covered central chest skin. The inspector reports zero samples and blank heights for that layer. The test follows the visible clothing and keeps the same vertices for each fighter throughout the exchange.

The checker compares frame, issue, rig and torso reports byte for byte in both modes. It checks 28 held intervals across 24 captures. Each sweep holds the defender on the mat from ticks 80 through 330. A pin loads the lower fighter's back and the upper fighter's chest from ticks 92 through 166, then both stand up. The backward-stop inputs produce four stoppages and four standing controls. Check the event log as well. For older captures, compare original playback to the original build before resimulating with current physics.

These review thresholds apply to this scenario pack. Depth variation must exceed 2 mm with correlation above 0.95 to the requested travel. During the hold, each step of the free surface must stay under 2 mm. The supported surface, head and pelvis must each vary by less than 1 mm. The largest step of requested expansion over the entire clip must stay below 3 mm. A support measurement is the mean of a patch, so also look at individual folds and floor contact.

Chest excursion is an animation and contact estimate derived from the fighter's simulated breathing phase. It reduces under load and blends out during recovery. The grounded defender's capsule approximates front expansion with a larger radius and a forward shift. In the top pin, fitted motion goes toward the back. Bone scaling compensates at the upper chest to preserve the head and arm chains. These checks do not establish medical breathing rates or collision accuracy for every posture.

## Review a pin

Use a build that supports pin sampling for both sets of recordings. For a single held interval, compare one replay per matchup in each folder. Include the matching pressure hold as a control. The example covers the two bridge directions, a matched post and the escape in the turn drill. Record the same trial names in separate directories before and after a change.

```sh
./combate verify-move sasae --mirrors --drill turn-pin --record "$work/sweeps"
./combate inspect "$work/sweeps/part-1"/turn-pin-*.cmb "$work/ground/part-1"/pack-pin-pressure-*.cmb \
    --editor --rig --ticks 55 191 --output "$work/fit"
python3.15 unreal/playtest/pins.py "$previous/fit" "$work/fit" > "$work/pins.csv"
```

The fitted inspector samples the area between the two front rib patches. Check the overlap count and area sampled alongside the worst vertical gap and the connected trace length. Garment folds, coverage and posture affect all four. A longer trace alone cannot tell you that two bodies moved farther into each other. The comparison checks both fighters, tick continuity, pin ownership and pressure. Use `./combate compare` on the trial directories as well to check gameplay.

The editor also measures the shortest distance from the framing hand to the opponent’s fitted torso and arms. The shipping build leaves these fields blank. Use `--editor --rig` when comparing hand gaps.

## Prepare a separate local copy

Use a new directory for each build, archive and extraction. For the cooked content comparison, use a development build made with the same Combate project name. Run the Mac readiness check first. Keep one low-priority build in flight. Do not regenerate the file lists just to make an audit pass.

```sh
installed=/Users/mattferoz/Developer/Combate-Local/dist/Current/Combate.app
python3.15 unreal/playtest/build.py "$work/shipping"
nice -n 15 python3.15 unreal/playtest/archive.py "$work/shipping" "$work/private" \
    --installed "$installed" --check "$work/Extracted copy"
app="$work/Extracted copy/Combate Playtest/Combate Playtest.app"
```

macOS creates the save container on first launch. With a new bundle identifier, open the extracted app once and quit before inspecting captures. A first offscreen request can create the container without returning frames.

```sh
./combate captures --app "$app"
./combate inspect "$work/guided" --app "$app" --no-daemon --resimulate --rig --output "$work/fitted"
```

The build locks the two fictional fighters and their content. The archive compares cooked inventories, checks loose and extracted files, adds notices, and verifies both local signatures after extraction. Read `Review/audit.json` outside the ZIP. Preserve the archive, private review and input manifest separately from scratch.

For an offscreen restart check, provide two valid captures with different durations, shorter first. Use the ground pack above or existing recordings.

```sh
nice -n 17 python3.15 unreal/playtest/restart.py --app "$app" --evidence "$work/restart" \
  "$work/ground/part-1/pack-pin-pressure-0-12-p1.cmb" \
  "$work/ground/part-1/pack-rest-on-mat-0-12-p1.cmb"
```

This launches three separate game processes using one temporary save folder. Each run renders the last tick reported by the game's latest-save path. The first opens the shorter file, the second opens the newer file and the third must recover the newer valid save even with a truncated file and an incomplete write ahead of it. The checker verifies the original file hashes. The live test below exercises creating a save, the title shortcut, bookmarks and camera input.

The optional `--evidence` flag creates a new folder for the three final frames and `report.json`. Check that the last two runs show the same pose and duration. Small rendering variations can change the PNG hashes.

Double-click the extracted app in Finder. Follow Start Here. Check both keyboard layouts, save with Tab, quit and reopen. Replays on the title opens the latest save. Brackets browse and G reveals the selected file. Check a saved exchange in the matching standalone checker and run the fitted inspection with and without `--resimulate`. Compare frame, rig and issue reports. Avoid concurrent runs in the same sandbox.

A local digest or signature check does not establish rights, privacy compliance or permission to distribute. Keep this archive private. External distribution needs owner review of licenses, credits, entitlements, privacy declarations, Developer ID signing, hardened runtime, notarization and fresh-machine launch. Never bypass a macOS warning.
