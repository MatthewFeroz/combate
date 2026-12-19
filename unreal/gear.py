import json
from pathlib import Path

import unreal

destination = '/Game/FightGear'
source = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())) / 'Intermediate' / 'FightClub'
tools = unreal.AssetToolsHelpers.get_asset_tools()
editor = unreal.get_editor_subsystem(unreal.EditorAssetSubsystem)
graph = unreal.MaterialEditingLibrary


def cloth():
    path = destination + '/M_Weave'
    if editor.does_asset_exist(path):
        result = editor.load_asset(path)
        graph.delete_all_material_expressions(result)
    else:
        result = tools.create_asset('M_Weave', destination, unreal.Material, unreal.MaterialFactoryNew())
    graph.set_base_material_usage(result, unreal.MaterialUsage.MATUSAGE_SKELETAL_MESH)
    result.set_editor_property('two_sided', True)
    coords = graph.create_material_expression(result, unreal.MaterialExpressionTextureCoordinate, -720, -315)
    color = graph.create_material_expression(result, unreal.MaterialExpressionVertexColor, -720, -90)
    kit = graph.create_material_expression(result, unreal.MaterialExpressionScalarParameter, -720, 85)
    kit.set_editor_property('parameter_name', 'Kit')

    def expression(pins, code, y, field):
        node = graph.create_material_expression(result, unreal.MaterialExpressionCustom, -350, y)
        inputs = []
        for key, src, channel in pins:
            pin = unreal.CustomInput()
            pin.set_editor_property('input_name', key)
            inputs.append(pin)
        node.set_editor_property('inputs', inputs)
        node.set_editor_property('code', code)
        node.set_editor_property('output_type', unreal.CustomMaterialOutputType.CMOT_FLOAT3)
        for key, src, channel in pins:
            if not graph.connect_material_expressions(src, channel, node, key):
                raise RuntimeError(f'Cannot wire {key}')
        if not graph.connect_material_property(node, '', field):
            raise RuntimeError(f'Cannot wire {field}')

    expression([('UV', coords, ''), ('Tint', color, ''), ('Kit', kit, '')], """
        float2 p = UV * 6.2831853;
        float2 span = fwidth(UV);
        float cotton = saturate((Tint.r - .22) * 4);
        float2 wash = p * float2(1.1, 1.5);
        float mottle = sin(wash.x + sin(2.51 * p.y)) * cos(wash.y + sin(p.x*1.7));
        float thread = sin(p.x*16.0 + sin(p.y * 8.0)) * cos(p.y*12.0);
        float warp = saturate(1.0 - max(span.x,span.y)*32.0);
        float amount = lerp(.5, 1., cotton);
        float3 fabric = Tint;
        if (Kit > 1.5) {
            float panel = saturate((Tint.r - Tint.g) * 36.0);
            float trim = smoothstep(.1, .3, Tint.g);
            float3 pearl = float3(.59, .65, .67) * saturate(.76 + 4.0 * Tint.g);
            float3 teal = float3(.009, .31, .30) * (.65 + Tint.r);
            fabric = lerp(lerp(pearl, teal, panel), Tint, trim);
        } else if (Kit > .5) {
            float cloth = smoothstep(.015, .064, min(Tint.b, Tint.g));
            fabric = lerp(Tint, Tint * float3(.037, .16, .84), cloth);
        }
        return fabric * (1.0 + amount * (.047 * mottle + .128 * warp * thread));
        """, -265, unreal.MaterialProperty.MP_BASE_COLOR)
    expression([('UV', coords, '')], """
        float2 p = UV * 6.2831853;
        float2 span = fwidth(UV);
        float k = saturate(1.0 - max(span.x, span.y) * 29.0);
        float2 stitch = sin(p * float2(16.,12.) + .58 * sin(p.yx*8.));
        return normalize(float3(.135 * k * stitch,1.));
        """, 85, unreal.MaterialProperty.MP_NORMAL)
    dull = graph.create_material_expression(result, unreal.MaterialExpressionConstant, -340, 315)
    dull.set_editor_property('r', .16)
    if not all((graph.connect_material_property(dull, '', unreal.MaterialProperty.MP_SPECULAR),
                graph.connect_material_property(color, 'A', unreal.MaterialProperty.MP_ROUGHNESS))):
        raise RuntimeError('Cannot wire gear material')
    if graph.recompile_material(result) or not editor.save_loaded_asset(result, only_if_is_dirty=False):
        raise RuntimeError('Cannot save gear material')
    return result


