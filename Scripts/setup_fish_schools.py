"""Put schools of fish in the bays of LV_PirateBeach.

Run with the full editor:  UnrealEditor.exe Scaleborn.uproject -ExecCmds="py <path-without-spaces>/setup_fish_schools.py"
Needs the Scaleborn C++ module (AScalebornFishSchool) built and the fish pack in /Game/Fish (copied from Fish.zip's
Content/Fish; the 4.24 assets load in 5.9 as they are).

1. /Game/Scaleborn/Fish/M_SB_FishSwim: the pack's fish shading (diffuse, normal, ORM, alpha-masked fins) plus a
   World Position Offset tail beat for instanced meshes. A sine wave runs head to tail along the fish's length
   (mesh +Y; side to side on mesh X), growing towards the tail. PerInstanceCustomData[0] is the phase (radians,
   advanced by AScalebornFishSchool from each fish's speed), [1] scales the amplitude (turns, panic).
2. One material instance per species (MI_SB_Fish_<Species>) with the pack's textures and the head/length of its mesh.
3. /Game/Scaleborn/Water/MI_SB_Ocean_Clear on the level's WaterBodyOcean (the pack's M_Water stays untouched), so the
   fish show from above the water. The pack's ocean absorbs ~1-5 /m (Water_Material: absorption per cm =
   Absorption.a / Absorption.rgb / 2), opaque below about a metre; the clear one keeps red absorption high
   for the turquoise tint, makes green/blue 20-30x clearer, scatters less and refracts less (the pack's
   refraction shredded the fish into zigzags seen from above).
4. LV_PirateBeach: AScalebornFishSchool actors (label FishSchool_*) in the main bay, its mouth and the cove by the
   PlayerStart; each one's home box spans the top few metres of water, under the surface (z ~178).
   Re-running replaces them.
"""
import unreal, json, os, math

LEVEL = "/Game/Maps/PirateBeach/LV_PirateBeach"
FOLDER = "/Game/Scaleborn/Fish"
MAT = FOLDER + "/M_SB_FishSwim"
OUT = r"F:/dev/Scaleborn - Dragon Rider Game/ScalebornUnreal/Saved/Review/fish"
os.makedirs(OUT, exist_ok=True)
OCEAN_MI = "/Game/Scaleborn/Water/MI_SB_Ocean_Clear"
OCEAN_ABSORPTION_SCALE = (4.0, 20.0, 30.0)      # x the pack's Absorption rgb "distances" (bigger = clearer)
OCEAN_SCATTERING_A = 0.1                        # pack 0.5
OCEAN_SCALARS = {"Refraction": 1.04, "Default Near Normal Strength": 0.1, "Default Distant Normal Strength": 0.15}
WATER_Z = 178.0            # ocean surface on this map (see setup_playable_beach.py)
TOP_Z = WATER_Z - 70.0     # fish stay below this
SPECIES = {   # mesh, pack material instance
    "Trout": ("/Game/Fish/Meshes/SM_Trout", "/Game/Fish/Materials/Mi_Trout_01a"),
    "Salmon": ("/Game/Fish/Meshes/SM_Salmon", "/Game/Fish/Materials/Mi_Salmon_01a"),
    "WhiteFish": ("/Game/Fish/Meshes/SM_WhiteFish", "/Game/Fish/Materials/Mi_WhiteFish_01a"),
    "YellowPerch": ("/Game/Fish/Meshes/SM_YellowPerch", "/Game/Fish/Materials/Mi_YellowPerch_01a"),
    "LargeMouthBass": ("/Game/Fish/Meshes/SM_LargeMouthBass", "/Game/Fish/Materials/Mi_LargeMouthBass_01a"),
    "Carp": ("/Game/Fish/Meshes/SM_Carp", "/Game/Fish/Materials/Mi_Carp_01a"),
}
# name, centre x/y, half size x/y, bottom z, species, count, scale range. Depths from probe_fish_water.py's grid:
# the bay is 3-15 m deep, its mouth ~17 m; the cove west of the PlayerStart 4-9 m.
SCHOOLS = [
    ("FishSchool_BayInner",  -7900, -2600, 1100, 1300, -350, "Trout",          55, (0.75, 1.0)),
    ("FishSchool_BayCenter", -10300,    0, 1300, 1300, -400, "Salmon",         60, (0.8, 1.05)),
    ("FishSchool_BayEast",   -9900,  3000,  900,  900, -350, "YellowPerch",    45, (0.65, 0.9)),
    ("FishSchool_Cove",      -13600, -8500,  700,  900, -350, "WhiteFish",     50, (0.7, 0.95)),
    ("FishSchool_BayMouth",  -13800, -2500, 1300, 1300, -450, "LargeMouthBass", 50, (0.8, 1.1)),
    ("FishSchool_EastMouth", -14200,  3300,  800,  800, -450, "Carp",           35, (0.85, 1.15)),
]

