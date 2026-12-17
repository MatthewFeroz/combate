import json
from pathlib import Path

import unreal

folder = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())) / 'Intermediate' / 'FightClub'
folder.mkdir(exist_ok=True, parents=True)


def collect(path):
    asset = unreal.load_asset(path)
    mesh = unreal.DynamicMesh()
    _, status = unreal.GeometryScript_AssetUtils.copy_mesh_from_skeletal_mesh(
        asset, mesh, unreal.GeometryScriptCopyMeshFromAssetOptions(), unreal.GeometryScriptMeshReadLOD())
    skeleton = unreal.SkeletonModifier()
    if status != unreal.GeometryScriptOutcomePins.SUCCESS or not skeleton.set_skeletal_mesh(asset):
        raise RuntimeError(f'Cannot read {path}')
    bones = {}
    for bone in skeleton.get_all_bone_names():
        p = skeleton.get_bone_transform(bone, True).translation
        bones[str(bone).lower()] = (p.x, p.y, p.z)
    vertices = unreal.GeometryScript_List.convert_vector_list_to_array(mesh.get_all_vertex_positions(True)[1])
    triangles = unreal.GeometryScript_List.convert_triangle_list_to_array(mesh.get_all_triangle_indices(True)[1])
    weights = []
    for index in range(len(vertices)):
        _, values, valid = mesh.get_vertex_bone_weights(index)
        if not valid or not values:
            raise RuntimeError(f'No bone weights on {path} at {index}')
        weights.append([(w.bone_index, w.weight) for w in values])
    return dict(bones=bones, positions=[(v.x, v.y, v.z) for v in vertices],
                triangles=[(t.x, t.y, t.z) for t in triangles], weights=weights)


for name in ('Fighter01', 'Fighter02'):
    body = collect(f'/Game/MetaHumans/{name}/Body/SKM_{name}_BodyMesh')
    outfit = collect(f'/Game/MetaHumans/{name}/Clothing/{name}_Outfits')
    if list(body["bones"]) != list(outfit["bones"]):
        raise RuntimeError(f"Incompatible skeleton on {name}")
    (folder / f'{name}.pattern').write_text(json.dumps([body, outfit], separators=(',', ':')))
    unreal.log(f'FC_FIT {name} body {len(body["positions"])} clothing {len(outfit["positions"])}')
