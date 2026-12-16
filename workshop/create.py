import os
from pathlib import Path

import unreal


PROFILES = {
    "Study01": {
        "Height": 177.0, "Muscularity": 0.35, "Masculine/Feminine": -1.45, "Fat": -0.45,
        "Upper Arm Length": 32.758, "Lower Arm Length": 27.273, "Inseam": 75.028,
        "Across Shoulder": 39.822, "Rise": 82.189, "Hip": 97.747, "Shoulder Height": 152.088,
    },
    "Study02": {
        "Height": 189.0, "Muscularity": 0.95, "Masculine/Feminine": -1.45, "Fat": -0.45,
        "Upper Arm Length": 35.259, "Lower Arm Length": 28.736, "Inseam": 81.35,
        "Across Shoulder": 45.91, "Rise": 89.428, "Hip": 108.383, "Shoulder Height": 162.864,
    },
}


def create(folder, name, profile):
    editor = unreal.get_editor_subsystem(unreal.MetaHumanCharacterEditorSubsystem)
    asset = unreal.AssetToolsHelpers.get_asset_tools().create_asset(
        name, folder, unreal.MetaHumanCharacter, unreal.new_object(type=unreal.MetaHumanCharacterFactoryNew)
    )
    if not asset or not editor.try_add_object_to_edit(asset):
        raise RuntimeError(f"Unable to edit {name}")
    try:
        controls = {str(c.name): c for c in editor.get_body_constraints(asset)}
        for key, value in profile.items():
            control = controls[key]
            if not control.min_measurement <= value <= control.max_measurement:
                raise ValueError(f"{key} outside Creator range")
            control.is_active = True
            control.target_measurement = value
        editor.set_body_constraints(asset, list(controls.values()))
        editor.commit_body_state(asset)
        settings = asset.skin_settings
        skin = settings.skin
        skin.show_top_underwear = True
        skin.roughness = 0.62
        settings.skin = skin
        asset.preview_material_type = unreal.MetaHumanCharacterSkinPreviewMaterial.EDITABLE
        editor.commit_skin_settings(asset, settings)
        if not len(asset.synthesized_face_textures_info):
            raise RuntimeError("No textures generated. Check MetaHuman Creator core data in Epic Games Launcher.")
        options = unreal.MetaHumanGeometryExportParams()
        options.head_skeletal_mesh = False
        options.body_skeletal_mesh = True
        options.full_body_skeletal_mesh = False
        options.project_path = folder
        options.overwrite_existing_assets = False
        unreal.MetaHumanCharacterExportBlueprintLibrary.export_geometry(asset, options)
        model = unreal.load_asset(f"{folder}/{name}_Body")
        if not isinstance(model, unreal.SkeletalMesh):
            raise RuntimeError(f"Body export failed for {name}")
        export = unreal.MetaHumanDNAExportParams()
        export.dna_head = False
        export.dna_body = True
        export.project_path = f"{folder}/DNA"
        export.overwrite_existing_assets = False
        unreal.MetaHumanCharacterExportBlueprintLibrary.export_dna(asset, export)
        dna = unreal.load_asset(f"{export.project_path}/{name}_Body")
        data = model.get_asset_user_data_of_class(unreal.DNAAssetUserData)
        if not isinstance(dna, unreal.DNA) or not data:
            raise RuntimeError(f"Body DNA export failed for {name}")
        data.set_editor_property("dna_asset", dna)
        for obj in (asset, dna, model):
            if not unreal.EditorAssetLibrary.save_loaded_asset(obj, False):
                raise RuntimeError(f"Could not save {obj.get_name()}")
    finally:
        editor.remove_object_to_edit(asset)


if __name__ == "__main__":
    if "-run=pythonscript" in unreal.SystemLibrary.get_command_line().lower():
        raise RuntimeError("Geometry export requires the full editor")
    directory = os.environ["FC_STUDY"]
    content = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_content_dir()))
    if not directory.isidentifier() or (content / directory).exists():
        raise ValueError("Choose a new study folder")
    for study, settings in PROFILES.items():
        create("/Game/" + directory, study, settings)
    unreal.log("FC_CREATED " + directory)
