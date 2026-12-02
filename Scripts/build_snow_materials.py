"""Import the snow textures and build the southern islands' snow assets (full editor, -RenderOffscreen).

/Game/Scaleborn/Environment/Snow:
  Textures/T_SB_*          from SourceArt/Snow (convert_snow_textures.py, make_snow_print_textures.py)
  MPC_SB_Snow              where the snow lies (Region = origin xy + direction xy, Shape = line, width, noise, radius)
  PM_SB_Snow               physical material of snowed ground (footprints and the slide look for it)
  M/MI_SB_SnowGround       masked snow layer over the island terrain: windswept snow, grass showing at the edge,
                           snowy stones on steep ground, ice cliff / ice wall on the steepest (low = wall)
  M/MI_SB_SnowCap          masked snow on the upward faces of props in the snow
  M_SB_SnowFootprint       DBuffer decal for boot prints (Mirror = right foot) and slide grooves (Groove = 1)
UScalebornSnowLibrary::GetSnowAmount mirrors SNOW_MASK_HLSL. Writes Saved/snow_materials.json.
"""
import json
from pathlib import Path
import traceback

import unreal

PROJECT = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))
SRC = PROJECT / "SourceArt" / "Snow"
FOLDER = "/Game/Scaleborn/Environment/Snow"
TEX = f"{FOLDER}/Textures"
ASSETS = unreal.EditorAssetLibrary
TOOLS = unreal.AssetToolsHelpers.get_asset_tools()
MEL = unreal.MaterialEditingLibrary
report = {"textures": 0}

REGION = (-172000.0, 192000.0, -0.912, 0.410)   # Southeast Coast origin, towards south/south-east
SHAPE = (0.0, 1500.0, 1100.0, 30000.0)          # snow line, half width of the edge band, edge noise, region radius

SNOW_MASK_HLSL = """
float2 L = WP.xy - Region.xy;
float2 D = normalize(Region.zw);
float along = dot(L, D);
float across = dot(L, float2(-D.y, D.x));
float sbNoise = Shape.z * (0.6 * sin(across / 2300.0) + 0.4 * sin(across / 870.0 + 1.3) + 0.3 * sin((across + along) / 1300.0));
float distanceSE = length(L);
float exposed = lerp(0.48, 1.0, smoothstep(40.0, 1150.0, WP.z));
float shore = smoothstep(Shape.x - Shape.y, Shape.x + Shape.y, along + sbNoise)
            * (1.0 - smoothstep(Shape.w * 0.87, Shape.w, distanceSE)) * exposed;
float highlands = smoothstep(2150.0, 5400.0, WP.z + sbNoise * 0.25)
                * (1.0 - smoothstep(36040.0, 53000.0, distanceSE));
float2 sw = WP.xy - Southwest.xy;
float drift = 980.0 * sin(sw.x / 11700.0) * cos(sw.y / 9900.0);
float southwest = Southwest.w * smoothstep(550.0, 3400.0, WP.z + drift)
                * (1.0 - smoothstep(Southwest.z * 0.88, Southwest.z, length(sw)));
float cove = SouthwestCove.w * (1.0 - smoothstep(SouthwestCove.z * 0.68, SouthwestCove.z, distance(WP.xy, SouthwestCove.xy)));
float snow = max(max(shore, highlands), max(southwest, cove)) * (1.0 - step(56000.0, WP.z));
"""

SAMPLE_HLSL = """
#define SB_S(T, uv) Texture2DSample(T, View.MaterialTextureBilinearWrapedSampler, uv)
"""


