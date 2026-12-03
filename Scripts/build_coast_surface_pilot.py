"""Inspect the installed coast or build project-owned physical surface meshes.

Run with UnrealEditor-Cmd -run=pythonscript -script=<path> -AllowCommandletRendering.
The default is read-only. Set SCALEBORN_BUILD_SURFACE_PILOT=1 to write the
SurfacePilot asset folder, or SCALEBORN_REFRESH_BEACH_MATERIAL=1 to update
the existing beach material packages without writing meshes.
"""

import hashlib
import json
import os
from pathlib import Path
import sys
import traceback

import unreal


PROJECT = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))
sys.path.insert(0, str(PROJECT / "Scripts"))
from coast_surface_geometry import (
    ASH_HEIGHT, BLEND_UV_SCALE, COAST_DATUM, FIRM_SAND_HEIGHT, FOREST_HALF_WIDTH, FOREST_MARGIN,
    SURFACES, WET_FADE_HEIGHT, partition, volcanic_approach,
)
from import_surface_vault import import_firewood, import_maps
from surface_vault_inventory import source_files

SOURCE = "/Game/Scaleborn/World/ReferenceCoast"
DESTINATION = f"{SOURCE}/SurfacePilot"
ASH_SPRAY = "/Game/Scaleborn/Environment/Snow/M_SB_SnowSpray"
TRACK_SOURCE = "/Game/Scaleborn/Environment/Snow/M_SB_SnowFootprint"
VENDOR_SAND = "/Game/DynamicDesertSlide/BP/Slide/PhyMat_Sand"
BEACH_SAND = "/Game/PIrateIsland/Textures/Surfaces/Beach_Sand/T_Beach_Sand_vletdha_4K"
VOLCANO_TERRAIN = "/Game/VolcanoLand/Textures/Terrain"
GRAVEL = "/Game/DwarvenCitadel/Textures/T_Gravels_A"
TREES = "/Game/VolcanoLand/Meshes/Trees"
TREE_SOURCE = "/Game/VolcanoLand/Materials/Trees/MI_Trees"
TREE_TEX = "/Game/VolcanoLand/Textures/Trees"
STAGE = Path(os.environ.get("SCALEBORN_COAST_DIR", str(PROJECT / "Saved/ReferenceCoast")))
ASSETS = unreal.EditorAssetLibrary
TOOLS = unreal.AssetToolsHelpers.get_asset_tools()
MATERIALS = unreal.MaterialEditingLibrary
PROPERTY = unreal.MaterialProperty
OUTPUT = unreal.CustomMaterialOutputType
CONTACT_PROPERTIES = {
    "WetSand": (0.70, 0.02),
    "Grass": (0.72, 0.04),
    "Ash": (0.51, 0.02),
    "Stone": (0.74, 0.12),
    "Gravel": (0.69, 0.06),
    "VolcanicSand": (0.58, 0.03),
    "BurntSoil": (0.7, 0.03),
}
CHANNELS = (PROPERTY.MP_BASE_COLOR, PROPERTY.MP_NORMAL, PROPERTY.MP_ROUGHNESS)
SOURCE_ASSETS = {
    "beach_sand": [f"{BEACH_SAND}_D", f"{BEACH_SAND}_N",
                   f"{BEACH_SAND.replace('Beach_Sand_vletdha', 'BeachSand_vletdha')}_ORDp"],
    "volcanic_sand": [f"{VOLCANO_TERRAIN}/T_VolcanicSand01_{suffix}" for suffix in ("B", "N", "ORD")],
    "cooled_lava_stone": [f"{VOLCANO_TERRAIN}/T_VolcanicRock01_{suffix}" for suffix in ("B", "N", "ORD")],
    "gravel": [f"{GRAVEL}_{suffix}" for suffix in ("BC", "N", "ORM")],
}


def asset_name(asset):
    return asset.get_path_name() if asset else None


def load(path, required=True):
    asset = unreal.load_asset(path) if ASSETS.does_asset_exist(path) else None
    if required and not asset:
        raise RuntimeError(f"Required asset is missing: {path}")
    return asset


def inspect_material(material):
    return {
        str(channel): {
            "node": asset_name(MATERIALS.get_material_property_input_node(material, channel)),
            "output": MATERIALS.get_material_property_input_node_output_name(material, channel),
        } for channel in CHANNELS
    }


