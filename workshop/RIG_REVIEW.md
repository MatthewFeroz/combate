# Fighter rigs and motion · December 16, 2026

The shoulder appeared to separate during hooks. There were two questions to answer. Did the arm move discontinuously in the fight simulation? Did the skin or sleeve lose its shape around a valid joint pose? The project now tests those separately.

## Playable bodies

Both playable characters come from [MetaHuman Creator assembly](https://dev.epicgames.com/documentation/en-us/metahuman/assembly). The [workshop](README.md) stores the editable sources. The game uses UE Optimized High, a native animation instance, post-process Blueprints and fitted skeletal outfits. [FighterPose.cpp](../unreal/Source/FightClub/Private/FighterPose.cpp) solves each limb against its own bind lengths and passes shared joints to the face. [FighterSurface.cpp](../unreal/Source/FightClub/Private/FighterSurface.cpp) removes only the Grappler's scalp groom and uses cards for the remaining grooms.

Both body skeletons reported 342 bones and shared 32 joints with their respective faces. The packaged Mac game loaded the two distinct body DNA assets, body post-process classes and outfits. A separate editor test replayed a 0.86 m hook at tick 14. Toggling body correctives on an identical pose moved the lead scapular helper by 4.21 mm for the Grappler and 3.03 mm for the Striker in both player slots. Wrist displacement and residual scapular displacement after re-enabling were zero at the measured precision. This establishes a real corrective response at the tested LOD. Check it again if LOD settings change. [Epic documents the LOD controls here](https://dev.epicgames.com/documentation/en-us/metahuman/the-metahuman-component-for-unreal-engine).

## Why the earlier hook could still pop

- The [older mesh pipeline](../tools/anatomy.py) selects 17 joint landmarks and 115 skin transforms. Its corrective samples cover an elbow bend, one shoulder pose and a grip. The [runtime shoulder weight](../engine/Deform.cpp) depends on the upper arm's forward projection. A sideways arm receives about 5% of that correction. Shirt triangles could also start compressed in the bind pose. Increasing one weight made some folds worse.
- In earlier 60 Hz hook captures at 0.86 m the pelvis traveled about 38 and 41 mm horizontally while the base moved less than 1 mm. The chest turns and the body shifts over the feet. An interrupted hook against a simultaneous jab produced an elbow step of 126 and 83 mm respectively. The larger step occurred with only about 2 mm of shoulder movement. A connected skeleton can still jump between samples.
- An early standalone retargeting experiment reversed the forward direction. Matching distances to a reversed target gave misleadingly small errors. Check handedness, toe and chest orientation, wrist travel and planted contacts in the rendered game. The live world transform and the local skeleton basis serve different purposes.

## Production references

[Bandai Namco's Tekken 8 presentation](https://speakerdeck.com/bandainamcostudios/cedec2024-tie-quan-8dejin-hua-sitabu-zhu-gu-tosonoying-yong-li-noshao-jie) describes pose-dependent helper bones. [Shoulder measurements](https://pmc.ncbi.nlm.nih.gov/articles/PMC2657311/) support checking clavicle and scapula motion as the direction of arm elevation changes. Neither source specifies a lead hook trajectory for these two fighters.

[Sega's production interview](https://www.famitsu.com/article/202606/77387) describes motion designers and programmers working together. The available material does not establish the engine or contact algorithm used for Crossroads. [Epic's Motion Matching](https://dev.epicgames.com/documentation/en-us/unreal-engine/motion-matching-in-unreal-engine) can select poses from an animation library. Hand contact, weight transfer and interruption still need explicit checks. The present game uses procedural combat motion. It has no captured fighter performance library.

For the next comparison, run a clean hook at 0.86 m, standing guard at 0.72 m, a miss at 1.22 m and a simultaneous jab at 0.86 m. Repeat on both sides. Track the planted forefoot, heel, pelvis, elbow plane and grip surfaces through the first unfrozen tick and recovery. Inspect the same pose in normal materials, clay and joint guides. See [motion review](../MOTION_REVIEW.md) for measured limits.