def texture(name, kind):
    path = f"{TEX}/{name}_{kind}"
    # The small procedural print textures are always re-imported (they get tuned); the scans only once.
    if not ASSETS.does_asset_exist(path) or name in ("T_SB_Footprint", "T_SB_SnowGroove"):
        task = unreal.AssetImportTask()
        task.filename = str(SRC / f"{name}_{kind}.png")
        task.destination_path = TEX
        task.destination_name = f"{name}_{kind}"
        task.replace_existing = True
        task.automated = True
        task.save = False
        TOOLS.import_asset_tasks([task])
    tex = unreal.load_asset(path)
    assert tex, f"could not import {path}"
    if kind == "N":
        tex.set_editor_property("srgb", False)
        tex.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_NORMALMAP)
    elif kind in ("ORD", "M"):
        tex.set_editor_property("srgb", False)
        tex.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_MASKS)
    else:
        tex.set_editor_property("srgb", True)
    tex.set_editor_property("lod_group", unreal.TextureGroup.TEXTUREGROUP_WORLD)
    ASSETS.save_loaded_asset(tex, False)
    report["textures"] += 1
    return tex


def new_asset(name, cls, factory):
    """Create the asset, or reuse it (materials are cleared and rebuilt in place: deleting a loaded asset and
    recreating it under the same name fails)."""
    path = f"{FOLDER}/{name}"
    if ASSETS.does_asset_exist(path):
        asset = unreal.load_asset(path)
        if isinstance(asset, unreal.Material):
            MEL.delete_all_material_expressions(asset)
        return asset
    asset = TOOLS.create_asset(name, FOLDER, cls, factory)
    assert asset, f"could not create {path}"
    return asset


def node(mat, cls, x, y, **props):
    expr = MEL.create_material_expression(mat, cls, x, y)
    for key, value in props.items():
        expr.set_editor_property(key, value)
    return expr


def custom(mat, x, y, code, inputs, out_type, extra=()):
    expr = node(mat, unreal.MaterialExpressionCustom, x, y)
    expr.set_editor_property("code", code)
    expr.set_editor_property("output_type", out_type)
    ins = []
    for name, _ in inputs:
        ci = unreal.CustomInput()
        ci.set_editor_property("input_name", name)
        ins.append(ci)
    expr.set_editor_property("inputs", ins)
    outs = []
    for name, kind in extra:
        o = unreal.CustomOutput()
        o.set_editor_property("output_name", name)
        o.set_editor_property("output_type", kind)
        outs.append(o)
    expr.set_editor_property("additional_outputs", outs)
    for name, src in inputs:
        src, pin = src if isinstance(src, tuple) else (src, "")
        assert MEL.connect_material_expressions(src, pin, expr, name), f"connect {name}"
    return expr


def tex_object(mat, tex, x, y, normal=False):
    expr = node(mat, unreal.MaterialExpressionTextureObject, x, y)
    expr.set_editor_property("texture", tex)
    expr.set_editor_property("sampler_type", unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL if normal
                             else unreal.MaterialSamplerType.SAMPLERTYPE_COLOR if tex.get_editor_property("srgb")
                             else unreal.MaterialSamplerType.SAMPLERTYPE_MASKS)
    return expr


def mask_inputs(mat, mpc, x, y):
    wp = node(mat, unreal.MaterialExpressionWorldPosition, x, y)
    region = node(mat, unreal.MaterialExpressionCollectionParameter, x, y + 120, collection=mpc, parameter_name="Region")
    shape = node(mat, unreal.MaterialExpressionCollectionParameter, x, y + 240, collection=mpc, parameter_name="Shape")
    sw = node(mat, unreal.MaterialExpressionCollectionParameter, x, y + 360, collection=mpc, parameter_name="Southwest")
    cove = node(mat, unreal.MaterialExpressionCollectionParameter, x, y + 480, collection=mpc, parameter_name="SouthwestCove")
    vn = node(mat, unreal.MaterialExpressionVertexNormalWS, x, y + 600)
    return [("WP", wp), ("Region", region), ("Shape", shape), ("Southwest", sw), ("SouthwestCove", cove), ("VN", vn)]


def connect_out(expr, output, prop):
    assert MEL.connect_material_property(expr, output, prop), f"connect {output} -> {prop}"