def audit():
    coast = load(f"{SOURCE}/M_ReferenceCoast")
    report = {
        "parent": asset_name(coast),
        "live_channels": inspect_material(coast),
        "slide_physical_material": asset_name(load(VENDOR_SAND, False)),
        "snow_spray": asset_name(load(ASH_SPRAY, False)),
        "installed_candidates": {},
        "islands": {},
        "shore_z_cm": COAST_DATUM,
        "wet_to_dry_contact_z_cm": FIRM_SAND_HEIGHT,
    }
    for kind, paths in SOURCE_ASSETS.items():
        report["installed_candidates"][kind] = {path: asset_name(load(path, False)) for path in paths}
    for island in SURFACES:
        mesh = load(f"{SOURCE}/SM_{island}")
        material = mesh.get_material(0)
        if not isinstance(material, unreal.MaterialInstanceConstant):
            raise RuntimeError(f"{island}: expected the live coast material instance, got {asset_name(material)}")
        textures = {key: asset_name(MATERIALS.get_material_instance_texture_parameter_value(material, key))
                    for key in ("LowColor", "LowNormal", "HighColor", "HighNormal")}
        scalars = {key: MATERIALS.get_material_instance_scalar_parameter_value(material, key)
                   for key in ("BlendLow", "BlendHigh", "DetailRepeat")}
        report["islands"][island] = {
            "collision": str(mesh.get_editor_property("body_setup").get_editor_property("collision_trace_flag")),
            "static_mesh": asset_name(mesh),
            "triangles": mesh.get_num_triangles(0),
            "material": asset_name(material),
            "physical_material": asset_name(material.get_editor_property("phys_material")),
            "overrides_physical_material": material.get_editor_property("override_phys_material"),
            "parent": asset_name(material.get_editor_property("parent")),
            "texture_parameters": textures,
            "scalar_parameters": scalars,
        }
    return report


def create(name, kind, factory):
    asset = load(f"{DESTINATION}/{name}", False) or TOOLS.create_asset(name, DESTINATION, kind, factory)
    if not asset:
        raise RuntimeError(f"Could not create {name}")
    return asset


def duplicate(source, name):
    path = f"{DESTINATION}/{name}"
    asset = load(path, False) or ASSETS.duplicate_asset(source.get_path_name(), path)
    if not asset:
        raise RuntimeError(f"Could not duplicate {source.get_path_name()} to {path}")
    return asset


def save(asset):
    if not ASSETS.save_loaded_asset(asset, False):
        raise RuntimeError(f"Could not save {asset_name(asset)}")


def node(material, kind, x, y, **properties):
    result = MATERIALS.create_material_expression(material, kind, x, y)
    for key, value in properties.items():
        result.set_editor_property(key, value)
    return result


def custom(material, label, code, output_type, x, y, **inputs):
    slots = []
    for name in inputs:
        slot = unreal.CustomInput()
        slot.set_editor_property("input_name", name)
        slots.append(slot)
    result = node(material, unreal.MaterialExpressionCustom, x, y,
                  description=label, code=code, output_type=output_type,
                  inputs=slots)
    for name, (source, output) in inputs.items():
        if not MATERIALS.connect_material_expressions(source, output, result, name):
            raise RuntimeError(f"Could not connect {name} to {label}")
    return result


def material_input(material, channel):
    source = MATERIALS.get_material_property_input_node(material, channel)
    if not source:
        raise RuntimeError(f"No input on {asset_name(material)} for {channel}")
    return source, MATERIALS.get_material_property_input_node_output_name(material, channel)


def output(expression, channel):
    if not MATERIALS.connect_material_property(expression, "", channel):
        raise RuntimeError(f"Could not connect {channel}")


def use_baked_surface_mask(material, color):
    pending = [color]
    visited = set()
    while pending:
        current = pending.pop()
        if not current or current.get_path_name() in visited:
            continue
        visited.add(current.get_path_name())
        if isinstance(current, unreal.MaterialExpressionCustom) and current.get_editor_property("description") == "Blend the two ground surfaces":
            code = f"return smoothstep(Low, High, Elevation.x * {BLEND_UV_SCALE});"
            if current.get_editor_property("code") == code:
                return False
            uv = node(material, unreal.MaterialExpressionTextureCoordinate, -1270, -90, coordinate_index=2)
            if not MATERIALS.connect_material_expressions(uv, "", current, "Elevation"):
                raise RuntimeError("Could not connect baked terrain mask")
            current.set_editor_property("code", code)
            return True
        pending.extend(MATERIALS.get_inputs_for_material_expression(material, current))
    raise RuntimeError("The installed coast material no longer contains the surveyed blend expression")


