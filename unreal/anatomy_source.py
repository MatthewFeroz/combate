import json
import os
from pathlib import Path

import unreal

preview = os.environ.get('COMBATE_PREVIEW_EXPORT')
folder = Path(preview) if preview else Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())) / 'Intermediate' / 'FightClub'
folder.mkdir(exist_ok=True, parents=True)


def collect(path):
    asset = unreal.load_asset(path)
    mesh = unreal.DynamicMesh()
    _, status = unreal.GeometryScript_AssetUtils.copy_mesh_from_skeletal_mesh(
        asset, mesh, unreal.GeometryScriptCopyMeshFromAssetOptions(), unreal.GeometryScriptMeshReadLOD())
    skeleton = unreal.SkeletonModifier()
    if status != unreal.GeometryScriptOutcomePins.SUCCESS or not skeleton.set_skeletal_mesh(asset):
        raise RuntimeError(f'Cannot read {path}')
    bones = []
    for bone in skeleton.get_all_bone_names():
        p = skeleton.get_bone_transform(bone, True).translation
        bones.append((str(bone).lower(), str(skeleton.get_parent_name(bone)).lower(), (p.x, p.y, p.z)))
    vertices = unreal.GeometryScript_List.convert_vector_list_to_array(mesh.get_all_vertex_positions(True)[1])
    weights = []
    for index in range(len(vertices)):
        _, values, valid = mesh.get_vertex_bone_weights(index)
        if not valid or not values:
            raise RuntimeError(f'No bone weights on {path} at {index}')
        weights.append([(w.bone_index, w.weight) for w in values])
    data = dict(bones=bones, positions=[(v.x, v.y, v.z) for v in vertices], weights=weights)
    if preview:
        triangles = unreal.GeometryScript_List.convert_triangle_list_to_array(mesh.get_all_triangle_indices(True)[1])
        data['triangles'] = [(t.x, t.y, t.z) for t in triangles]
        if '/FightGear/' in path:
            _, colors, valid, gaps = mesh.get_mesh_per_vertex_colors()
            _, materials, assigned = mesh.get_all_triangle_material_i_ds()
            if not valid or gaps or not assigned:
                raise RuntimeError(f'Incomplete clothing data on {path}')
            data['colors'] = [(c.r, c.g, c.b) for c in unreal.GeometryScript_List.convert_color_list_to_array(colors)]
            data['materials'] = list(unreal.GeometryScript_List.convert_index_list_to_array(materials))
    return data


for name in ('Fighter01', 'Fighter02'):
    parts = dict(body=collect(f'/Game/MetaHumans/{name}/Body/SKM_{name}_BodyMesh'),
                 face=collect(f'/Game/MetaHumans/{name}/Face/SKM_{name}_FaceMesh'),
                 gear=collect(f'/Game/FightGear/SK_{name}'))
    (folder / f'{name}.anatomy').write_text(json.dumps(parts, separators=(',', ':')))
    unreal.log('FC_ANATOMY ' + name + ''.join(f' {part} {len(data["positions"])}' for part, data in parts.items()))
