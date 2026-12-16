# Fighter Workshop

This Unreal 5.9 project keeps editable MetaHuman studies separate from Fight Club. The two profiles approximate the game's 177 cm and 189 cm skeletons. They use default identities and provisional body composition settings. They do not recreate either fighter's likeness.

The first local studies are under **Content → CreatorFit**. Run `python3 workshop/study.py CreatorFit --measure-only` to inspect them again. On another machine, generate a new study first.

## Run a study

Install **MetaHuman Creator core data** through Unreal Engine's module options in Epic Games Launcher. Close the workshop editor before running the script. From the repository root on macOS, run

```sh
python3 workshop/study.py Fit01
python3 workshop/study.py Fit01 --measure-only
```

For a nonstandard installation set `UE_EDITOR` to the UnrealEditor executable. Use a new folder name for each generation. The first command opens the full editor for geometry export, exits, then reopens the assets in a second process to measure them. Export requires the Content Browser. Calling the exporter from a Python commandlet can crash Unreal 5.9. The second command repeats only the readback.

Open `FighterWorkshop.uproject` and browse to the study folder in the Content Drawer. Open **Study01** or **Study02** to edit a character. The **_Body** assets are skeletal geometry exports for measuring joint positions. To measure changes after editing, export a fresh body mesh under the corresponding name in a new study folder with the associated character. Measurements always use the exported mesh.

## Interpret the result

`Saved/<folder>.md` compares reference joint distances in centimetres on both sides. Creator's arm and clothing measurements use surface landmarks. The workshop reads global transforms on the exported skeleton and the bind positions in the two game meshes. A positive difference means a longer segment or wider joint span. Stored preview textures belong to the character asset.

The profiles in `create.py` were tuned by sampling Creator controls against the exported skeleton. The script reuses those settings. It does not automatically refit a changed game rig. The assets and logs stay local. No high-resolution texture request, cloud autorig, or game packaging step is involved.

Before integrating a body into gameplay, resolve the leg and shoulder differences and validate the deformed sole, knee, hand and guard against the simulation through an entire kick. Neither the report nor matching height alone establishes motion quality.