def contact_material():
    material = duplicate(load(f"{SOURCE}/M_ReferenceCoast"), "M_CoastContact")
    color = material_input(material, PROPERTY.MP_BASE_COLOR)
    label = "Shore dampness over the coast color"
    changed_mask = use_baked_surface_mask(material, color[0])
    if isinstance(color[0], unreal.MaterialExpressionCustom) and color[0].get_editor_property("description") == label:
        if changed_mask:
            MATERIALS.recompile_material(material)
            save(material)
        return material
    roughness = material_input(material, PROPERTY.MP_ROUGHNESS)
    world = (node(material, unreal.MaterialExpressionWorldPosition, 120, 340), "")
    enable = (node(material, unreal.MaterialExpressionScalarParameter, 120, 550,
                   parameter_name="ShoreMoisture", default_value=0.0), "")
    wet = custom(material, "Ocean datum and dry-side wetness fade",
                 f"return Strength * (1 - smoothstep({COAST_DATUM}, {COAST_DATUM + WET_FADE_HEIGHT}, Position.z));",
                 OUTPUT.CMOT_FLOAT1, 340, 370, Strength=enable, Position=world)
    shaded = custom(material, label, "return Ground * lerp(1.0, 0.56, Wet);",
                    OUTPUT.CMOT_FLOAT3, 650, -480, Ground=color, Wet=(wet, ""))
    response = custom(material, "Ground roughness and wet response",
                      "float tone = dot(Ground, float3(0.299, 0.587, 0.114));\n"
                      "return lerp(saturate(Rough + (tone - 0.5) * 0.16), 0.44, Wet);",
                      OUTPUT.CMOT_FLOAT1, 650, 50, Ground=color, Rough=roughness, Wet=(wet, ""))
    output(shaded, PROPERTY.MP_BASE_COLOR)
    output(response, PROPERTY.MP_ROUGHNESS)
    MATERIALS.recompile_material(material)
    save(material)
    return material


def tint_spray(name, tint):
    material = duplicate(load(ASH_SPRAY), name)
    source, _ = material_input(material, PROPERTY.MP_BASE_COLOR)
    if isinstance(source, unreal.MaterialExpressionConstant3Vector):
        return
    soot = node(material, unreal.MaterialExpressionConstant3Vector, 10, 0,
                constant=unreal.LinearColor(*tint, 1.0))
    output(soot, PROPERTY.MP_BASE_COLOR)
    MATERIALS.recompile_material(material)
    save(material)


def contact_marks():
    material = duplicate(load(TRACK_SOURCE), "M_SB_SandContact")
    color = material_input(material, PROPERTY.MP_BASE_COLOR)
    label = "Color of disturbed loose ground"
    if isinstance(color[0], unreal.MaterialExpressionCustom) and color[0].get_editor_property("description") == label:
        return
    opacity = material_input(material, PROPERTY.MP_OPACITY)
    tint = node(material, unreal.MaterialExpressionVectorParameter, -40, 400, parameter_name="TrackTint",
                default_value=unreal.LinearColor(0.38, 0.24, 0.12, 1.0))
    ground = custom(material, label, "return Tint * lerp(0.55, 1.25, dot(Depth, float3(0.33,0.34,0.33)));",
                    OUTPUT.CMOT_FLOAT3, 260, 10, Tint=(tint, "RGB"), Depth=color)
    strength = custom(material, "Subtle loose ground mark", "return Mask * 0.58;",
                      OUTPUT.CMOT_FLOAT1, 260, 240, Mask=opacity)
    output(ground, PROPERTY.MP_BASE_COLOR)
    output(strength, PROPERTY.MP_OPACITY)
    MATERIALS.recompile_material(material)
    save(material)


def sampled_maps(material, maps, uv, x, y):
    outputs = {}
    for index, (kind, texture) in enumerate(maps.items()):
        sampler = {
            "BaseColor": unreal.MaterialSamplerType.SAMPLERTYPE_COLOR,
            "Normal": unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL,
        }.get(kind, unreal.MaterialSamplerType.SAMPLERTYPE_MASKS)
        texture_node = node(material, unreal.MaterialExpressionTextureSample, x, y + index * 170,
                            texture=texture, sampler_type=sampler)
        if not MATERIALS.connect_material_expressions(uv, "", texture_node, "UVs"):
            raise RuntimeError(f"Could not assign world UVs for {texture.get_path_name()}")
        outputs[kind] = (texture_node, "RGB" if kind in ("BaseColor", "Normal") else "R")
    return outputs


def world_detail(material, repeat):
    point = node(material, unreal.MaterialExpressionWorldPosition, 500, -900)
    depth = node(material, unreal.MaterialExpressionPixelDepth, 500, -760)
    uv = custom(material, "Scan scale in centimetres", f"return float2(Point.y, -Point.x) / {repeat:.1f};",
                OUTPUT.CMOT_FLOAT2, 720, -900, Point=(point, ""))
    return point, depth, uv