def import_outfit(name, material):
    original = f'/Game/MetaHumans/{name}/Clothing/{name}_Outfits'
    path = f'{destination}/SK_{name}'
    template = unreal.load_asset(original)
    if not template:
        raise RuntimeError(f'Missing fitted layer for {name}')
    data = json.loads((source / f'{name}.kit').read_text())
    mesh = unreal.DynamicMesh()
    slots = ['Cloth']
    ranges = [(0, 0)]
    if 'drape' in data:
        slots.append('Drape')
        ranges.append(data['drape'])
    ranges.append((len(data['positions']), len(data['triangles'])))
    for index, ((start, first), (end, last)) in enumerate(zip(ranges, ranges[1:])):
        buffers = unreal.GeometryScriptSimpleMeshBuffers()
        buffers.vertices = [unreal.Vector(*point) for point in data['positions'][start:end]]
        buffers.triangles = [unreal.IntVector(a-start, b-start, c-start) for a, b, c in data['triangles'][first:last]]
        buffers.vertex_colors = [unreal.LinearColor(*color) for color in data['colors'][start:end]]
        buffers.uv0 = [unreal.Vector2D(*uv) for uv in data['uv'][start:end]]
        buffers.normals = [unreal.Vector(*normal) for normal in data['normals'][start:end]]
        mesh.append_buffers_to_mesh(buffers, material_id=index)
    if mesh.get_triangle_count() != len(data['triangles']):
        raise RuntimeError(f'Mesh construction failed for {name}')
    base = unreal.DynamicMesh()
    _, status = unreal.GeometryScript_AssetUtils.copy_mesh_from_skeletal_mesh(
        template, base, unreal.GeometryScriptCopyMeshFromAssetOptions(), unreal.GeometryScriptMeshReadLOD())
    if status != unreal.GeometryScriptOutcomePins.SUCCESS:
        raise RuntimeError(f'Cannot read skeleton for {name}')
    base.copy_bones_from_mesh(mesh)
    mesh.mesh_create_bone_weights()
    for index, row in enumerate(data['weights']):
        influences = [unreal.GeometryScriptBoneWeight(bone, weight) for bone, weight in row]
        if not influences or not mesh.set_vertex_bone_weights(index, influences)[1]:
            raise RuntimeError(f'No skinning on {name} at {index}')
    if editor.does_asset_exist(path):
        asset = editor.load_asset(path)
    else:
        create = unreal.GeometryScriptCreateNewSkeletalMeshAssetOptions()
        create.enable_recompute_tangents = True
        create.use_mesh_bone_proportions = True
        create.materials = {slot: material for slot in slots}
        asset, status = unreal.GeometryScript_NewAssetUtils.create_new_skeletal_mesh_asset_from_mesh(
            mesh, template.get_editor_property('skeleton'), path, create)
        if not asset or status != unreal.GeometryScriptOutcomePins.SUCCESS:
            raise RuntimeError(f'Cannot create {name} outfit')
    options = unreal.GeometryScriptCopyMeshToAssetOptions()
    options.enable_recompute_tangents = True
    options.replace_materials = True
    options.new_materials = [material] * len(slots)
    options.new_material_slot_names = slots
    _, status = unreal.GeometryScript_AssetUtils.copy_mesh_to_skeletal_mesh(
        mesh, asset, options, unreal.GeometryScriptMeshWriteLOD())
    if status != unreal.GeometryScriptOutcomePins.SUCCESS or not editor.save_loaded_asset(asset, only_if_is_dirty=False):
        raise RuntimeError(f'Cannot save {name} outfit')
    unreal.log(f'FC_KIT {name} {len(data["positions"])} vertices, {mesh.get_triangle_count()} triangles')


fabric = cloth()
for fighter in ('Fighter01', 'Fighter02'):
    import_outfit(fighter, fabric)