def build_mpc():
    path = f"{FOLDER}/MPC_SB_Snow"
    mpc = unreal.load_asset(path) if ASSETS.does_asset_exist(path) else \
        TOOLS.create_asset("MPC_SB_Snow", FOLDER, unreal.MaterialParameterCollection, unreal.MaterialParameterCollectionFactoryNew())
    params = []
    for name, value in (("Region", REGION), ("Shape", SHAPE), ("Southwest", (0, 0, 1, 0)), ("SouthwestCove", (0, 0, 1, 0))):
        p = unreal.CollectionVectorParameter()
        p.set_editor_property("parameter_name", name)
        p.set_editor_property("default_value", unreal.LinearColor(*value))
        params.append(p)
    mpc.set_editor_property("vector_parameters", params)
    ASSETS.save_loaded_asset(mpc, False)
    return mpc


def build_physmat():
    path = f"{FOLDER}/PM_SB_Snow"
    pm = unreal.load_asset(path) if ASSETS.does_asset_exist(path) else \
        TOOLS.create_asset("PM_SB_Snow", FOLDER, unreal.PhysicalMaterial, unreal.PhysicalMaterialFactoryNew())
    pm.set_editor_property("friction", 0.55)
    ASSETS.save_loaded_asset(pm, False)
    return pm


