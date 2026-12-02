"""Fit the grip wraps to Scarlett's hands while preserving the blade and ornaments."""
import math
import unreal


WRAPS = {
    'AshenOath': (0., 0., 38.4, 64.3, .67),
    'Blackthorn': (0., 0., 38.2, 65.5, .72),
    'CursedGreatsword': (-1.8, .15, 39., 64.8, .63),
    'VioletShadow': (.85, 0., 41.2, 63.7, .68),
}


def smooth(start, end, value):
    t = max(0., min(1., (value-start)/(end-start)))
    return t*t*(3.-2.*t)


assets = unreal.EditorAssetLibrary
query, convert = unreal.GeometryScript_MeshQueries, unreal.GeometryScript_List
geo = unreal.GeometryScript_AssetUtils
for name, (x, y, start, end, size) in WRAPS.items():
    asset = assets.load_asset(f'/Game/Scaleborn/Rider/Weapons/Loadouts/{name}/SM_{name}')
    assert asset, name
    if assets.get_metadata_tag(asset, 'ScarlettHiltFit') == '2026-12-01':
        continue
    options = unreal.GeometryScriptCopyMeshFromAssetOptions(apply_build_settings=False, request_tangents=True)
    lod = unreal.GeometryScriptMeshReadLOD(lod_type=unreal.GeometryScriptLODType.SOURCE_MODEL, lod_index=0)
    mesh, read = geo.copy_mesh_from_static_mesh_v2(asset, unreal.DynamicMesh(), options, lod)
    assert read == unreal.GeometryScriptOutcomePins.SUCCESS, name
    _, positions, gaps = query.get_all_vertex_positions(mesh, False)
    assert not gaps, name
    points = convert.convert_vector_list_to_array(positions)
    updated = 0
    for index, point in enumerate(points):
        dx, dy = point.x-x, point.y-y
        span = smooth(start, start+3., point.z)*(1.-smooth(end-2.3, end, point.z))
        wrap = 1.-smooth(2.7, 4.8, math.hypot(dx,dy))
        scale = 1.-(1.-size)*span*wrap
        if scale < .9999:
            points[index]=unreal.Vector(x+dx*scale, y+dy*scale, point.z)
            updated+=1
    assert updated > 20, (name, updated)
    positions = convert.convert_array_to_vector_list(points)
    unreal.GeometryScript_MeshEdits.set_all_mesh_vertex_positions(mesh, positions)
    _, written = geo.copy_mesh_to_static_mesh(mesh, asset, unreal.GeometryScriptCopyMeshToAssetOptions(emit_transaction=False),
                                             unreal.GeometryScriptMeshWriteLOD(lod_index=0))
    assert written == unreal.GeometryScriptOutcomePins.SUCCESS, name
    assets.set_metadata_tag(asset, 'ScarlettHiltFit', '2026-12-01')
    assert assets.save_loaded_asset(asset, False), name
    unreal.log(f'SCALEBORN FITTED GREATSWORD HANDLE {name} {updated} vertices')
