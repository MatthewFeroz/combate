# Working on Fight Club

Use the private repository with Git LFS enabled. The playable Unreal baseline is on `fight-club/metahuman-playable` until it reaches `main`. Fetch both branches and check the intended base and local changes before editing. Follow [AGENTS.md](AGENTS.md) and [the motion log](MOTION_REVIEW.md).

- Start each independent change on a separate branch. Open a focused review PR against the branch containing its prerequisites. Describe the behavior, exact inputs, observed results and remaining gaps. Leave merges and publishing to the owner.
- Use `git lfs install --local`, `git lfs pull` and `git lfs fsck` for the two editable [Creator sources](workshop/README.md). Keep generated Unreal content, local builds and temporary captures out of commits. Keep the portrait and the frame guide private.
- Follow the [Unreal setup](unreal/README.md) for the current game. The older Metal and web clients share the fight logic. Verify changes in the client they affect. Use a separate output directory for competing builds.
- Run `make frame-data` from the repository root after changes to combat timing, reach, inputs or rules. This target needs Python 3 and a C++20 compiler, with Clang as the default. It updates `frame-data/data.js`. Check the [guide](frame-data/index.html) locally for both fighters, including linked punches and ground actions. The stills in `frame-data/moves` are separate Unreal captures. Refresh affected stills when poses or outfits change. Run `python3 tools/clips.py` to re-record the clips beside them from the same measured inputs.