def build_ground(mpc):
    surfaces = ["T_SB_WindsweptSnow", "T_SB_SnowGroundGrass", "T_SB_SnowyStones", "T_SB_IceCliff", "T_SB_IceWall"]
    keys = ["Snow", "Grass", "Stone", "Cliff", "Wall"]
    mat = new_asset("M_SB_SnowGround", unreal.Material, unreal.MaterialFactoryNew())
    mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_MASKED)
    mat.set_editor_property("opacity_mask_clip_value", 0.5)
    inputs = mask_inputs(mat, mpc, -1800, 0)
    y = 500
    for surface, key in zip(surfaces, keys):
        for kind in ("BC", "N", "ORD"):
            inputs.append((f"{key}{kind}", tex_object(mat, texture(surface, kind), -1800, y, normal=kind == "N")))
            y += 130
    code = SAMPLE_HLSL + SNOW_MASK_HLSL + """
float3 nW = normalize(VN);
float slope = 1.0 - saturate(nW.z);
float2 uv = WP.xy / 200.0;
float2 uvMacro = WP.xy / 610.0 + 0.37;
float2 uvSide = (abs(nW.x) > abs(nW.y) ? WP.yz : WP.xz) / 400.0;
#define SB_N(T, uv) (float3((SB_S(T, uv).xy * 2.0 - 1.0), 0.0))
// Windswept snow at two scales so it does not tile.
float3 bc = lerp(SB_S(SnowBC, uv).rgb, SB_S(SnowBC, uvMacro).rgb, 0.45);
float3 nrm = SB_N(SnowN, uv) + SB_N(SnowN, uvMacro) * 0.5;
float4 ord = lerp(SB_S(SnowORD, uv), SB_S(SnowORD, uvMacro), 0.45);
// Edge of the snowfield: snow with grass and earth showing through, height-blended.
float4 gORD = SB_S(GrassORD, uv);
float edge = saturate((1.0 - smoothstep(0.45, 0.92, snow)) * (1.6 + (0.5 - gORD.b) * 1.4));
// Large, soft brightness and drift variation so the 2 m snow tiles don't read as a grid.
float macro = SB_S(SnowORD, WP.xy / 2300.0 + 0.11).b * 0.6 + SB_S(SnowORD, WP.xy / 5300.0 + 0.53).b * 0.4;
bc *= lerp(0.93, 1.05, macro);
bc = lerp(bc, SB_S(GrassBC, uv).rgb, edge);
nrm = lerp(nrm, SB_N(GrassN, uv), edge);
ord = lerp(ord, gORD, edge);
// Steep ground: windswept snowy stones, then ice (ice wall low by the sea, ice cliff higher up).
float4 sORD = SB_S(StoneORD, uvSide);
float steep = saturate(smoothstep(0.27, 0.38, slope) + (sORD.b - 0.5) * 0.5 * step(0.24, slope));
bc = lerp(bc, SB_S(StoneBC, uvSide).rgb, steep);
nrm = lerp(nrm, SB_N(StoneN, uvSide), steep);
ord = lerp(ord, sORD, steep);
float low = 1.0 - smoothstep(250.0, 650.0, WP.z);
float2 uvIce = uvSide * float2(1.0, 1.0 + low * 1.5);
float3 iceBC = lerp(SB_S(CliffBC, uvIce).rgb, SB_S(WallBC, uvIce * 2.0).rgb, low);
float3 iceN = lerp(SB_N(CliffN, uvIce), SB_N(WallN, uvIce * 2.0), low);
float4 iceORD = lerp(SB_S(CliffORD, uvIce), SB_S(WallORD, uvIce * 2.0), low);
float ice = smoothstep(0.38, 0.52, slope);
bc = lerp(bc, iceBC, ice);
nrm = lerp(nrm, iceN, ice);
ord = lerp(ord, iceORD, ice);
nrm.z = sqrt(saturate(1.0 - dot(nrm.xy, nrm.xy)));
Normal = normalize(nrm);
// Snow, not sand: cool, bright albedo where it is snow (not on the ice or the grass showing through).
bc = lerp(bc, saturate(bc * float3(1.0, 1.04, 1.12) + 0.04), saturate(1.0 - edge - ice));
Roughness = ord.g;
AO = ord.r;
Opacity = saturate(snow * 1.7 - 0.2 + (gORD.b - 0.5) * 0.7);
return bc;
"""
    out = unreal.CustomMaterialOutputType
    c = custom(mat, -900, 0, code, inputs, out.CMOT_FLOAT3,
               (("Normal", out.CMOT_FLOAT3), ("Roughness", out.CMOT_FLOAT1), ("AO", out.CMOT_FLOAT1), ("Opacity", out.CMOT_FLOAT1)))
    connect_out(c, "", unreal.MaterialProperty.MP_BASE_COLOR)
    connect_out(c, "Normal", unreal.MaterialProperty.MP_NORMAL)
    connect_out(c, "Roughness", unreal.MaterialProperty.MP_ROUGHNESS)
    connect_out(c, "AO", unreal.MaterialProperty.MP_AMBIENT_OCCLUSION)
    connect_out(c, "Opacity", unreal.MaterialProperty.MP_OPACITY_MASK)
    # Lift the layer off the grass terrain: deeper where the snow is full.
    lift = custom(mat, -900, -600, SNOW_MASK_HLSL + "return normalize(VN) * (2.5 + 7.0 * snow);",
                  mask_inputs(mat, mpc, -1800, -700), out.CMOT_FLOAT3)
    connect_out(lift, "", unreal.MaterialProperty.MP_WORLD_POSITION_OFFSET)
    MEL.layout_material_expressions(mat)
    MEL.recompile_material(mat)
    ASSETS.save_loaded_asset(mat, False)
    return mat


