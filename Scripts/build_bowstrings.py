"""Bake the three existing Fab bow bodies without their static cords.

Run in UnrealEditor-Cmd with -EnablePlugins=GeometryScripting -run=pythonscript.
The original Fab meshes and materials remain available in the project.
"""

import json
from pathlib import Path

import unreal


WEAPONS = "/Game/Scaleborn/Rider/Weapons"
OUTPUT = WEAPONS + "/Bowstrings"
SOURCES = (
    ("SM_AnimalSkinBow", "AnimalSkinBow/SM_AnimalSkinBow", 160.0),
    ("SM_DarkBow", "DarkBow/Assembled/SM_DarkBow", 370.0),
    ("SM_EtherealBow", "EtherealBow/ethereal_recurve_bow/StaticMeshes/SM_EtherealBow", 0.0),
)
assets = unreal.EditorAssetLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()
geometry = unreal.GeometryScript_AssetUtils


def disconnected_cord(vertices, triangles, minimum_span):
    # Weld by position for selection so UV and normal seams do not split a string.
    parents = list(range(len(vertices)))

    def find(index):
        while parents[index] != index:
            parents[index] = parents[parents[index]]
            index = parents[index]
        return index

    positions = {}
    for index, point in enumerate(vertices):
        key = tuple(round(value, 3) for value in (point.x, point.y, point.z))
        parents[index] = positions.setdefault(key, index)
    for _, (a, b, c) in triangles:
        parents[find(b)] = find(a)
        parents[find(c)] = find(a)

    islands = {}
    for index, point in enumerate(vertices):
        islands.setdefault(find(index), []).append((point.x, point.y, point.z))
    strands = set()
    for island, points in islands.items():
        width, depth, height = (max(axis) - min(axis) for axis in zip(*points))
        if width < 3.1 and depth < 3.1 and height > minimum_span:
            strands.add(island)
    return [index for index, (a, _, _) in triangles if find(a) in strands]


def cord_faces(vertices, triangles, minimum_span):
    if minimum_span:
        return disconnected_cord(vertices, triangles, minimum_span)
    # The Ethereal bow is a welded mesh. Keep the short ties where the cord enters each limb.
    selected = []
    for index, corners in triangles:
        points = [vertices[vertex] for vertex in corners]
        if (all(14.5 < point.x < 17.8 and abs(point.y) < 1.7 for point in points)
                and abs(sum(point.z for point in points) / 3) < 77):
            selected.append(index)
    return selected


def source_geometry(mesh):
    lod = unreal.GeometryScriptMeshReadLOD(lod_type=unreal.GeometryScriptLODType.SOURCE_MODEL, lod_index=0)
    dynamic, result = geometry.copy_mesh_from_static_mesh_v2(
        mesh, unreal.DynamicMesh(), unreal.GeometryScriptCopyMeshFromAssetOptions(request_tangents=True), lod)
    if result != unreal.GeometryScriptOutcomePins.SUCCESS:
        raise RuntimeError(f"Could not read {mesh.get_name()}")
    queries, lists = unreal.GeometryScript_MeshQueries, unreal.GeometryScript_List
    _, points, _ = queries.get_all_vertex_positions(dynamic, False)
    _, faces, _ = queries.get_all_triangle_indices(dynamic, False)
    vertices = lists.convert_vector_list_to_array(points)
    triangles = [(index, (tri.x, tri.y, tri.z)) for index, tri in enumerate(lists.convert_triangle_list_to_array(faces)) if tri.x >= 0]
    return dynamic, vertices, triangles


def bake_body(name, path, span):
    original = assets.load_asset(f"{WEAPONS}/{path}")
    if not original:
        raise RuntimeError(f"Missing source bow {name}")
    dynamic, vertices, triangles = source_geometry(original)
    selected = cord_faces(vertices, triangles, span)
    if len(selected) < 24 or len(selected) >= len(triangles) / 3:
        raise RuntimeError(f"Unexpected cord selection on {name}: {len(selected)} of {len(triangles)} triangles")
    target = f"{OUTPUT}/{name}"
    body = assets.load_asset(target) if assets.does_asset_exist(target) else assets.duplicate_asset(original.get_path_name(), target)
    if not body:
        raise RuntimeError(f"Could not create {target}")
    indices = unreal.GeometryScript_List.convert_array_to_index_list(selected, unreal.GeometryScriptIndexType.TRIANGLE)
    _, selection = unreal.GeometryScript_MeshSelection.convert_index_list_to_mesh_selection(
        dynamic, indices, unreal.GeometryScriptMeshSelectionType.TRIANGLES)
    _, removed = unreal.GeometryScript_MeshEdits.delete_selected_triangles_from_mesh(dynamic, selection)
    _, result = geometry.copy_mesh_to_static_mesh(dynamic, body, unreal.GeometryScriptCopyMeshToAssetOptions(emit_transaction=False),
                                                  unreal.GeometryScriptMeshWriteLOD(lod_index=0))
    if removed != len(selected) or result != unreal.GeometryScriptOutcomePins.SUCCESS:
        raise RuntimeError(f"Could not strip the static cord from {name}: removed {removed} of {len(selected)}, {result}")
    _, after_vertices, after_faces = source_geometry(body)
    if len(after_faces) != len(triangles) - removed or cord_faces(after_vertices, after_faces, span):
        raise RuntimeError(f"The regenerated bow {name} still has static cord geometry")
    if not assets.save_loaded_asset(body, False):
        raise RuntimeError(f"Could not save {name}")
    return dict(original_triangles=len(triangles), removed=removed, body_triangles=len(after_faces), asset=body.get_path_name())


def make_cord_material():
    name = "M_Bowstring"
    if assets.does_asset_exist(f"{OUTPUT}/{name}"):
        return
    material = tools.create_asset(name, OUTPUT, unreal.Material, unreal.MaterialFactoryNew())
    edit = unreal.MaterialEditingLibrary
    tint = edit.create_material_expression(material, unreal.MaterialExpressionVectorParameter, -320, 0)
    tint.set_editor_property("parameter_name", "CordColor")
    tint.set_editor_property("default_value", unreal.LinearColor(0.36, 0.23, 0.12, 1))
    roughness = edit.create_material_expression(material, unreal.MaterialExpressionConstant, -320, 160)
    roughness.set_editor_property("r", 0.72)
    edit.connect_material_property(tint, "RGB", unreal.MaterialProperty.MP_BASE_COLOR)
    edit.connect_material_property(roughness, "", unreal.MaterialProperty.MP_ROUGHNESS)
    if not assets.save_loaded_asset(material, False):
        raise RuntimeError("Could not save the bowstring material")


if __name__ == "__main__":
    report = {name: bake_body(name, path, span) for name, path, span in SOURCES}
    make_cord_material()
    saved = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_saved_dir()))
    (saved / "bowstring_meshes.json").write_text(json.dumps(report, indent=2))
    unreal.log(f"BOWSTRING BODIES {report}")