eal = unreal.EditorAssetLibrary
MEL = unreal.MaterialEditingLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()
report = {"errors": []}

def sampler_for(tex):
    cs = tex.get_editor_property("compression_settings")
    srgb = tex.get_editor_property("srgb")
    T = unreal.MaterialSamplerType
    if cs == unreal.TextureCompressionSettings.TC_NORMALMAP:
        return T.SAMPLERTYPE_NORMAL
    if cs == unreal.TextureCompressionSettings.TC_MASKS:
        return T.SAMPLERTYPE_MASKS
    if cs == unreal.TextureCompressionSettings.TC_GRAYSCALE:
        return T.SAMPLERTYPE_GRAYSCALE if srgb else T.SAMPLERTYPE_LINEAR_GRAYSCALE
    if cs == unreal.TextureCompressionSettings.TC_ALPHA:
        return T.SAMPLERTYPE_ALPHA
    return T.SAMPLERTYPE_COLOR if srgb else T.SAMPLERTYPE_LINEAR_COLOR

def build_material():
    if eal.does_asset_exist(MAT):
        eal.delete_asset(MAT)
    mat = tools.create_asset("M_SB_FishSwim", FOLDER, unreal.Material, unreal.MaterialFactoryNew())
    mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_MASKED)
    mat.set_editor_property("used_with_instanced_static_meshes", True)
    mat.set_editor_property("used_with_static_lighting", False)
    ref = unreal.load_asset("/Game/Fish/Materials/Mi_Trout_01a")
    texs = {str(t.parameter_info.name): t.parameter_value for t in ref.texture_parameter_values}
    report["texture_types"] = {}

    def node(cls, x, y):
        return MEL.create_material_expression(mat, cls, x, y)

    def tex_param(name, x, y):
        n = node(unreal.MaterialExpressionTextureSampleParameter2D, x, y)
        n.set_editor_property("parameter_name", name)
        t = texs[name]
        n.set_editor_property("texture", t)
        n.set_editor_property("sampler_type", sampler_for(t))
        report["texture_types"][name] = [str(t.get_editor_property("compression_settings")), t.get_editor_property("srgb"), str(sampler_for(t))]
        return n

    def scalar(name, val, x, y):
        n = node(unreal.MaterialExpressionScalarParameter, x, y)
        n.set_editor_property("parameter_name", name)
        n.set_editor_property("default_value", val)
        return n

    def op(cls, a, b, x, y, a_out="", b_out=""):
        n = node(cls, x, y)
        MEL.connect_material_expressions(a, a_out, n, "A")
        if isinstance(b, (int, float)):
            n.set_editor_property("const_b", float(b))
        else:
            MEL.connect_material_expressions(b, b_out, n, "B")
        return n

    P = unreal.MaterialProperty
    dif = tex_param("DiffuseTex", -600, -300)
    nrm = tex_param("NormalTex", -600, 0)
    orm = tex_param("RGBTex", -600, 300)
    alp = tex_param("AlphaTex", -600, 600)
    MEL.connect_material_property(dif, "RGB", P.MP_BASE_COLOR)
    MEL.connect_material_property(nrm, "RGB", P.MP_NORMAL)
    MEL.connect_material_property(orm, "R", P.MP_AMBIENT_OCCLUSION)
    MEL.connect_material_property(orm, "G", P.MP_ROUGHNESS)
    # The pack's fish are near-fully metallic (B); underwater, where the reflections are dark water, that turns
    # them into black chrome. Scale it down so the skin texture reads.
    MEL.connect_material_property(op(unreal.MaterialExpressionMultiply, orm, scalar("MetalScale", 0.35, -400, 420), -250, 380, a_out="B"), "", P.MP_METALLIC)
    MEL.connect_material_property(alp, "R", P.MP_OPACITY_MASK)

    # --- tail beat (World Position Offset)
    lp = node(unreal.MaterialExpressionLocalPosition, -1600, 900)
    ly = node(unreal.MaterialExpressionComponentMask, -1400, 900)
    ly.set_editor_property("r", False); ly.set_editor_property("g", True); ly.set_editor_property("b", False); ly.set_editor_property("a", False)
    MEL.connect_material_expressions(lp, "", ly, "")
    head = scalar("HeadY", 21.0, -1400, 1000)
    length = scalar("BodyLength", 60.0, -1400, 1100)
    along = op(unreal.MaterialExpressionSubtract, head, ly, -1200, 950)                 # 0 at the snout, ~60 at the tail
    t = node(unreal.MaterialExpressionSaturate, -900, 950)
    MEL.connect_material_expressions(op(unreal.MaterialExpressionDivide, along, length, -1050, 950), "", t, "")
    w0 = op(unreal.MaterialExpressionMultiply, t, t, -750, 950)                          # bend grows towards the tail
    w = op(unreal.MaterialExpressionAdd, w0, 0.06, -600, 950)                            # a little head sway
    cd0 = node(unreal.MaterialExpressionPerInstanceCustomData, -1200, 1250)
    cd0.set_editor_property("data_index", 0)
    cd1 = node(unreal.MaterialExpressionPerInstanceCustomData, -600, 1350)
    cd1.set_editor_property("data_index", 1)
    cd1.set_editor_property("const_default_value", 1.0)
    k = scalar("WaveNumber", 0.05, -1200, 1150)                                          # rad/cm: ~half a wavelength per body
    arg = op(unreal.MaterialExpressionSubtract, cd0, op(unreal.MaterialExpressionMultiply, along, k, -1050, 1100), -900, 1200)
    sn = node(unreal.MaterialExpressionSine, -750, 1200)
    sn.set_editor_property("period", 2 * math.pi)
    MEL.connect_material_expressions(arg, "", sn, "")
    amp = scalar("SwimAmplitude", 5.0, -750, 1300)
    off = op(unreal.MaterialExpressionMultiply, op(unreal.MaterialExpressionMultiply, sn, w, -450, 1200),
             op(unreal.MaterialExpressionMultiply, amp, cd1, -450, 1320), -300, 1250)
    side = node(unreal.MaterialExpressionConstant3Vector, -300, 1400)
    side.set_editor_property("constant", unreal.LinearColor(1, 0, 0, 0))
    vec = op(unreal.MaterialExpressionMultiply, off, side, -150, 1300)
    xf = node(unreal.MaterialExpressionTransform, 0, 1300)
    xf.set_editor_property("transform_source_type", unreal.MaterialVectorCoordTransformSource.TRANSFORMSOURCE_LOCAL)
    xf.set_editor_property("transform_type", unreal.MaterialVectorCoordTransform.TRANSFORM_WORLD)
    MEL.connect_material_expressions(vec, "", xf, "")
    MEL.connect_material_property(xf, "", P.MP_WORLD_POSITION_OFFSET)
    MEL.recompile_material(mat)
    eal.save_loaded_asset(mat, False)
    return mat