def build_cap(mpc):
    mat = new_asset("M_SB_SnowCap", unreal.Material, unreal.MaterialFactoryNew())
    mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_MASKED)
    mat.set_editor_property("opacity_mask_clip_value", 0.5)
    MEL.set_base_material_usage(mat, unreal.MaterialUsage.MATUSAGE_NANITE, True)
    inputs = mask_inputs(mat, mpc, -1800, 0)
    for i, kind in enumerate(("BC", "N", "ORD")):
        inputs.append((f"Snow{kind}", tex_object(mat, texture("T_SB_WindsweptSnow", kind), -1800, 500 + i * 130, normal=kind == "N")))
    code = SAMPLE_HLSL + SNOW_MASK_HLSL + """
float3 nW = normalize(VN);
float2 uv = WP.xy / 150.0;
float4 ord = SB_S(SnowORD, uv);
float up = smoothstep(0.42, 0.80, nW.z);
float3 n = float3(SB_S(SnowN, uv).xy * 2.0 - 1.0, 0.0);
n.z = sqrt(saturate(1.0 - dot(n.xy, n.xy)));
Normal = n;
Roughness = ord.g;
Opacity = saturate(up * (snow * 1.5) + (ord.b - 0.5) * 0.6 - 0.1);
return saturate(SB_S(SnowBC, uv).rgb * float3(1.0, 1.04, 1.12) + 0.04);
"""
    out = unreal.CustomMaterialOutputType
    c = custom(mat, -900, 0, code, inputs, out.CMOT_FLOAT3,
               (("Normal", out.CMOT_FLOAT3), ("Roughness", out.CMOT_FLOAT1), ("Opacity", out.CMOT_FLOAT1)))
    connect_out(c, "", unreal.MaterialProperty.MP_BASE_COLOR)
    connect_out(c, "Normal", unreal.MaterialProperty.MP_NORMAL)
    connect_out(c, "Roughness", unreal.MaterialProperty.MP_ROUGHNESS)
    connect_out(c, "Opacity", unreal.MaterialProperty.MP_OPACITY_MASK)
    lift = custom(mat, -900, -600, SNOW_MASK_HLSL + "float3 nW = normalize(VN); return nW * (1.5 + 3.0 * smoothstep(0.42, 0.8, nW.z) * snow);",
                  mask_inputs(mat, mpc, -1800, -700), out.CMOT_FLOAT3)
    connect_out(lift, "", unreal.MaterialProperty.MP_WORLD_POSITION_OFFSET)
    MEL.layout_material_expressions(mat)
    MEL.recompile_material(mat)
    ASSETS.save_loaded_asset(mat, False)
    return mat


def build_footprint():
    mat = new_asset("M_SB_SnowFootprint", unreal.Material, unreal.MaterialFactoryNew())
    mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    mat.set_editor_property("material_domain", unreal.MaterialDomain.MD_DEFERRED_DECAL)
    uv = node(mat, unreal.MaterialExpressionTextureCoordinate, -1800, 0)
    mirror = node(mat, unreal.MaterialExpressionScalarParameter, -1800, 120, parameter_name="Mirror", default_value=0.0)
    groove = node(mat, unreal.MaterialExpressionScalarParameter, -1800, 240, parameter_name="Groove", default_value=0.0)
    life = node(mat, unreal.MaterialExpressionDecalLifetimeOpacity, -1800, 360)
    inputs = [("UV", uv), ("Mirror", mirror), ("Groove", groove), ("Life", life)]
    for i, (key, name) in enumerate((("Foot", "T_SB_Footprint"), ("Groove", "T_SB_SnowGroove"))):
        inputs.append((f"{key}M", tex_object(mat, texture(name, "M"), -1800, 500 + i * 260)))
        inputs.append((f"{key}N", tex_object(mat, texture(name, "N"), -1800, 630 + i * 260, normal=True)))
    code = SAMPLE_HLSL.replace("MaterialTextureBilinearWrapedSampler", "MaterialTextureBilinearClampedSampler") + """
// Decal UV runs U along the print's length: the textures are drawn toe-up along V.
float2 p = float2(UV.y, UV.x);
p.x = lerp(p.x, 1.0 - p.x, Mirror);
float4 m = lerp(SB_S(FootM, p), SB_S(GrooveM, p), Groove);
float2 nxy = lerp(SB_S(FootN, p).xy, SB_S(GrooveN, p).xy, Groove) * 2.0 - 1.0;
nxy.x *= lerp(1.0, -1.0, Mirror);
nxy = float2(nxy.y, nxy.x);
// Grooves overlap end to end: fade both ends so the stamps merge into one trail.
m.r *= lerp(1.0, 0.45 + 0.55 * smoothstep(0.0, 0.35, p.y) * smoothstep(1.0, 0.65, p.y), Groove);
nxy *= 1.8;
float3 n = float3(nxy, sqrt(saturate(1.0 - dot(nxy, nxy))));
Normal = n;
Roughness = 0.72 - m.g * 0.12;
Opacity = m.r * saturate(Life);
// Shadowed, packed snow at the bottom of the print; bright pushed-up rim.
return lerp(float3(0.62, 0.67, 0.76), float3(0.30, 0.35, 0.47), saturate(m.g * 1.1)) + m.b * 0.12;
"""
    out = unreal.CustomMaterialOutputType
    c = custom(mat, -900, 0, code, inputs, out.CMOT_FLOAT3,
               (("Normal", out.CMOT_FLOAT3), ("Roughness", out.CMOT_FLOAT1), ("Opacity", out.CMOT_FLOAT1)))
    connect_out(c, "", unreal.MaterialProperty.MP_BASE_COLOR)
    connect_out(c, "Normal", unreal.MaterialProperty.MP_NORMAL)
    connect_out(c, "Roughness", unreal.MaterialProperty.MP_ROUGHNESS)
    connect_out(c, "Opacity", unreal.MaterialProperty.MP_OPACITY)
    MEL.layout_material_expressions(mat)
    mat.set_editor_property("material_domain", unreal.MaterialDomain.MD_DEFERRED_DECAL)
    mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    report["decal"] = [str(mat.get_editor_property("material_domain")), str(mat.get_editor_property("blend_mode"))]
    MEL.recompile_material(mat)
    ASSETS.save_loaded_asset(mat, False)
    return mat