def blend_scanned_ground(material, sources, coverage, label):
    for index, (channel, kind) in enumerate(zip(CHANNELS, ("BaseColor", "Normal", "Roughness"))):
        original = material_input(material, channel)
        code = "return normalize(lerp(Original, Scan, Cover));" if kind == "Normal" else "return lerp(Original, Scan, Cover);"
        value_type = OUTPUT.CMOT_FLOAT1 if kind == "Roughness" else OUTPUT.CMOT_FLOAT3
        result = custom(material, f"{label} {kind}", code, value_type, 1550, -760 + index * 250,
                        Original=original, Scan=sources[kind], Cover=(coverage, ""))
        output(result, channel)
    MATERIALS.recompile_material(material)
    save(material)


def installed_blend(material, label):
    base, _ = material_input(material, PROPERTY.MP_BASE_COLOR)
    return isinstance(base, unreal.MaterialExpressionCustom) and base.get_editor_property("description") == label


def scanned_volcano(parent, maps):
    label = "Coal ash over loose volcanic sand"
    material = duplicate(parent, "M_SB_VolcanicScans")
    if installed_blend(material, f"{label} BaseColor"):
        return material
    point, depth, uv = world_detail(material, 200.0)
    baked = node(material, unreal.MaterialExpressionTextureCoordinate, 500, -590, coordinate_index=2)
    ash_uv = custom(material, "Coal ash scan spans 36 cm", "return float2(Point.y, -Point.x) / 36.0;",
                    OUTPUT.CMOT_FLOAT2, 720, -570, Point=(point, ""))
    ash = sampled_maps(material, maps["CoalAsh"], ash_uv, 980, -650)
    low_roughness = sampled_maps(material, {"Roughness": maps["LavaSand"]["Roughness"]}, uv, 980, -90)
    high_roughness = sampled_maps(material, {"Roughness": maps["LavaStone"]["Roughness"]}, uv, 980, 80)
    original = material_input(material, PROPERTY.MP_ROUGHNESS)
    value = custom(material, "Volcanic substrate roughness",
                   f"return lerp(Macro, lerp(Low, High, smoothstep(1700, 7600, Survey.x * {BLEND_UV_SCALE})), "
                   "1.0 - smoothstep(2500, 16000, ViewDepth));",
                   OUTPUT.CMOT_FLOAT1, 1300, 45, Macro=original, Low=low_roughness["Roughness"],
                   High=high_roughness["Roughness"], Survey=(baked, ""), ViewDepth=(depth, ""))
    output(value, PROPERTY.MP_ROUGHNESS)
    coat = custom(material, "Ash transition at the surveyed loose-ground boundary",
                  f"return (1 - smoothstep({ASH_HEIGHT - 230}, {ASH_HEIGHT + 230}, Survey.x * {BLEND_UV_SCALE})) "
                  "* (1 - smoothstep(2500, 16000, ViewDepth));",
                  OUTPUT.CMOT_FLOAT1, 1210, -590, Survey=(baked, ""), ViewDepth=(depth, ""))
    blend_scanned_ground(material, ash, coat, label)
    return material


def scanned_approach(parent, route, maps, forest):
    label = "Burned woodland surface" if forest else "Gravel road surface"
    name = "M_SB_BurntForestFloor" if forest else "M_SB_GravelRoad"
    material = duplicate(parent, name)
    if installed_blend(material, f"{label} BaseColor"):
        return material
    point, depth, uv = world_detail(material, 200.0)
    path = node(material, unreal.MaterialExpressionTextureCoordinate, 500, -590, coordinate_index=3)
    length = route["end_x"] - route["start_x"]
    width = route["half_width"]
    extent = FOREST_HALF_WIDTH if forest else width
    margin = FOREST_MARGIN if forest else 0.0
    fade = 100.0 if forest else 33.0
    coverage = custom(material, f"{label} rim",
                      f"float d = min(min(Route.x, 1 - Route.x) * {length} + {margin}, "
                      f"{extent} - abs(Route.y) * {width});\n"
                      "float breakUp = sin(Point.x * .095) * sin(Point.y * .075) * 10;\n"
                      f"return smoothstep(0.0, {fade}, d + breakUp) * (1 - smoothstep(4200.0, 18500.0, Distance));",
                      OUTPUT.CMOT_FLOAT1, 1260, -600, Route=(path, ""), Point=(point, ""), Distance=(depth, ""))
    blend_scanned_ground(material, sampled_maps(material, maps, uv, 970, -890), coverage, label)
    return material


