# Working on Combate

Use the private repository with Git LFS enabled. Use `fight-club/combined` as the local playable baseline on this Mac. Include verified work here before switching the [local app](unreal/README.md#rebuild-the-mac-app). The remote playable baseline remains `fight-club/metahuman-playable`. Fetch both branches and check the intended base and local changes before editing. Follow [AGENTS.md](AGENTS.md) and [the motion log](MOTION_REVIEW.md).

- Start each independent change on a separate branch. Open a focused review PR against the branch containing its prerequisites. Describe the behavior, exact inputs, observed results and remaining gaps. Leave merges and game releases to the owner.
- Use `git lfs install --local`, `git lfs pull` and `git lfs fsck` for the two editable [Creator sources](workshop/README.md). Keep generated Unreal content, local builds and temporary captures out of commits. Keep the portrait, source and game assets private.
- Follow the [Unreal setup](unreal/README.md) for the current game. The older Metal and web clients share the fight logic. Verify changes in the client they affect. Use a separate output directory for competing builds.

## Frame guide

Include the guide update in every PR that adds a move or changes inputs, timing, reach, rules or motion. Use Python 3.9+ and a C++20 compiler from the repository root.

1. Add the move to Move Study or the relevant contextual scenario in [the generator](tools/frame_data.cpp). It reads standing moves from `studyCommands`, strings from `boxing` and clinch choices from simulated inputs. Give new ground actions a measured scenario and a replay. Check every eligible fighter.
2. Run `make frame-data` to regenerate `frame-data/data.js`. Review the changed numbers and controls. Check each new or visibly changed card in `frame-data/moves`.
3. Refresh affected recordings from the same game build. The Unreal capture tool accepts individual names, for example `python3 tools/clips.py 1-jab 2-jab`. It needs Pillow and the existing clip encoder. Use `python3 tools/clips.py --module-only` to reuse the prepared roster and arena for a complete capture. It generates the WebP posters from the same takes and updates `recordings.json` after checking the replay results. Include the changed clips and recording hashes in the PR. A changed pose or outfit needs visual review even when inputs and hit reports stay identical.
4. Run `make check-frame-data` and open [the offline page](frame-data/index.html). The check compares fresh measurements, card IDs, controls, media paths and the hash of each clip with its recorded inputs and impacts. It also runs after the combat lab passes. Watch the complete changed moves, check pause and compare each poster with the video.

After merge, run `make publish-frame-data` from the current playable branch or `main` with Git and GitHub CLI authenticated. This is the explicit public release step. It checks the guide again and pushes only the HTML, styles, scripts, font and license, versioned data, referenced WebPs and MP4s and an empty `.nojekyll` to [the separate Pages repository](https://github.com/MatthewFeroz/fight-club-frame-data). Never push a game branch there. Verify the new cards and playback on [the live guide](https://matthewferoz.github.io/fight-club-frame-data/) signed out. GitHub Pages can cache the entry page for ten minutes.
