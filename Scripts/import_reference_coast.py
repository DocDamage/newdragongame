"""Import reference islands, their complex collision, and their ground materials.

Run the Unreal Python commandlet with -AllowCommandletRendering so it can compile materials.
Set SCALEBORN_COAST_MATERIALS_ONLY=1 to update textures on the existing terrain meshes.
Set SCALEBORN_COAST_IMPORT_FJORDSTEAD=1 and SCALEBORN_COAST_DIR to import only a screened Fjordstead seabed.
"""

import hashlib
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
NATIVE = '/Game/NativeAmericanVillage/Textures/Landscape'
VOLCANO = '/Game/VolcanoLand/Textures/Terrain'
SNOW = '/Game/Scaleborn/Environment/Snow/Textures'

SAND = (NATIVE, 'T_Sand_01_basecolor', 'T_Sand_01_normal')
ROCKY_SAND = (NATIVE, 'T_RockySand_01_BaseColour', 'T_RockySand_01_Normal')
GRASS = (NATIVE, 'T_Grass_Lush_basecolor', 'T_Grass_Lush_normal')
ROCK = (NATIVE, 'T_RockyCliff_02_BaseColour', 'T_RockyCliff_02_Normal')
ASH = (VOLCANO, 'T_VolcanicSand01_B', 'T_VolcanicSand01_N')
BASALT = (VOLCANO, 'T_VolcanicRock01_B', 'T_VolcanicRock01_N')
FROST = (SNOW, 'T_SB_SnowyStones_BC', 'T_SB_SnowyStones_N')

# Low and high surfaces, the transition band in centimetres, and texture repeat in centimetres.
SURFACES = {
    'PirateBeach': (SAND, GRASS, 420, 1500, 335),
    'NativeAmericanVillage': (ROCKY_SAND, GRASS, 385, 1900, 375),
    'VolcanoLand': (ASH, BASALT, 1700, 7600, 435),
    'PostApocalypticDesert': (SAND, ROCKY_SAND, 380, 3100, 370),
    'MedievalKingdom': (GRASS, ROCK, 1750, 5100, 410),
    'NortheastReach': (ROCKY_SAND, GRASS, 400, 2150, 380),
    'NorthwestIsland': (ROCKY_SAND, GRASS, 500, 1950, 385),
    'SouthwestIsland': (ROCKY_SAND, FROST, 1650, 4700, 410),
}


def expression(material, kind, x, y, **properties):
    node = MATERIALS.create_material_expression(material, kind, x, y)
    for key, value in properties.items():
        node.set_editor_property(key, value)
    return node


def connect(source, target, input_name, output_name=''):
    assert MATERIALS.connect_material_expressions(source, output_name, target, input_name), input_name


def custom(material, name, code, kind, x, y, **sources):
    node = expression(material, unreal.MaterialExpressionCustom, x, y,
                      description=name, code=code, output_type=kind)
    inputs = []
    for label in sources:
        entry = unreal.CustomInput()
        entry.set_editor_property('input_name', label)
        inputs.append(entry)
    node.set_editor_property('inputs', inputs)
    for label, source in sources.items():
        if isinstance(source, tuple):
            connect(source[0], node, label, source[1])
        else:
            connect(source, node, label)
    return node


def load_detail(surface):
    directory, color_name, normal_name = surface
    return {key: unreal.load_asset(f'{directory}/{name}')
            for key, name in (('Color', color_name), ('Normal', normal_name))}


def import_atlas():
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

    return surface


