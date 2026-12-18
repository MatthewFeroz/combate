# Fighter Workshop

## Playable roster

The two original, editable MetaHumans live under **Content → SourceRoster** in `FighterWorkshop.uproject`. Fighter01 is the 177 cm Grappler and Fighter02 is the 189 cm Striker. These are the only workshop assets tracked by Git LFS. Use `git lfs pull` and verify both files with `git lfs fsck` before the [first Unreal build](../unreal/README.md#first-build).

`python3 unreal/launch.py --build-only` invokes [assemble.py](assemble.py) when a needed assembly is missing. The workshop uses the saved rig and textures to generate UE Optimized High characters with AnimBP, in separate folders under `workshop/Content/MetaHumans`. It checks each Blueprint, outfit, body and face mesh and both DNA assets. The game stages these folders under `unreal/Content/MetaHumans` and fits its own skeletal gear. It removes the Grappler's scalp groom at runtime, preserving the editable source.

Assembly preserves existing complete folders and stops on partial ones. To retest a revised character or recover an interrupted assembly, close both editors, move that fighter's generated folders out of both projects into a backup, then rerun the build. Keep `SourceRoster` intact. See the [rig review](RIG_REVIEW.md) for motion and deformation limits.