def build_instances(mat):
    out = {}
    for sp, (mesh_path, mi_path) in SPECIES.items():
        path = f"{FOLDER}/MI_SB_Fish_{sp}"
        if eal.does_asset_exist(path):
            eal.delete_asset(path)
        mi = tools.create_asset(f"MI_SB_Fish_{sp}", FOLDER, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
        MEL.set_material_instance_parent(mi, mat)
        src = unreal.load_asset(mi_path)
        for tp in src.texture_parameter_values:
            MEL.set_material_instance_texture_parameter_value(mi, tp.parameter_info.name, tp.parameter_value)
        b = unreal.load_asset(mesh_path).get_bounds()
        MEL.set_material_instance_scalar_parameter_value(mi, "HeadY", b.origin.y + b.box_extent.y)
        MEL.set_material_instance_scalar_parameter_value(mi, "BodyLength", 2 * b.box_extent.y)
        MEL.set_material_instance_scalar_parameter_value(mi, "SwimAmplitude", 0.07 * b.box_extent.y * 2)
        MEL.update_material_instance(mi)
        eal.save_loaded_asset(mi, False)
        out[sp] = mi
    return out

def build_ocean():
    pack = unreal.load_asset("/Game/PIrateIsland/Materials/M_Water")
    if eal.does_asset_exist(OCEAN_MI):
        eal.delete_asset(OCEAN_MI)
    mi = tools.create_asset("MI_SB_Ocean_Clear", "/Game/Scaleborn/Water", unreal.MaterialInstanceConstant,
                            unreal.MaterialInstanceConstantFactoryNew())
    MEL.set_material_instance_parent(mi, pack)
    a = MEL.get_material_instance_vector_parameter_value(pack, "Absorption")
    sx = OCEAN_ABSORPTION_SCALE
    MEL.set_material_instance_vector_parameter_value(mi, "Absorption", unreal.LinearColor(a.r * sx[0], a.g * sx[1], a.b * sx[2], a.a))
    sc = MEL.get_material_instance_vector_parameter_value(pack, "Scattering")
    MEL.set_material_instance_vector_parameter_value(mi, "Scattering", unreal.LinearColor(sc.r, sc.g, sc.b, OCEAN_SCATTERING_A))
    for k, v in OCEAN_SCALARS.items():
        MEL.set_material_instance_scalar_parameter_value(mi, k, v)
    MEL.update_material_instance(mi)
    eal.save_loaded_asset(mi, False)
    return mi

try:
    mat = build_material()
    ocean_mi = build_ocean()
    mis = build_instances(mat)
    report["material"] = MAT
    report["instances"] = [m.get_path_name() for m in mis.values()]

    les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    if not les.load_level(LEVEL):
        raise RuntimeError("could not load " + LEVEL)
    for a in eas.get_all_level_actors():
        if a.get_actor_label().startswith("FishSchool_"):
            eas.destroy_actor(a)
        elif a.get_class().get_name() == "WaterBodyOcean":
            a.get_component_by_class(unreal.WaterBodyComponent).set_editor_property("water_material", ocean_mi)
            report["ocean_material"] = OCEAN_MI
    report["schools"] = []
    for name, x, y, ex, ey, bottom, sp, count, scale in SCHOOLS:
        cz, hz = (TOP_Z + bottom) / 2, (TOP_Z - bottom) / 2
        a = eas.spawn_actor_from_class(unreal.ScalebornFishSchool, unreal.Vector(x, y, cz))
        a.set_actor_label(name)
        a.set_folder_path("Fish")
        a.home_volume.set_box_extent(unreal.Vector(ex, ey, hz), False)
        a.set_editor_property("fish_mesh", unreal.load_asset(SPECIES[sp][0]))
        a.set_editor_property("fish_material", mis[sp])
        a.set_editor_property("fish_count", count)
        a.set_editor_property("scale_range", unreal.Vector2D(*scale))
        a.set_editor_property("water_surface_z", WATER_Z)
        if hasattr(a, "rerun_construction_scripts"):
            a.rerun_construction_scripts()
        report["schools"].append({"name": name, "center": [x, y, cz], "extent": [ex, ey, hz], "species": sp, "count": count})
    les.save_current_level()
except Exception:
    import traceback
    report["errors"].append(traceback.format_exc())
finally:
    open(os.path.join(OUT, "setup.json"), "w").write(json.dumps(report, indent=1, default=str))
    unreal.log("FISH SETUP " + json.dumps(report, default=str))
    unreal.SystemLibrary.quit_editor()
