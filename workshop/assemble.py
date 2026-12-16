from pathlib import Path

import unreal

editor = unreal.get_editor_subsystem(unreal.MetaHumanCharacterEditorSubsystem)
assets = unreal.EditorAssetLibrary
content = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_content_dir()))


def assemble(name):
    destination = f'/Game/MetaHumans/{name}'
    required = [
        f'BP_{name}', f'Clothing/{name}_Outfits',
        f'Body/SKM_{name}_BodyMesh', f'Body/SKM_{name}_BodyMesh_DNA',
        f'Face/SKM_{name}_FaceMesh', f'Face/SKM_{name}_FaceMesh_DNA',
    ]

    def validate():
        for item in required:
            path = f'{destination}/{item}'
            if not assets.does_asset_exist(path):
                raise RuntimeError(f'Incomplete assembly. Missing {path}')

    folder = content / 'MetaHumans' / name
    if folder.exists() and any(folder.iterdir()):
        validate()
        unreal.log(f'FC_ROSTER keeping {name}')
        return
    character = unreal.load_asset(f'/Game/SourceRoster/{name}')
    if not character or not editor.try_add_object_to_edit(character):
        raise RuntimeError(f'Cannot open the saved Creator character {name}')
    try:
        if not editor.can_build_meta_human(character, True):
            raise RuntimeError(f'Missing the finished rig or high-resolution textures for {name}')
        params = unreal.MetaHumanCharacterEditorBuildParameters()
        params.pipeline_type = unreal.MetaHumanDefaultPipelineType.OPTIMIZED
        params.pipeline_quality = unreal.MetaHumanQualityLevel.HIGH
        params.animation_system_name = 'AnimBP'
        params.absolute_build_path = '/Game/MetaHumans'
        params.common_folder_path = ''
        editor.build_meta_human(character=character, params=params)
        if not assets.save_directory(destination, only_if_is_dirty=False, recursive=True):
            raise RuntimeError(f'Cannot save {name}')
        validate()
        unreal.log(f'FC_ROSTER built {name}')
    finally:
        editor.remove_object_to_edit(character)


for fighter in ('Fighter01', 'Fighter02'):
    assemble(fighter)
unreal.log('FC_ROSTER complete')
