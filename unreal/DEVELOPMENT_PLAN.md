# Fight Club in Unreal Engine 5.9

Research and proposed build order · December 15, 2026

This plan predates the MetaHuman build. See the [current roster and setup](README.md) and [rig findings](../workshop/RIG_REVIEW.md).

The [production plan](PRODUCTION_PLAN.md) defines the first playable exchange, the 128-agent review strategy and the acceptance tests for the next build.

**Keep one C++ fight simulation. Use Unreal for desktop rendering, input, tools and audio.** A blocked kick should be understandable from the position of the foot, forearm and supporting leg with the HUD, sound and camera shake turned off. That is the first demo standard.

## What the studios actually built

**Tekken 8.** Bandai Namco Studios' [character rendering presentation](https://speakerdeck.com/bandainamcostudios/ya-dao-de-kiyarakutashu-xkasutamaizushu-wogemuenzindeshi-xian-tie-quan-8-kiyarakutagurahuitukusushi-li) describes UE5 with daily performance checks, without Lumen or Nanite. Its [effects presentation](https://speakerdeck.com/bandainamcostudios/cedec2025-tie-quan-8-unreal-engine-5-niagaraniyorukai-fa-shi-li-tozui-shi-hua-60fpswoshou-ru) details fixed 60 fps, explicit GPU budgets and shader pipeline preparation. Those are production choices for their hardware and UE version, not guarantees for our Mac.