def scanned_beach(parent, maps):
    material = duplicate(parent, "M_SB_BeachSandDetail")
    labels = {
        "BaseColor": (PROPERTY.MP_BASE_COLOR, "Beach scan signed fine color"),
        "Normal": (PROPERTY.MP_NORMAL, "Beach scan fine normal over ripples"),
        "Roughness": (PROPERTY.MP_ROUGHNESS, "Scanned roughness on dry beach sand"),
    }
    pending = {}
    for kind, (channel, label) in labels.items():
        existing = material_input(material, channel)
        if not isinstance(existing[0], unreal.MaterialExpressionCustom) or existing[0].get_editor_property("description") != label:
            pending[kind] = (existing, channel, label)
    if not pending:
        return material
    point, depth, uv = world_detail(material, 200.0)
    surface = node(material, unreal.MaterialExpressionTextureCoordinate, 500, -590, coordinate_index=2)
    samples = sampled_maps(material, {kind: maps[kind] for kind in pending}, uv, 970, -840)
    sand = f"1 - smoothstep(420, 1500, Survey.x * {BLEND_UV_SCALE})"
    fine = "float strength = (" + sand + ") * (1 - smoothstep(1200, 4800, Depth));\n"
    codes = {
        # The linear mean is measured from Beach_Sand_vletdha_4K_BaseColor.jpg.
        "BaseColor": fine
        + "float3 detail = clamp(Scan - float3(.28479, .25490, .20441), -.09, .09);\n"
          "return saturate(Existing + detail * (.22 * strength));",
        "Normal": fine
        + "float3 coarse = normalize(Existing);\n"
          "float3 detail = normalize(lerp(float3(0, 0, 1), normalize(Scan), .24 * strength));\n"
          "float3 t = coarse + float3(0, 0, 1);\n"
          "float3 u = detail * float3(-1, -1, 1);\n"
          "return normalize(t * (dot(t, u) / max(t.z, .001)) - u);",
        "Roughness": f"float dry = smoothstep({COAST_DATUM}, {COAST_DATUM + WET_FADE_HEIGHT}, Point.z);\n"
        + f"return lerp(Existing, Scan, ({sand}) * dry * (1 - smoothstep(2500, 16000, Depth)));",
    }
    for index, (kind, (existing, channel, label)) in enumerate(pending.items()):
        inputs = {"Existing": existing, "Scan": samples[kind], "Survey": (surface, ""), "Depth": (depth, "")}
        if kind == "Roughness":
            inputs["Point"] = (point, "")
        output_type = OUTPUT.CMOT_FLOAT1 if kind == "Roughness" else OUTPUT.CMOT_FLOAT3
        response = custom(material, label, codes[kind], output_type, 1300, 50 + index * 220, **inputs)
        output(response, channel)
    errors = list(MATERIALS.recompile_material(material))
    if errors:
        raise RuntimeError(f"Beach detail compile failed: {errors}")
    save(material)
    return material


def scanned_object(name, maps, decal=False):
    material = create(name, unreal.Material, unreal.MaterialFactoryNew())
    if MATERIALS.get_material_property_input_node(material, PROPERTY.MP_BASE_COLOR):
        return material
    uv = node(material, unreal.MaterialExpressionTextureCoordinate, -1000, 0)
    samples = sampled_maps(material, maps, uv, -650, 0)
    if decal:
        material.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
        material.set_editor_property("material_domain", unreal.MaterialDomain.MD_DEFERRED_DECAL)
    for property_name, attribute in zip((*CHANNELS, PROPERTY.MP_OPACITY), ("BaseColor", "Normal", "Roughness", "Opacity")):
        if attribute in samples:
            texture, channel = samples[attribute]
            if not MATERIALS.connect_material_property(texture, channel, property_name):
                raise RuntimeError(f"Could not connect {attribute} on {name}")
    MATERIALS.recompile_material(material)
    save(material)
    return material


