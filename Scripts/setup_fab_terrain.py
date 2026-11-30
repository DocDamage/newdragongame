"""Generate a walkable terrain mesh for an authored Fab region."""

import unreal


def smooth(low, high, value):
    t = min(1, max(0, (value - low) / (high - low)))
    return t * t * (3 - 2 * t)


def build_terrain_asset(asset_path, height, material_path, size, step):
    assets = unreal.EditorAssetLibrary
    material = unreal.load_asset(material_path)
    if not material:
        raise RuntimeError(f"Missing terrain material {material_path}")

    vertices, normals, uv, triangles = [], [], [], []
    for j in range(size):
        for i in range(size):
            x, y = (i - size // 2) * step, (j - size // 2) * step
            vertices.append(unreal.Vector(x, y, height(x, y)))
            normal = unreal.Vector(height(x - 10, y) - height(x + 10, y),
                                   height(x, y - 10) - height(x, y + 10), 20)
            normals.append(normal.normal())
            uv.append(unreal.Vector2D(x / 340, y / 340))
            if i < size - 1 and j < size - 1:
                a = i + j * size
                triangles.extend((unreal.IntVector(a, a + size, a + 1),
                                  unreal.IntVector(a + 1, a + size, a + size + 1)))
    buffers = unreal.GeometryScriptSimpleMeshBuffers(vertices=vertices, normals=normals, uv0=uv, triangles=triangles)
    dynamic = unreal.DynamicMesh()
    unreal.GeometryScript_MeshEdits.append_buffers_to_mesh(dynamic, buffers)
    geometry = unreal.GeometryScript_AssetUtils
    if assets.does_asset_exist(asset_path):
        terrain = unreal.load_asset(asset_path)
        if not terrain:
            raise RuntimeError(f"Could not load terrain {asset_path}")
        geometry.copy_mesh_to_static_mesh(dynamic, terrain, unreal.GeometryScriptCopyMeshToAssetOptions(),
                                          unreal.GeometryScriptMeshWriteLOD())
    else:
        options = unreal.GeometryScriptCreateNewStaticMeshAssetOptions(
            collision_mode=unreal.CollisionTraceFlag.CTF_USE_COMPLEX_AS_SIMPLE)
        terrain, outcome = unreal.GeometryScript_NewAssetUtils.create_new_static_mesh_asset_from_mesh(
            dynamic, asset_path, options)
        if not terrain:
            raise RuntimeError(f"Could not create terrain {asset_path}. Unreal returned {outcome}")
    body = terrain.get_editor_property("body_setup")
    body.set_editor_property("collision_trace_flag", unreal.CollisionTraceFlag.CTF_USE_COMPLEX_AS_SIMPLE)
    terrain.set_material(0, material)
    assert assets.save_loaded_asset(terrain, False), asset_path
    return terrain
