import math
import os
import struct
from pathlib import Path

import unreal


ROOT = Path(__file__).resolve().parent
JOINTS = ("upperarm", "lowerarm", "hand", "thigh", "calf", "foot")
SEGMENTS = {"Upper arm": (0, 1), "Forearm": (1, 2), "Thigh": (3, 4), "Shin": (4, 5)}


def compare(directory, name, rig, height):
    path = f"/Game/{directory}/{name}"
    character = unreal.load_asset(path)
    model = unreal.load_asset(path + "_Body")
    editor = unreal.get_editor_subsystem(unreal.MetaHumanCharacterEditorSubsystem)
    if not character:
        raise RuntimeError(f"Missing {path}")
    textures = len(character.synthesized_face_textures_info)
    roughness = character.skin_settings.skin.roughness
    if not editor.try_add_object_to_edit(character):
        raise RuntimeError(f"Unable to reopen {path}")
    try:
        controls = {str(c.name): c.target_measurement for c in editor.get_body_constraints(character) if c.is_active}
        if abs(controls["Height"] - height) > 0.01:
            raise ValueError(f"{name} height setting was lost")
    finally:
        editor.remove_object_to_edit(character)

    skeleton = unreal.SkeletonModifier()
    if not isinstance(model, unreal.SkeletalMesh) or not skeleton.set_skeletal_mesh(model):
        raise RuntimeError(f"Missing skeletal mesh for {name}")
    data = model.get_asset_user_data_of_class(unreal.DNAAssetUserData)
    dna = data.get_editor_property("dna_asset") if data else None
    dna_path = f"/Game/{directory}/DNA/{name}_Body"
    if unreal.EditorAssetLibrary.does_asset_exist(dna_path) or os.environ.get("FC_REQUIRE_DNA"):
        if not isinstance(dna, unreal.DNA) or dna != unreal.load_asset(dna_path):
            raise RuntimeError(f"Missing or mismatched body DNA on {name}")
    bones = set(map(str, skeleton.get_all_bone_names()))
    positions = []
    for side in ("l", "r"):
        for joint in JOINTS:
            bone = f"{joint}_{side}"
            if bone not in bones:
                raise ValueError(f"Missing {bone}")
            p = skeleton.get_bone_transform(bone, True).translation
            positions.append((p.x, p.y, p.z))

    with (ROOT.parent / "assets" / rig).open("rb") as f:
        f.seek(8 + 5 * 12)
        game = [tuple(v * 100 for v in xyz) for xyz in struct.iter_unpack("<3f", f.read(12 * 12))]
    lines = [f"## {name} · {height} cm target", "",
             f"Saved character has {textures} synthesized face texture entries and skin roughness {roughness:.2f}.",
             f"Body DNA is linked to `{dna.get_path_name()}`." if dna else "This geometry export has no body DNA linked.",
             "", "| Segment | Game | Creator | Difference |",
             "|---|---:|---:|---:|"]
    pairs = {"Shoulder span": (0, 6), "Hip span": (3, 9)}
    for side, offset in (("L", 0), ("R", 6)):
        for label, (a, b) in SEGMENTS.items():
            pairs[f"{label} {side}"] = (a + offset, b + offset)
    for label, (a, b) in pairs.items():
        ref = math.dist(game[a], game[b])
        measured = math.dist(positions[a], positions[b])
        if not (0 < ref < 100 and 0 < measured < 100):
            raise ValueError(f"Invalid distance for {label}")
        lines.append(f"| {label} | {ref:.2f} | {measured:.2f} | {measured-ref:+.2f} |")
    return lines + [""]


directory = os.environ["FC_STUDY"]
if not directory.isidentifier():
    raise ValueError("Invalid study folder")
report = ["# Fight Club body fit", "", "Reference joint distances in centimetres. Positive values mean a longer or wider Creator skeleton. Height is a saved constraint. These measurements exclude skin, footwear and motion.", ""]
report += compare(directory, "Study01", "kai.mesh", 177)
report += compare(directory, "Study02", "rook.mesh", 189)
output = ROOT / "Saved" / f"{directory}.md"
output.write_text("\n".join(report), encoding="utf-8")
unreal.log(f"FC_VERIFIED {output}")
