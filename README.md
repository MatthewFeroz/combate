# Combate

[Download the Mac preview](https://github.com/MatthewFeroz/combate/releases/latest) · [Frame data and replays](https://matthewferoz.github.io/combate/) · [Build with Unreal Engine 5.9](unreal/README.md)

Combate is a local fighting game with two original MetaHuman fighters. Try a jab into a cross, step out of line or close the distance for a throw. The Grappler wears a gi and has two extra clinch finishes. The heavier Striker leads with the right hand.

## Play on Mac

Use the **Mac ZIP** in the release assets. Review the [preview terms](PREVIEW-TERMS.txt), unzip the download, move **Combate.app** to Applications and open it. The app includes the playable fighters and requires no editor.

The preview targets Apple silicon and declares macOS 14 as its minimum. It is locally signed and has no Apple notarization. macOS may block it on first launch. Verify the ZIP against the SHA-256 on the release page. [Apple explains how to check an app from an unidentified developer](https://support.apple.com/guide/mac-help/mh40616/mac).

Choose a mode with the arrow keys and press **Enter**. The default is **Fight CPU**. You can also press **3** for a CPU match, **2** for local versus or **1** for training. Press **H** for controls and **Esc** to pause.

| Action | Player 1 | Player 2 |
| --- | --- | --- |
| Move and sidestep | WASD | Arrow keys |
| Guard | Space | L |
| Crouch | Left Shift | Right Shift |
| Jab / cross | F / G | J / K |
| Low kick / body kick | V / B | N / M |
| Throw / escape | R | U |

Hold back and tap Jab for a lead hook. Move toward the other fighter and tap Throw to clinch. In a clinch, choose Low for a knee or Throw for a trip. The Grappler can also use Jab for a sweep or Cross for a shoulder throw. Guard to brace for landing, sidestep to roll or tap Throw to escape a pin. A pin gives temporary control.

The upper line shows vitality. The lower line shows stamina. A body-part label identifies the main injury. In training, the center number shows distance in metres. In a match it shows seconds left in the round.

## Study an exchange

In training, press **7** to enter Move Study and select a move with its normal input. Use **6** to stop on contact, **8** for the frame meter, comma to rewind and period to step forward. Press **Esc** to resume. Press **7** again to practice linked punches in normal training.

The [frame guide](https://matthewferoz.github.io/combate/) measures the same C++ simulation used by Unreal. The first input is frame 1. A move with nine startup frames can first connect on frame 10. The original demonstration clips use the harbor stage. The playable preview defaults to the dojo.

## Work with the source

Run these from the repository root with Python 3.10+, Make and a C++20 compiler. This path needs no Unreal installation or character assets.

```sh
make
make check-frame-data
```

The default build compares 19 drills across both fighters and both player slots. It also measures the guide and checks the recordings. Open [docs/index.html](docs/index.html) locally or read the [combat lab notes](combat/README.md) for known motion and contact issues.

The public source includes the combat simulation, Unreal module, dojo, HUD, fitting tools and guide. The editable character sources and generated Unreal assets stay outside Git. To run your own editor build, follow the [roster setup](unreal/README.md). See [contributing](CONTRIBUTING.md) for the move and guide checks.

[Credits and notices](assets/CREDITS.txt) · [Mac preview terms](PREVIEW-TERMS.txt)
