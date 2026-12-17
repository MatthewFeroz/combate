# Contributing to Combate

Start from the current `main` branch. Keep the change focused on one exchange or feature. Include the inputs, starting distance, expected result and what you observed in the playable game.

Keep source characters, personal textures, generated Unreal content, signing keys and local archives out of Git. Use your own licensed MetaHumans for [editor builds](unreal/README.md). Use original motion and art.

## Frame guide

Every new or changed move, string, clinch finish or ground action needs a measured card, a matching Unreal still and a replay for each eligible fighter.

1. Add standing moves to Move Study, punch links to `boxing` and contextual actions to the relevant scenario in [the generator](tools/frame_data.cpp). It runs the same simulation as the game. Move entries without coverage fail the generator.
2. Build the replay list with `make .build/frame_data` and `.build/frame_data --clips`. Check inputs, targets and outcomes for both fighters. The first field names the take.
3. Use the Unreal capture path in [tools/clips.py](tools/clips.py) for changed takes. Keep a WebP poster and matching MP4 in `docs/moves/` with the take name. Include the matching input and result hashes in [tools/recordings.json](tools/recordings.json). Watch the whole clip and compare the poster. A change to motion can leave the recorded inputs and impacts unchanged.
4. Run `make` and inspect the generated data. Run `make check-frame-data` to verify it without changing files. Check the guide locally, including switching fighters, pausing replays and viewing narrow screens.
5. Commit the affected guide files and recording hashes with the game change. GitHub Pages serves `/docs` from `main`, so merging the guide files updates [the live site](https://matthewferoz.github.io/combate/) without a second push. Check the changed cards on the deployed site.

The normal build, `make play` and `make package-mac` regenerate the data and page version after checking media. Pages serves the committed files. It cannot run the simulator, capture Unreal footage or repair a code-only merge.

## Motion review

Use the [combat lab](combat/README.md) to reproduce both fighters on both sides. Compare contact, a block, a miss and an interruption. At full speed and on consecutive frames, check the feet, hips, shoulders and hands from more than one angle. Preserve input control through recovery. Check the rendered surface as well as the collision shape. Report remaining differences, including motion issues the baseline already contains.