def build_material(surface):
    path = f'{FOLDER}/M_ReferenceCoast'
    material = unreal.load_asset(path) if ASSETS.does_asset_exist(path) else None
    if material is None:
        material = TOOLS.create_asset('M_ReferenceCoast', FOLDER, unreal.Material, unreal.MaterialFactoryNew())
    MATERIALS.delete_all_material_expressions(material)

    outputs = unreal.CustomMaterialOutputType
    world = expression(material, unreal.MaterialExpressionWorldPosition, -1450, -350)
    coordinates = expression(material, unreal.MaterialExpressionComponentMask, -1260, -350, r=True, g=True)
    connect(world, coordinates, 'Input')
    height = expression(material, unreal.MaterialExpressionComponentMask, -1260, -180, b=True)
    connect(world, height, 'Input')

    def scalar(name, value, y):
        return expression(material, unreal.MaterialExpressionScalarParameter, -1260, y,
                          parameter_name=name, default_value=value)

    repeat = scalar('DetailRepeat', 335, -530)
    uv = custom(material, 'Detail coordinates aligned to the mesh tangents',
                'return float2(XY.y, -XY.x) / Repeat;', outputs.CMOT_FLOAT2, -1030, -350,
                XY=coordinates, Repeat=repeat)
    blend = custom(material, 'Blend the two ground surfaces',
                   'float edge = sin(XY.x / 167.0) * sin(XY.y / 213.0) * 55.0;\n'
                   'return smoothstep(Low, High, Elevation + edge);',
                   outputs.CMOT_FLOAT1, -1030, -130, XY=coordinates, Elevation=height,
                   Low=scalar('BlendLow', 420, 65), High=scalar('BlendHigh', 1500, 180))
    depth = expression(material, unreal.MaterialExpressionPixelDepth, -1000, 230)
    distance = custom(material, 'Fade detail into the island color at altitude',
                      'return 1.0 - smoothstep(2500.0, 16000.0, Depth);',
                      outputs.CMOT_FLOAT1, -760, 230, Depth=depth)
    atlas = expression(material, unreal.MaterialExpressionTextureSample, -760, 410, texture=surface)

    def detail_pair(kind):
        samples = []
        for i, (prefix, source) in enumerate((('Low', SAND), ('High', GRASS))):
            tex = load_detail(source)[kind]
            sampler = unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL if kind == 'Normal' else unreal.MaterialSamplerType.SAMPLERTYPE_COLOR
            sample = expression(material, unreal.MaterialExpressionTextureSampleParameter2D, -780 + i * 230,
                                -790 if kind == 'Color' else -510, texture=tex, sampler_type=sampler,
                                parameter_name=prefix + kind)
            connect(uv, sample, 'UVs')
            samples.append((sample, 'RGB'))
        return samples

    low, high = detail_pair('Color')
    color = custom(material, 'Close ground color and distant island color',
                   'float3 detail = lerp(Low, High, Blend);\n'
                   'return lerp(Atlas, detail * 0.82 + Atlas * 0.18, Fade * 0.86);',
                   outputs.CMOT_FLOAT3, -210, -580, Low=low, High=high, Blend=blend, Fade=distance, Atlas=(atlas, 'RGB'))
    low, high = detail_pair('Normal')
    normal = custom(material, 'Ground surface normal',
                    'return normalize(lerp(float3(0, 0, 1), lerp(Low, High, Blend), Fade * 0.78));',
                    outputs.CMOT_FLOAT3, -210, -280, Low=low, High=high, Blend=blend, Fade=distance)
    roughness = expression(material, unreal.MaterialExpressionConstant, -215, 15, r=.91)
    for node, channel in ((color, 'MP_BASE_COLOR'), (normal, 'MP_NORMAL'), (roughness, 'MP_ROUGHNESS')):
        assert MATERIALS.connect_material_property(node, '', getattr(unreal.MaterialProperty, channel))
    MATERIALS.recompile_material(material)
    assert ASSETS.save_loaded_asset(material, False)
    return material


def build_island_material(name, parent):
    name_in_folder = f'MI_Coast_{name}'
    path = f'{FOLDER}/{name_in_folder}'
    instance = unreal.load_asset(path) if ASSETS.does_asset_exist(path) else TOOLS.create_asset(
        name_in_folder, FOLDER, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    MATERIALS.set_material_instance_parent(instance, parent)
    low, high, blend_low, blend_high, repeat = SURFACES[name]
    for prefix, source in (('Low', low), ('High', high)):
        for kind, tex in load_detail(source).items():
            assert tex and MATERIALS.set_material_instance_texture_parameter_value(instance, prefix + kind, tex)
    for key, value in (('BlendLow', blend_low), ('BlendHigh', blend_high), ('DetailRepeat', repeat)):
        assert MATERIALS.set_material_instance_scalar_parameter_value(instance, key, value)
    MATERIALS.update_material_instance(instance)
    assert ASSETS.save_loaded_asset(instance, False)
    return instance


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
    return asset


def import_fjordstead_seabed():
    name = 'FjordsteadNearshoreBed'
    evidence = json.loads((STAGE / 'seabed_fit.json').read_text(encoding='utf-8'))
    buffers = (STAGE / f'{name}.json').read_bytes()
    if (hashlib.sha256(buffers).hexdigest() != evidence['mesh_sha256']
            or evidence['candidate'] != 'least_horizontal_move'
            or evidence['maximum_seam_error_cm'] > .01):
        raise RuntimeError('Fjordstead needs the matching validated seabed buffers')
    coast = unreal.load_asset(f'{FOLDER}/MI_Coast_NortheastReach')
    if not coast:
        raise RuntimeError('Install the Northeast Reach coast material before importing the seabed')
    asset = import_mesh(name, coast)
    if asset.get_num_triangles(0) != evidence['triangles']:
        raise RuntimeError('Fjordstead seabed triangle count changed during import')


if os.getenv('SCALEBORN_COAST_IMPORT_FJORDSTEAD') == '1':
    import_fjordstead_seabed()
else:
    materials_only = os.getenv('SCALEBORN_COAST_MATERIALS_ONLY') == '1'
    atlas = unreal.load_asset(f'{FOLDER}/T_CoastSurface') if materials_only else import_atlas()
    assert atlas, 'Could not load the shoreline surface'
    material = build_material(atlas)
    if materials_only:
        for island in SURFACES:
            mesh = unreal.load_asset(f'{FOLDER}/SM_{island}')
            assert mesh, island
            mesh.set_material(0, build_island_material(island, material))
            assert ASSETS.save_loaded_asset(mesh, False)
        unreal.log(f'REFERENCE_COAST updated textures on {len(SURFACES)} terrain meshes')
    else:
        manifest = json.loads((STAGE / 'capture.json').read_text(encoding='utf-8'))['coastline']
        for island in manifest:
            import_mesh(island, build_island_material(island, material))
        data_dir = PROJECT / 'Content' / 'Scaleborn' / 'World' / 'ReferenceCoast'
        shutil.copyfile(STAGE / 'Shoreline.bin', data_dir / 'Shoreline.bin')
        unreal.log(f'REFERENCE_COAST imported {len(manifest)} terrain meshes')
