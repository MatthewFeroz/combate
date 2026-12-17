from pathlib import Path

import unreal

destination = '/Game/Arena'
source = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())) / 'Intermediate' / 'FightClub'
tools = unreal.AssetToolsHelpers.get_asset_tools()
editor = unreal.get_editor_subsystem(unreal.EditorAssetSubsystem)
graph = unreal.MaterialEditingLibrary


def import_texture(name):
    task = unreal.AssetImportTask()
    task.set_editor_property('filename', str(source / f'T_{name}.tga'))
    task.set_editor_property('destination_path', destination)
    task.set_editor_property('automated', True)
    task.set_editor_property('replace_existing', True)
    task.set_editor_property('save', True)
    tools.import_asset_tasks([task])
    texture = editor.load_asset(f'{destination}/T_{name}')
    if not texture:
        raise RuntimeError(f'Missing texture for {name}')
    if name in ('Overlay', 'Dojo', 'Tatami'):
        texture.set_editor_property('never_stream', True)
    if name == 'Overlay':
        texture.set_editor_property('mip_gen_settings', unreal.TextureMipGenSettings.TMGS_NO_MIPMAPS)
    if not editor.save_loaded_asset(texture, only_if_is_dirty=True):
        raise RuntimeError(f'Cannot save {name} texture')
    return texture


def overlay(result, texture):
    result.set_editor_property('shading_model', unreal.MaterialShadingModel.MSM_UNLIT)
    result.set_editor_property('blend_mode', unreal.BlendMode.BLEND_TRANSLUCENT)
    result.set_editor_property('two_sided', True)
    sample = graph.create_material_expression(result, unreal.MaterialExpressionTextureSample, -640, 0)
    sample.set_editor_property('texture', texture)
    uv = graph.create_material_expression(result, unreal.MaterialExpressionTextureCoordinate, -640, 240)
    color = graph.create_material_expression(result, unreal.MaterialExpressionVertexColor, -640, -240)
    coverage = graph.create_material_expression(result, unreal.MaterialExpressionCustom, -270, 0)
    inputs = []
    for name in ('Field', 'Coords', 'Opacity'):
        pin = unreal.CustomInput()
        pin.set_editor_property('input_name', name)
        inputs.append(pin)
    coverage.set_editor_property('inputs', inputs)
    coverage.set_editor_property('output_type', unreal.CustomMaterialOutputType.CMOT_FLOAT1)
    coverage.set_editor_property('code', 'float width = clamp(0.61 * fwidth(Field), 0.016, 0.38); return Opacity * (Coords.x < -0.5 ? 1.0 : smoothstep(0.5-width, 0.5+width, Field));')
    if not all((graph.connect_material_expressions(sample, 'A', coverage, 'Field'),
                graph.connect_material_expressions(uv, '', coverage, 'Coords'),
                graph.connect_material_expressions(color, 'A', coverage, 'Opacity'),
                graph.connect_material_property(color, '', unreal.MaterialProperty.MP_EMISSIVE_COLOR),
                graph.connect_material_property(coverage, '', unreal.MaterialProperty.MP_OPACITY))):
        raise RuntimeError('Cannot wire the HUD material')


def surface(result, name, texture):
    sample = graph.create_material_expression(result, unreal.MaterialExpressionTextureSample, -600, -180)
    sample.set_editor_property('texture', texture)
    color = graph.create_material_expression(result, unreal.MaterialExpressionVertexColor, -600, 150)
    multiply = graph.create_material_expression(result, unreal.MaterialExpressionMultiply, -280, 0)
    if not all((graph.connect_material_expressions(sample, '', multiply, 'A'),
                graph.connect_material_expressions(color, '', multiply, 'B'),
                graph.connect_material_property(multiply, '', unreal.MaterialProperty.MP_BASE_COLOR),
                graph.connect_material_property(color, 'A', unreal.MaterialProperty.MP_ROUGHNESS))):
        raise RuntimeError(f'Cannot wire M_{name}')


def material(name):
    texture = import_texture(name) if name not in ('Clay', 'Marks') else None
    path = f'{destination}/M_{name}'
    if editor.does_asset_exist(path):
        result = editor.load_asset(path)
        graph.delete_all_material_expressions(result)
    else:
        result = tools.create_asset(f'M_{name}', destination, unreal.Material, unreal.MaterialFactoryNew())
    if name == 'Overlay':
        overlay(result, texture)
    elif name == 'Harbor':
        result.set_editor_property('two_sided', True)
        result.set_editor_property('shading_model', unreal.MaterialShadingModel.MSM_UNLIT)
        sky = graph.create_material_expression(result, unreal.MaterialExpressionTextureSample, -360, 0)
        sky.set_editor_property('texture', texture)
        if not graph.connect_material_property(sky, '', unreal.MaterialProperty.MP_EMISSIVE_COLOR):
            raise RuntimeError('Cannot wire the harbor')
    elif name == 'Marks':
        result.set_editor_property('two_sided', True)
        color = graph.create_material_expression(result, unreal.MaterialExpressionVertexColor, -300, 0)
        graph.connect_material_property(color, '', unreal.MaterialProperty.MP_BASE_COLOR)
        graph.connect_material_property(color, 'A', unreal.MaterialProperty.MP_ROUGHNESS)
    elif name == 'Clay':
        graph.set_base_material_usage(result, unreal.MaterialUsage.MATUSAGE_SKELETAL_MESH)
        result.set_editor_property('two_sided', True)
        color = graph.create_material_expression(result, unreal.MaterialExpressionConstant3Vector, -260, 0)
        color.set_editor_property('constant', unreal.LinearColor(0.39, 0.395, 0.40, 1))
        graph.connect_material_property(color, '', unreal.MaterialProperty.MP_BASE_COLOR)
    else:
        surface(result, name, texture)
    errors = graph.recompile_material(result)
    if errors:
        raise RuntimeError(f'Cannot compile M_{name}: {errors}')
    if not editor.save_loaded_asset(result, only_if_is_dirty=False):
        raise RuntimeError(f'Cannot save M_{name}')


for asset in ('Ring', 'Tatami', 'Dojo', 'Overlay', 'Harbor', 'Clay', 'Marks'):
    material(asset)