def burned_dressing(route, maps, firewood_meshes):
    source = load(TREE_SOURCE)
    trees = duplicate(source, "MI_VolcanicBurnedTree")
    replacement = {f"{TREE_TEX}/T_Tree_{suffix}": load(f"{TREE_TEX}/T_TreeBurned_{suffix}")
                   for suffix in ("B", "N")}
    replacement[f"{TREE_TEX}/T_Tree_ORM"] = load(f"{TREE_TEX}/T_TreeBurned_ORMA")
    changed = []
    for name in MATERIALS.get_texture_parameter_names(source):
        current = MATERIALS.get_material_instance_texture_parameter_value(source, name)
        if current:
            new = replacement.get(current.get_path_name().split(".")[0])
            if new:
                assert MATERIALS.set_material_instance_texture_parameter_value(trees, name, new), str(name)
                changed.append(str(name))
    if len(changed) < 2:
        raise RuntimeError("Could not identify the installed tree bark color and normal inputs")
    MATERIALS.update_material_instance(trees)
    save(trees)

    firewood = scanned_object("M_SB_BurntFirewood", maps["BurntFirewood"])
    burnt_grass = scanned_object("M_SB_BurntGrassDecal", maps["BurntGrass"], decal=True)

    pieces = []

    def add(source_mesh, material, x, lateral, yaw, scale, collision, max_span=0.0):
        mesh = source_mesh
        if not mesh.get_path_name().startswith(DESTINATION):
            mesh = duplicate(source_mesh, f"SM_Approach_{source_mesh.get_name().removeprefix('SM_')}")
        save(mesh)
        extent = mesh.get_bounds().box_extent
        if collision and extent.z > 0:
            # Keep the highest branches in the same 4 to 7 m height band.
            scale /= 2.0 * extent.z
        elif max_span:
            scale = max_span / (2.0 * max(extent.x, extent.y))
        pieces.append({"mesh": asset_name(mesh), "source_mesh": asset_name(source_mesh),
                       "material": asset_name(material), "x_cm": route["start_x"] + x,
                       "y_cm": route["center_y"] + lateral, "hint_z_cm": route["survey_z"],
                       "yaw": yaw, "scale": scale, "collision": collision})

    for variant, x, lateral, yaw, height in (
        ("02", 210, -710, 31, 540), ("08", 420, 660, -19, 490), ("01", 1000, 950, 143, 680),
        ("07", 1410, -890, -38, 430), ("11", 1850, 630, 58, 570), ("10", 2060, -730, 135, 460),
    ):
        add(load(f"{TREES}/SM_Tree{variant}"), trees, x, lateral, yaw, height, True)
    for index, (x, lateral, yaw, span) in enumerate(((260, 430, 80, 41), (1390, -410, -14, 36), (1850, 530, 116, 48))):
        add(firewood_meshes[index % len(firewood_meshes)], firewood, x, lateral, yaw, 1.0, False, max_span=span)
    for variant, x, lateral, yaw, scale in (
        ("01", 75, 188, 82, .44), ("03", 580, -202, 65, .48), ("06", 910, 251, -39, .52),
        ("07", 1380, 192, 109, .56), ("04", 1980, -211, 18, .48),
    ):
        add(load(f"/Game/DwarvenCitadel/Meshes/SM_PR_Gravel_A_{variant}"), None, x, lateral, yaw, scale, False)

    decals = []
    for x, lateral, yaw, half_size in (
        (120, -380, 82, 85), (530, 340, 45, 90), (810, -520, 22, 98), (1410, 360, 114, 85),
        (1770, -375, 61, 92), (2110, 315, -26, 86),
    ):
        decals.append({"material": asset_name(burnt_grass), "x_cm": route["start_x"] + x,
                       "y_cm": route["center_y"] + lateral, "hint_z_cm": route["survey_z"],
                       "yaw": yaw, "half_size_cm": half_size})
    return {"props": pieces, "decals": decals, "burned_tree_parameters": changed, "source": asset_name(source)}


def physical_materials():
    physical = {"DrySand": load(VENDOR_SAND)}
    for name, (friction, restitution) in CONTACT_PROPERTIES.items():
        material = create(f"PM_SB_{name}", unreal.PhysicalMaterial, unreal.PhysicalMaterialFactoryNew())
        material.set_editor_property("friction", friction)
        material.set_editor_property("restitution", restitution)
        save(material)
        physical[name] = material
    return physical


def build_instances(parents, island, original, physical, surfaces, maps):
    textures = {name: load(path) for name, path in original["texture_parameters"].items()}
    if island == "VolcanoLand":
        sand, stone = maps["LavaSand"], maps["LavaStone"]
        textures.update(LowColor=sand["BaseColor"], LowNormal=sand["Normal"],
                        HighColor=stone["BaseColor"], HighNormal=stone["Normal"])
    parameters = dict(original["scalar_parameters"], ShoreMoisture=float(island == "PirateBeach"))
    if island == "VolcanoLand":
        parameters["DetailRepeat"] = 200.0
    instances = []
    for surface in surfaces:
        instance = create(f"MI_Coast_{island}_{surface}", unreal.MaterialInstanceConstant,
                          unreal.MaterialInstanceConstantFactoryNew())
        MATERIALS.set_material_instance_parent(instance, parents.get(surface, parents[island]))
        for name, texture in textures.items():
            if not MATERIALS.set_material_instance_texture_parameter_value(instance, name, texture):
                raise RuntimeError(f"{island}: cannot assign {name}")
        for name, value in parameters.items():
            if not MATERIALS.set_material_instance_scalar_parameter_value(instance, name, value):
                raise RuntimeError(f"{island}: cannot assign {name}")
        instance.set_editor_property("phys_material", physical[surface])
        instance.set_editor_property("override_phys_material", True)
        MATERIALS.update_material_instance(instance)
        save(instance)
        instances.append(instance)
    return instances


