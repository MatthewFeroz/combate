# Build Combate in Unreal Engine 5.9

To play the original roster, use the [Mac preview](https://github.com/MatthewFeroz/combate/releases/latest). A source checkout can run the [combat lab](../combat/README.md) and generate frame data by itself. Rendering the game requires two compatible MetaHuman assemblies.

## Prepare a local roster

Install Unreal Engine 5.9 with MetaHuman Creator Core Data, Python 3.10+ and the platform C++ toolchain. On Mac, install Xcode with its Metal toolchain. For a custom engine location, set `UE_ROOT` to the folder containing `Engine`.

1. Open [Fighter Workshop](../workshop/FighterWorkshop.uproject) in Unreal. Create two characters named `Fighter01` and `Fighter02` in `/Game/SourceRoster`. Use original or appropriately licensed characters. The simulation expects a 1.77 m Grappler and a 1.89 m Striker.
2. Equip each with the standard MetaHuman default garment. Use the default body and face skeletons. The fitter reads the separate outfit mesh and uses the body's bone order, bare feet and reference pose. Keep dimensions close to the target roster. An arbitrary outfit, different topology or extreme proportions can break the fit.
3. Complete each character's rig and high-resolution textures in Creator. Save both assets and close the editors. The local assembly script expects the finished Creator data. It does not submit character data to Epic.
4. Run the following commands from the repository root.

```sh
python3 -m venv .build/venv
.build/venv/bin/python -m pip install numpy scipy pillow
python3 unreal/launch.py --build-only
make play
```

The launcher runs [assemble.py](../workshop/assemble.py) if needed, using UE Optimized, High quality and AnimBP. If you already have compatible assemblies, put their self-contained folders under `workshop/Content/MetaHumans/`. Each folder must retain its original Unreal asset paths. For example, the launcher checks these packages for the Grappler.

```text
Fighter01/BP_Fighter01
Fighter01/Body/SKM_Fighter01_BodyMesh
Fighter01/Body/SKM_Fighter01_BodyMesh_DNA
Fighter01/Clothing/Fighter01_Outfits
Fighter01/Face/SKM_Fighter01_FaceMesh
Fighter01/Face/SKM_Fighter01_FaceMesh_DNA
```

Include their dependencies. Repeat for `Fighter02`. The launcher reuses existing assemblies under `unreal/Content/MetaHumans`. Use a clean checkout for a different roster. All generated assets remain local. The public `.rig` files contain combat measurements. Replacing the rendered fighters alone does not recalibrate contact or reach.

## Run and inspect

- `python3 unreal/launch.py --prepare` prepares the arena textures and combat data without opening Unreal.
- `python3 unreal/launch.py` opens the editor. Press Play on the empty entry map to build the dojo at runtime.
- `python3 unreal/launch.py --play --harbor` opens the alternate harbor stage.
- `python3 unreal/launch.py --study 6 --stop` starts directly in the body kick study and pauses on contact. Add `--fighter striker` or `--orbit 32` to change the view. Use `--capture` for a screenshot.
- `python3 unreal/launch.py --measure` writes marker offsets against the fitted meshes to `.build/combat/contacts.csv`.

Use `make package-mac` to run the combat and guide checks, build the editor, cook a Shipping game, verify its local signature and create a ZIP with a SHA-256 checksum. It targets the local Mac architecture. Use a fresh output folder for each build, such as `make package-mac ARCHIVE="$PWD/dist/test-02"`. This step runs locally and performs no upload or notarization.

The preview was built on Apple silicon. The Windows launcher path and replacement character combinations have not been verified for this preview.