def build_spray():
    mat = new_asset("M_SB_SnowSpray", unreal.Material, unreal.MaterialFactoryNew())
    mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    mat.set_editor_property("used_with_particle_sprites", True)
    sub = node(mat, unreal.MaterialExpressionParticleSubUV, -1200, 0)
    sub.set_editor_property("texture", unreal.load_asset("/Game/DynamicDesertSlide/BP/Slide/Effect/Texture/T_Smoke_SubUV"))
    color = node(mat, unreal.MaterialExpressionParticleColor, -1200, 300)
    code = """
float shape = saturate(dot(T.rgb, float3(0.333, 0.333, 0.334)) * T.a);
Opacity = shape * CA * 0.85;
return float3(0.90, 0.93, 1.0);
"""
    out = unreal.CustomMaterialOutputType
    c = custom(mat, -600, 0, code, [("T", (sub, "RGBA")), ("CA", (color, "A"))], out.CMOT_FLOAT3, (("Opacity", out.CMOT_FLOAT1),))
    connect_out(c, "", unreal.MaterialProperty.MP_BASE_COLOR)
    connect_out(c, "Opacity", unreal.MaterialProperty.MP_OPACITY)
    MEL.layout_material_expressions(mat)
    MEL.recompile_material(mat)
    ASSETS.save_loaded_asset(mat, False)
    return mat


def instance(name, parent):
    mi = new_asset(name, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    mi.set_editor_property("parent", parent)
    ASSETS.save_loaded_asset(mi, False)
    return mi


try:
    mpc = build_mpc()
    report["physmat"] = build_physmat().get_path_name()
    instance("MI_SB_SnowGround", build_ground(mpc))
    instance("MI_SB_SnowCap", build_cap(mpc))
    build_footprint()
    build_spray()
    # Remaining surfaces for later use (frozen sea, roads, cliffs).
    for name in ("FrozenLake", "Glacier", "SnowCliff", "TrampledSnow", "ChunkySnow", "FreshSnow", "SnowGroundPatchy", "DirtySnow"):
        for kind in ("BC", "N", "ORD"):
            texture(f"T_SB_{name}", kind)
    report["passed"] = True
except Exception:
    report["passed"] = False
    report["error"] = traceback.format_exc()
(PROJECT / "Saved" / "snow_materials.json").write_text(json.dumps(report, indent=1), encoding="utf-8")
unreal.SystemLibrary.quit_editor()