def refresh_beach_materials(report):
    original = report["islands"]["PirateBeach"]
    color, normal, _ = SOURCE_ASSETS["beach_sand"]
    scan = {"BaseColor": load(color), "Normal": load(normal),
            "Roughness": load(f"{DESTINATION}/Source/BeachSand/T_SB_BeachSand_Roughness")}
    parent = load(f"{DESTINATION}/M_CoastContact")
    beach_material = load(f"{DESTINATION}/M_SB_BeachSandDetail")
    instances = [load(f"{DESTINATION}/MI_Coast_PirateBeach_{surface}") for surface in SURFACES["PirateBeach"]]
    for instance in instances:
        if instance.get_editor_property("parent") != beach_material:
            raise RuntimeError(f"Unexpected material parent for {asset_name(instance)}")
    material = scanned_beach(parent, scan)
    live_textures = {name: load(original["texture_parameters"][name]) for name in ("LowColor", "LowNormal")}
    repeat = original["scalar_parameters"]["DetailRepeat"]
    rows = []
    for instance in instances:
        physical = instance.get_editor_property("phys_material")
        override = instance.get_editor_property("override_phys_material")
        changed = False
        for name, texture in live_textures.items():
            if MATERIALS.get_material_instance_texture_parameter_value(instance, name) != texture:
                if not MATERIALS.set_material_instance_texture_parameter_value(instance, name, texture):
                    raise RuntimeError(f"Could not restore {name} for {asset_name(instance)}")
                changed = True
        if MATERIALS.get_material_instance_scalar_parameter_value(instance, "DetailRepeat") != repeat:
            if not MATERIALS.set_material_instance_scalar_parameter_value(instance, "DetailRepeat", repeat):
                raise RuntimeError(f"Could not restore DetailRepeat for {asset_name(instance)}")
            changed = True
        if changed:
            MATERIALS.update_material_instance(instance)
            save(instance)
        if instance.get_editor_property("phys_material") != physical or instance.get_editor_property("override_phys_material") != override:
            raise RuntimeError(f"Physical material changed on {asset_name(instance)}")
        rows.append({"path": asset_name(instance), "physical_material": asset_name(physical), "updated": changed})
    report["beach_material_refresh"] = {
        "material": asset_name(material), "instances": rows, "original_detail_repeat_cm": repeat,
        "original_ripple_textures": {name: asset_name(texture) for name, texture in live_textures.items()},
        "fine_scan_repeat_cm": 200, "fine_scan_textures": {name: asset_name(texture) for name, texture in scan.items()},
    }


def rebuild_mesh(island, data, instances):
    atlas_uv = [unreal.Vector2D(*uv) for uv in data["uv"]]
    buffers = unreal.GeometryScriptSimpleMeshBuffers(
        vertices=[unreal.Vector(*point) for point in data["vertices"]],
        normals=[unreal.Vector(*normal) for normal in data["normals"]],
        uv0=atlas_uv, uv1=atlas_uv,
        uv2=[unreal.Vector2D(*uv) for uv in data["surface_uv"]],
        uv3=[unreal.Vector2D(*uv) for uv in (data["route_uv"] or ())],
        triangles=[unreal.IntVector(*triangle) for triangle in data["triangles"]])
    mesh = unreal.DynamicMesh()
    unreal.GeometryScript_MeshEdits.append_buffers_to_mesh(mesh, buffers)
    ids = unreal.GeometryScript_List.convert_array_to_index_list(data["slots"])
    set_ids = getattr(unreal.GeometryScript_Materials, "set_all_triangle_material_i_ds", None)
    (set_ids or unreal.GeometryScript_Materials.set_all_triangle_material_ids)(mesh, ids)
    asset = duplicate(load(f"{SOURCE}/SM_{island}"), f"SM_{island}")
    options = unreal.GeometryScriptCopyMeshToAssetOptions(
        replace_materials=True, new_materials=instances, new_material_slot_names=list(data["surfaces"]))
    _, outcome = unreal.GeometryScript_AssetUtils.copy_mesh_to_static_mesh(mesh, asset, options,
                                                                          unreal.GeometryScriptMeshWriteLOD(lod_index=0))
    if outcome != unreal.GeometryScriptOutcomePins.SUCCESS:
        raise RuntimeError(f"{island}: {outcome}")
    body = asset.get_editor_property("body_setup")
    body.set_editor_property("collision_trace_flag", unreal.CollisionTraceFlag.CTF_USE_COMPLEX_AS_SIMPLE)
    if asset.get_num_triangles(0) != len(data["triangles"]):
        raise RuntimeError(f"{island}: imported triangle count differs from the classified source")
    read_lod = unreal.GeometryScriptMeshReadLOD(lod_type=unreal.GeometryScriptLODType.SOURCE_MODEL, lod_index=0)
    read, result = unreal.GeometryScript_AssetUtils.copy_mesh_from_static_mesh_v2(
        asset, unreal.DynamicMesh(), unreal.GeometryScriptCopyMeshFromAssetOptions(), read_lod)
    needed_uvs = 4 if data["route_uv"] else 3
    if result != unreal.GeometryScriptOutcomePins.SUCCESS or unreal.GeometryScript_MeshQueries.get_num_uv_sets(read) < needed_uvs:
        raise RuntimeError(f"{island}: imported static mesh is missing the shared terrain blend UV channel")
    if any(asset.get_material(slot) != instance for slot, instance in enumerate(instances)):
        raise RuntimeError(f"{island}: imported material slots do not match collision surface order")
    save(asset)
    return asset_name(asset)


