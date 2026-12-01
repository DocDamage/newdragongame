"""Import the terrain that build_reference_coast.py traced, including complex collision."""

import json
import os
from pathlib import Path
import shutil

import unreal


PROJECT = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))
STAGE = Path(os.getenv('SCALEBORN_COAST_DIR', str(PROJECT / 'Saved/ReferenceCoast')))
FOLDER = '/Game/Scaleborn/World/ReferenceCoast'
ASSETS = unreal.EditorAssetLibrary
TOOLS = unreal.AssetToolsHelpers.get_asset_tools()
MATERIALS = unreal.MaterialEditingLibrary


def build_material():
    import_task = unreal.AssetImportTask()
    import_task.filename = str(STAGE / 'T_SB_WorldMap.png')
    import_task.destination_path = FOLDER
    import_task.destination_name = 'T_CoastSurface'
    import_task.replace_existing = True
    import_task.automated = True
    TOOLS.import_asset_tasks([import_task])
    surface = unreal.load_asset(f'{FOLDER}/T_CoastSurface')
    if not surface:
        raise RuntimeError('Could not import the shoreline surface')
    surface.set_editor_property('address_x', unreal.TextureAddress.TA_CLAMP)
    surface.set_editor_property('address_y', unreal.TextureAddress.TA_CLAMP)
    surface.set_editor_property('srgb', True)
    assert ASSETS.save_loaded_asset(surface, False)

    material = unreal.load_asset(f'{FOLDER}/M_ReferenceCoast') if ASSETS.does_asset_exist(f'{FOLDER}/M_ReferenceCoast') else None
    if material is None:
        material = TOOLS.create_asset('M_ReferenceCoast', FOLDER, unreal.Material, unreal.MaterialFactoryNew())
        color = MATERIALS.create_material_expression(material, unreal.MaterialExpressionTextureSample, -370, 0)
        color.set_editor_property('texture', surface)
        MATERIALS.connect_material_property(color, 'RGB', unreal.MaterialProperty.MP_BASE_COLOR)
        roughness = MATERIALS.create_material_expression(material, unreal.MaterialExpressionConstant, -370, 250)
        roughness.set_editor_property('r', .92)
        MATERIALS.connect_material_property(roughness, '', unreal.MaterialProperty.MP_ROUGHNESS)
        MATERIALS.recompile_material(material)
    assert ASSETS.save_loaded_asset(material, False)
    return material


def import_mesh(name, material):
    data = json.loads((STAGE / f'{name}.json').read_text(encoding='utf-8'))
    buffers = unreal.GeometryScriptSimpleMeshBuffers(
        vertices=[unreal.Vector(*v) for v in data['vertices']], normals=[unreal.Vector(*n) for n in data['normals']],
        uv0=[unreal.Vector2D(*uv) for uv in data['uv']], triangles=[unreal.IntVector(*t) for t in data['triangles']])
    mesh = unreal.DynamicMesh()
    unreal.GeometryScript_MeshEdits.append_buffers_to_mesh(mesh, buffers)
    package = f'{FOLDER}/SM_{name}'
    if ASSETS.does_asset_exist(package):
        asset = unreal.load_asset(package)
        _, outcome = unreal.GeometryScript_AssetUtils.copy_mesh_to_static_mesh(mesh, asset,
            unreal.GeometryScriptCopyMeshToAssetOptions(), unreal.GeometryScriptMeshWriteLOD(lod_index=0))
    else:
        options = unreal.GeometryScriptCreateNewStaticMeshAssetOptions(
            collision_mode=unreal.CollisionTraceFlag.CTF_USE_COMPLEX_AS_SIMPLE)
        asset, outcome = unreal.GeometryScript_NewAssetUtils.create_new_static_mesh_asset_from_mesh(mesh, package, options)
    if not asset or outcome != unreal.GeometryScriptOutcomePins.SUCCESS:
        raise RuntimeError(f'{name}: {outcome}')
    body = asset.get_editor_property('body_setup')
    body.set_editor_property('collision_trace_flag', unreal.CollisionTraceFlag.CTF_USE_COMPLEX_AS_SIMPLE)
    asset.set_material(0, material)
    assert ASSETS.save_loaded_asset(asset, False)
    unreal.log(f'REFERENCE_COAST {name} imported {asset.get_num_triangles(0)} triangles')


manifest = json.loads((STAGE / 'capture.json').read_text(encoding='utf-8'))['coastline']
material = build_material()
for island in manifest:
    import_mesh(island, material)
data_dir = PROJECT / 'Content' / 'Scaleborn' / 'World' / 'ReferenceCoast'
shutil.copyfile(STAGE / 'Shoreline.bin', data_dir / 'Shoreline.bin')
unreal.log(f'REFERENCE_COAST imported {len(manifest)} terrain meshes')