Their [corrective rig talk](https://speakerdeck.com/bandainamcostudios/cedec2024-tie-quan-8dejin-hua-sitabu-zhu-gu-tosonoying-yong-li-noshao-jie) reports 34 to 245 full-body helper bones. One example maps elbow bend and wrist twist to artist-authored corrections. These preserve shape, not 245 independent physical joints. They also separated [outfit fitting from muscle deformation](https://speakerdeck.com/bandainamcostudios/tie-quan-8-kasutamaizukiyarakutanotamenoduo-zhong-rigusisutemu-fu-za-najin-rou-biao-xian-toda-liang-sheng-chan-noliang-li) and built [GPU cloth driven by skeletal colliders](https://speakerdeck.com/bandainamcostudios/tie-quan-8-noyao-remonobiao-xian-wozhi-etanei-zhi-kurosusimiyuresiyon). None of those talks establishes how their hit detection or balance works.

**Virtua Fighter.** Sega confirms [Dragon Engine for VF5 Ultimate Showdown's visual rebuild](https://blog.playstation.com/2021/05/31/virtua-fighter-5-ultimate-showdown-remaking-a-legend/). That is not evidence of the engine behind [Virtua Fighter Crossroads](https://crossroads.virtua-fighter.com/en/). I found no first-party confirmation of Unreal for Crossroads. Producer Riichiro Yamada describes [motion designers working with programmers](https://www.famitsu.com/article/202606/77387), [keeping foot positioning meaningful](https://automaton-media.com/en/interviews/new-virtua-fighter-project-is-fully-aiming-for-goty-a-game-thats-fundamentally-fun-beyond-the-confines-of-the-fighting-game-niche/) and [refusing to interrupt control for visual spectacle](https://automaton-media.com/en/interviews/interrupting-gameplay-for-visual-flair-is-unacceptable-in-a-fighting-game-new-virtua-figther-project-producer-talks-about-the-titles-pursuit-of-reality/). The [announced systems](https://www.gematsu.com/2025/09/virtua-fighter-new-project-details-battle-system-gameplay-rules) include fluid defense and regional damage. These are useful interaction references, not a published physics algorithm.

## Desktop integration

The [project](FightClub.uproject) builds the current working tree's simulation through [FightSimulation.cpp](Source/FightClub/Private/FightSimulation.cpp). Fighter 01 and fighter 02 share the original 60 Hz simulation with four physics slices per advancing tick. [Ringside.cpp](Source/FightClub/Private/Ringside.cpp) sends the CPU-skinned positions, normals, portrait coordinates and colors to Unreal. [The launcher guide](README.md) covers the packaged Mac app and Move Study captures.

## Build order and acceptance checks

### 1. Verify the desktop port

The Unreal viewport routes both keyboard layouts and two gamepad slots. The session records direction when the attack is pressed. A forward sample followed by a neutral kick at 120 Hz now selects the body kick. A simultaneous forward kick still selects the push kick. A stall over 250 ms pauses active matches. Startup and automatic study playback discard large loading stalls.

The Mac editor build exercised impact stop, stepping, rewind, collision guides, CPU rounds, swapped fighters and simulated pad inputs. Remaining checks include physical two-pad play, unplugging devices, audio playback through speakers, full input latency and Windows packaging.

### 2. Prove weight and contact in one exchange

Use two original fighters with different proportions, plain clothes and a neutral, well-lit floor. Start with approach, jab, guarded body kick and return to stance. Branch into retreat and miss, sidestep, interruption, short knee, clinch, trip, floor impact and a braced rise or roll. No forced sequence: either player can change the outcome.

- Use licensed or commissioned paired motion references across a whole exchange, including failed entries and recovery. Use the timing and support changes as references. Author editable poses in Control Rig, then export any gameplay-relevant motion into the shared solver. Never let a render-only rig move the striking or blocking surface independently.
- At each slice, carry root velocity and angular motion through support changes. Track each planted foot, pressure transfer and the body's estimated mass center. If support fails, take a step or lose balance. Do not stretch a limb or slide the target into range. Distinguish a blocked strike from a miss by the actual contact surface.
- Reproduce the [current motion cases](PRODUCTION_PLAN.md#start-with-these-recorded-cases) against the [motion log](../MOTION_REVIEW.md). Check every consecutive frame through recovery from side, overhead and reverse views and watch the exchange at full speed. Measure joint lengths, plant drift, surface penetration, contact gaps and unsupported frames.

### 3. Improve the fighters before dressing the arena

Keep the CPU output as a reference. Prototype one [GPU-skinned skeletal mesh](https://dev.epicgames.com/documentation/en-us/unreal-engine/skeletal-mesh-rendering-paths-in-unreal-engine) driven from the same solved pose. Compare skin and fabric against the existing dual-quaternion output at the shoulder, wrist, hip and knee. Standard skinning may change the silhouette. If it fails, preserve the custom deformation in a GPU path instead of accepting mismatched contact. Keep a CPU reference for contact probes; never wait for a GPU readback during play.

Author corrective shapes for the poses that visibly collapse. Add skin, fabric and shoe materials, separate roughness and normal detail, directional light and grounded shadows. Start with fitted clothing and test limited secondary cloth only after contact holds. Do not hang delivery on Epic's [experimental Pose Driver](https://dev.epicgames.com/documentation/en-us/unreal-engine/pose-driver-in-unreal-engine) or [beta Deformer Graph](https://dev.epicgames.com/documentation/en-us/unreal-engine/deformer-graph-in-unreal-engine) without testing the packaged Metal path.

### 4. Earn the competitive demo

Use [Unreal Insights](https://dev.epicgames.com/documentation/en-us/unreal-engine/unreal-insights-in-unreal-engine) and [Rewind Debugger](https://dev.epicgames.com/documentation/en-us/unreal-engine/animation-rewind-debugger-in-unreal-engine). Target 60 presented fps at 1080p on this Mac, 16.67 ms per frame. Log game thread, render thread, GPU, missed frames and physical button-to-screen latency separately. Profile cold shader loads and ten minutes of repeated close exchanges. Reduce effects and stage cost before reducing simulation fidelity.

Expand the proven pipeline to every move, both rigs and sides, including wall pressure, pin escapes and interrupted falls. Check hits, guards, misses and interruptions in consecutive frames and at match speed. Have players call the result before showing frame data. If they cannot distinguish a block, miss or clean contact, fix the pose first. Keep the web build on the shared C++ and WebGL path; online rollback is a later project after replay parity is demonstrated.