def build(report):
    stage_hash = hashlib.sha256((STAGE / "Shoreline.bin").read_bytes()).hexdigest()
    live = PROJECT / "Content/Scaleborn/World/ReferenceCoast/Shoreline.bin"
    if stage_hash != hashlib.sha256(live.read_bytes()).hexdigest():
        raise RuntimeError("Staged shoreline differs from the installed reference coast")
    report["survey_sha256"] = stage_hash
    sources = source_files()
    maps = import_maps(sources)
    firewood = import_firewood(sources["BurntFirewood"]["geometry"])
    report["vault_sources"] = sources
    report["imported_source_textures"] = {
        category: {slot: asset_name(texture) for slot, texture in assets.items()} for category, assets in maps.items()
    }
    capture_path = STAGE / "capture.json"
    route = volcanic_approach(json.loads(capture_path.read_text(encoding="utf-8")))
    data_by_island = {}
    for island, original in report["islands"].items():
        data = json.loads((STAGE / f"{island}.json").read_text(encoding="utf-8"))
        params = original["scalar_parameters"]
        if len(data["triangles"]) != original["triangles"]:
            raise RuntimeError(f"{island}: {STAGE} survey does not match the installed mesh")
        gravel = route if island == "VolcanoLand" else None
        classified = partition(data, island, params["BlendLow"], params["BlendHigh"], gravel, bool(gravel))
        if set(classified["surfaces"]) != set(classified["counts"]):
            raise RuntimeError(f"{island}: empty surface section: {classified['counts']}")
        if gravel:
            original["gravel_route"] = gravel
            original["source_surfaces"] = True
        data_by_island[island] = classified
    parent = contact_material()
    volcano = scanned_volcano(parent, maps)
    parents = {"PirateBeach": scanned_beach(parent, maps["BeachSand"]), "VolcanoLand": volcano,
               "PostApocalypticDesert": parent, "Gravel": scanned_approach(volcano, route, maps["GravelRoad"], False),
               "BurntSoil": scanned_approach(volcano, route, maps["BurntForestFloor"], True)}
    physical = physical_materials()
    tint_spray("M_SB_AshSpray", (.12, .095, .084))
    tint_spray("M_SB_VolcanicSandSpray", (.255, .203, .165))
    contact_marks()
    dressing = burned_dressing(route, maps, firewood)
    for island, data in data_by_island.items():
        original = report["islands"][island]
        instances = build_instances(parents, island, original, physical, data["surfaces"], maps)
        original["pilot_mesh"] = rebuild_mesh(island, data, instances)
        original["classified_triangles"] = data["counts"]
    location = PROJECT / "Content/Scaleborn/World/ReferenceCoast/SurfacePilot/VolcanicApproach.json"
    pending = location.with_suffix(".tmp")
    pending.write_text(json.dumps({"props": dressing["props"], "decals": dressing["decals"]}, indent=2), encoding="utf-8")
    pending.replace(location)
    report["volcanic_dressing"] = dressing


result = {}
build_requested = os.environ.get("SCALEBORN_BUILD_SURFACE_PILOT") == "1"
beach_refresh_requested = os.environ.get("SCALEBORN_REFRESH_BEACH_MATERIAL") == "1"
try:
    if build_requested and beach_refresh_requested:
        raise RuntimeError("Select one surface build mode")
    result = audit()
    if build_requested:
        build(result)
    elif beach_refresh_requested:
        refresh_beach_materials(result)
    result["passed"] = True
except Exception:
    result["passed"] = False
    result["error"] = traceback.format_exc()
    unreal.log_error(result["error"])
report_dir = PROJECT / "Saved/PlanVerification"
report_dir.mkdir(parents=True, exist_ok=True)
report_name = ("surface_pilot_build.json" if build_requested else
               "beach_material_refresh.json" if beach_refresh_requested else "surface_asset_audit.json")
(report_dir / report_name).write_text(json.dumps(result, indent=2), encoding="utf-8")
unreal.log(f"SCALEBORN_SURFACE_PILOT {result['passed']}: {report_dir / report_name}")
