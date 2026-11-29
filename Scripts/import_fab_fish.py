"""Import the prepared Fab fish (SourceArt/Fish, from blender_prepare_fab_fish.py + prepare_fab_fish_textures.py).

Run with the full editor:  UnrealEditor.exe Scaleborn.uproject -ExecCmds="py <path-without-spaces>/import_fab_fish.py"

/Game/Fish/Fab/
  Arapaima/   the Arapaima mesh, its skeleton and its 25 clips (A_Arapaima_<Action>)
  <Species>/  each species' mesh, own skeleton and its own copy of the 25 clips (A_<Species>_<Action>): the
              Arapaima's clips fitted to that body in Blender (rotations as they are, the root's travel scaled to
              the fish). Sharing one skeleton across bodies this different distorted the small fish on import.
  Seahorse/   SM_Seahorse (static; sways in the material)
  Textures/   T_<species>_<Channel>
  M_SB_FishSkin + MI_SB_FishSkin_<species>
Report: Saved/Review/fish/fab_import.json
"""
import unreal, json, os

SRC = r"F:/dev/Scaleborn - Dragon Rider Game/ScalebornUnreal/SourceArt/Fish"
ROOT = "/Game/Fish/Fab"
OUT = r"F:/dev/Scaleborn - Dragon Rider Game/ScalebornUnreal/Saved/Review/fish"
SPECIES = ["goldfish", "koi", "guppy", "javabarb", "colorful", "shark"]
NICE = {"goldfish": "Goldfish", "koi": "Koi", "guppy": "Guppy", "javabarb": "JavaBarb", "colorful": "ColorfulFish",
        "shark": "Shark", "arapaima": "Arapaima", "seahorse": "Seahorse"}
eal = unreal.EditorAssetLibrary
at = unreal.AssetToolsHelpers.get_asset_tools()
MEL = unreal.MaterialEditingLibrary
rep = {"errors": [], "species": {}}


def _set(obj, prop, val):
    try:
        obj.set_editor_property(prop, val)
    except Exception as e:
        rep["errors"].append(f"pipeline {prop}: {e}")


def pipeline(name, skeleton=None, anims=False, static=False):
    path = f"/Game/Pipelines/{name}"
    if eal.does_asset_exist(path):
        eal.delete_asset(path)
    asset = at.duplicate_asset(name, "/Game/Pipelines", unreal.load_asset("/Interchange/Pipelines/DefaultAssetsPipeline.DefaultAssetsPipeline"))
    c = asset.get_editor_property("common_skeletal_meshes_and_animations_properties")
    if skeleton:
        _set(c, "skeleton", skeleton)
    _set(c, "import_only_animations", False)
    _set(asset.get_editor_property("common_meshes_properties"), "force_all_mesh_as_type",
         unreal.InterchangeForceMeshType.IFMT_STATIC_MESH if static else unreal.InterchangeForceMeshType.IFMT_SKELETAL_MESH)
    mp = asset.get_editor_property("mesh_pipeline")
    _set(mp, "create_physics_asset", not static)
    _set(mp, "import_morph_targets", False)
    _set(asset.get_editor_property("animation_pipeline"), "import_animations", anims)
    mat = asset.get_editor_property("material_pipeline")
    _set(mat, "import_materials", False)
    _set(asset.get_editor_property("texture_pipeline"), "import_textures", False) if hasattr(asset, "texture_pipeline") else None
    eal.save_loaded_asset(asset)
    return path


def do_import(fbx, dest, pipe):
    if eal.does_directory_exist(dest):
        eal.delete_directory(dest)
    src = unreal.InterchangeManager.create_source_data(os.path.join(SRC, fbx))
    params = unreal.ImportAssetParameters()
    params.is_automated = True
    params.override_pipelines.append(unreal.SoftObjectPath(pipe))
    unreal.InterchangeManager.get_interchange_manager_scripted().import_asset(dest, src, params)
    eal.save_directory(dest)
    return [eal.load_asset(p) for p in eal.list_assets(dest, recursive=True)]


def import_textures():
    dest = ROOT + "/Textures"
    tasks = []
    for f in sorted(os.listdir(os.path.join(SRC, "textures"))):
        t = unreal.AssetImportTask()
        t.filename = os.path.join(SRC, "textures", f)
        t.destination_path = dest
        t.destination_name = "T_" + os.path.splitext(f)[0]
        t.automated = True
        t.replace_existing = True
        t.save = False
        tasks.append(t)
    at.import_asset_tasks(tasks)
    out = {}
    for t in tasks:
        name = os.path.splitext(os.path.basename(t.filename))[0]
        a = unreal.load_asset(f"{dest}/T_{name}")
        if not a:
            rep["errors"].append("texture failed " + name); continue
        ch = name.split("_")[-1]
        if ch == "Normal":
            a.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_NORMALMAP)
            a.set_editor_property("srgb", False)
        elif ch in ("Rough", "Metal", "AO", "Opacity", "White"):
            a.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_GRAYSCALE)
            a.set_editor_property("srgb", False)
        eal.save_loaded_asset(a, False)
        out[name] = a
    return out


def build_master():
    path = ROOT + "/M_SB_FishSkin"
    if eal.does_asset_exist(path):
        eal.delete_asset(path)
    m = at.create_asset("M_SB_FishSkin", ROOT, unreal.Material, unreal.MaterialFactoryNew())
    m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_MASKED)
    m.set_editor_property("two_sided", True)                      # thin fins
    m.set_editor_property("used_with_skeletal_mesh", True)
    m.set_editor_property("used_with_instanced_static_meshes", True)
    P = unreal.MaterialProperty
    def node(cls, x, y): return MEL.create_material_expression(m, cls, x, y)
    def tex(name, default, sampler, x, y):
        n = node(unreal.MaterialExpressionTextureSampleParameter2D, x, y)
        n.set_editor_property("parameter_name", name)
        n.set_editor_property("texture", unreal.load_asset(default))
        n.set_editor_property("sampler_type", sampler)
        return n
    def scalar(name, v, x, y):
        n = node(unreal.MaterialExpressionScalarParameter, x, y)
        n.set_editor_property("parameter_name", name); n.set_editor_property("default_value", v); return n
    def mul(a, b, x, y, a_out="", b_out=""):
        n = node(unreal.MaterialExpressionMultiply, x, y)
        MEL.connect_material_expressions(a, a_out, n, "A"); MEL.connect_material_expressions(b, b_out, n, "B"); return n
    S = unreal.MaterialSamplerType
    white = "/Engine/EngineResources/WhiteSquareTexture"            # colour default (base colour)
    gray = ROOT + "/Textures/T_default_White"                         # linear grayscale default (masks)
    bc = tex("BaseColorTex", white, S.SAMPLERTYPE_COLOR, -700, -400)
    tint = node(unreal.MaterialExpressionVectorParameter, -700, -250)
    tint.set_editor_property("parameter_name", "Tint"); tint.set_editor_property("default_value", unreal.LinearColor(1, 1, 1, 1))
    MEL.connect_material_property(mul(bc, tint, -450, -350, "RGB", ""), "", P.MP_BASE_COLOR)
    nm = tex("NormalTex", "/Engine/EngineMaterials/DefaultNormal", S.SAMPLERTYPE_NORMAL, -700, -100)
    MEL.connect_material_property(nm, "RGB", P.MP_NORMAL)
    rough = tex("RoughTex", gray, S.SAMPLERTYPE_LINEAR_GRAYSCALE, -700, 100)
    MEL.connect_material_property(mul(rough, scalar("RoughScale", 1.0, -700, 250), -450, 150, "R", ""), "", P.MP_ROUGHNESS)
    metal = tex("MetalTex", gray, S.SAMPLERTYPE_LINEAR_GRAYSCALE, -700, 350)
    MEL.connect_material_property(mul(metal, scalar("MetalScale", 0.0, -700, 500), -450, 400, "R", ""), "", P.MP_METALLIC)
    ao = tex("AOTex", gray, S.SAMPLERTYPE_LINEAR_GRAYSCALE, -700, 600)
    MEL.connect_material_property(ao, "R", P.MP_AMBIENT_OCCLUSION)
    op = tex("OpacityTex", gray, S.SAMPLERTYPE_LINEAR_GRAYSCALE, -700, 800)
    MEL.connect_material_property(op, "R", P.MP_OPACITY_MASK)
    # optional gentle sway (static seahorses): side-to-side bend growing with height, phase from per-instance data
    lp = node(unreal.MaterialExpressionLocalPosition, -1300, 1100)
    lz = node(unreal.MaterialExpressionComponentMask, -1150, 1100)
    for c, v in (("r", False), ("g", False), ("b", True), ("a", False)):
        lz.set_editor_property(c, v)
    MEL.connect_material_expressions(lp, "", lz, "")
    t = node(unreal.MaterialExpressionTime, -1300, 1250)
    cd = node(unreal.MaterialExpressionPerInstanceCustomData, -1300, 1350)
    cd.set_editor_property("data_index", 0)
    ph = node(unreal.MaterialExpressionAdd, -1100, 1300)
    MEL.connect_material_expressions(mul(t, scalar("SwayRate", 1.3, -1300, 1450), -1150, 1250), "", ph, "A")
    MEL.connect_material_expressions(cd, "", ph, "B")
    sn = node(unreal.MaterialExpressionSine, -950, 1300); sn.set_editor_property("period", 6.283185)
    MEL.connect_material_expressions(ph, "", sn, "")
    amp = mul(mul(sn, lz, -800, 1200), scalar("SwayAmp", 0.0, -950, 1450), -650, 1250)
    side = node(unreal.MaterialExpressionConstant3Vector, -650, 1400); side.set_editor_property("constant", unreal.LinearColor(1, 0, 0, 0))
    xf = node(unreal.MaterialExpressionTransform, -350, 1300)
    xf.set_editor_property("transform_source_type", unreal.MaterialVectorCoordTransformSource.TRANSFORMSOURCE_LOCAL)
    xf.set_editor_property("transform_type", unreal.MaterialVectorCoordTransform.TRANSFORM_WORLD)
    MEL.connect_material_expressions(mul(amp, side, -500, 1300), "", xf, "")
    MEL.connect_material_property(xf, "", P.MP_WORLD_POSITION_OFFSET)
    MEL.recompile_material(m)
    eal.save_loaded_asset(m, False)
    return m


def make_mi(sp, master, texs, extra=None):
    path = f"{ROOT}/MI_SB_FishSkin_{NICE[sp]}"
    if eal.does_asset_exist(path):
        eal.delete_asset(path)
    mi = at.create_asset(f"MI_SB_FishSkin_{NICE[sp]}", ROOT, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    MEL.set_material_instance_parent(mi, master)
    for ch, param in (("BaseColor", "BaseColorTex"), ("Normal", "NormalTex"), ("Rough", "RoughTex"), ("Metal", "MetalTex"),
                      ("AO", "AOTex"), ("Opacity", "OpacityTex")):
        t = texs.get(f"{sp}_{ch}")
        if t:
            MEL.set_material_instance_texture_parameter_value(mi, param, t)
    # metal maps: the fish scale sheen, kept modest (black chrome underwater otherwise, see fish-schools notes)
    MEL.set_material_instance_scalar_parameter_value(mi, "MetalScale", 0.35 if texs.get(f"{sp}_Metal") else 0.0)
    if not texs.get(f"{sp}_Rough"):
        MEL.set_material_instance_scalar_parameter_value(mi, "RoughScale", 0.45)
    for k, v in (extra or {}).items():
        MEL.set_material_instance_scalar_parameter_value(mi, k, v)
    MEL.update_material_instance(mi)
    eal.save_loaded_asset(mi, False)
    return mi


def assign(mesh, mi):
    if isinstance(mesh, unreal.SkeletalMesh):
        mats = mesh.materials
        for i in range(len(mats)):
            m = mats[i]; m.material_interface = mi; mats[i] = m
        mesh.materials = mats
    else:
        for i in range(len(mesh.static_materials)):
            mesh.set_material(i, mi)
    eal.save_loaded_asset(mesh, False)


def tidy_clips(folder, nice):
    """Rename imported takes to A_<Species>_<Action>, flag the *_RM clips as root motion; returns the clips."""
    out = []
    for p in eal.list_assets(folder, recursive=False):
        a = eal.load_asset(p)
        if not isinstance(a, unreal.AnimSequence):
            continue
        action = a.get_name().split("Armature_")[-1].split("_Anim_")[-1]
        new = f"{folder}/A_{nice}_{action}"
        if p.split(".")[0] != new and not eal.does_asset_exist(new):
            eal.rename_asset(p.split(".")[0], new)
            a = eal.load_asset(new)
        if a.get_name().endswith("_RM"):
            a.set_editor_property("enable_root_motion", True)
            eal.save_loaded_asset(a, False)
        out.append(a)
    return out


def set_retargeting(skel):
    """root.x AnimationScaled, every other bone Skeleton (C++ helper if Python can't reach the bone tree)."""
    try:
        fn = getattr(unreal.ScalebornFishTools, "set_fish_retargeting", None) if hasattr(unreal, "ScalebornFishTools") else None
        if fn:
            n = fn(skel, "root.x")
            eal.save_loaded_asset(skel, False)          # the modes only stick once the skeleton is saved
            rep["retargeting"] = f"helper set {n} bones, saved"
            return
    except Exception as e:
        rep["errors"].append("retarget helper: " + repr(e))
    rep["retargeting"] = "NOT SET (no helper)"


try:
    texs = import_textures()
    rep["textures"] = sorted(texs)
    master = build_master()
    # Arapaima: skeleton + clips
    assets = do_import("arapaima.fbx", ROOT + "/Arapaima", pipeline("PL_FabFish_Arapaima", anims=True))
    skm = [a for a in assets if isinstance(a, unreal.SkeletalMesh)][0]
    skel = skm.get_editor_property("skeleton")
    anims = tidy_clips(ROOT + "/Arapaima", "Arapaima")
    rep["arapaima"] = {"mesh": skm.get_path_name(), "skeleton": skel.get_path_name(),
                       "anims": {a.get_name(): round(a.get_play_length(), 2) for a in anims},
                       "root_motion_clips": [a.get_name() for a in anims if a.get_editor_property("enable_root_motion") or "_RM" in a.get_name()]}
    for a in anims:
        if a.get_name().endswith("_RM"):
            a.set_editor_property("enable_root_motion", True)
            eal.save_loaded_asset(a, False)
    assign(skm, make_mi("arapaima", master, texs))
    # species on the same skeleton
    for sp in SPECIES:
        assets = do_import(sp + ".fbx", f"{ROOT}/{NICE[sp]}", pipeline("PL_FabFish_" + NICE[sp], anims=True))
        meshes = [a for a in assets if isinstance(a, unreal.SkeletalMesh)]
        if not meshes:
            rep["errors"].append(sp + ": no skeletal mesh"); continue
        sm = meshes[0]
        assign(sm, make_mi(sp, master, texs))
        b = sm.get_bounds()
        clips = tidy_clips(f"{ROOT}/{NICE[sp]}", NICE[sp])
        rep["species"][sp] = {"mesh": sm.get_path_name(), "skeleton": sm.get_editor_property("skeleton").get_path_name(),
                              "clips": len(clips),
                              "extent_cm": [round(b.box_extent.x, 1), round(b.box_extent.y, 1), round(b.box_extent.z, 1)],
                              "slots": len(sm.materials), "extra_assets": [a.get_class().get_name() for a in assets]}
    # seahorse (static)
    assets = do_import("seahorse.fbx", ROOT + "/Seahorse", pipeline("PL_FabFish_Seahorse", static=True))
    sms = [a for a in assets if isinstance(a, unreal.StaticMesh)]
    if sms:
        assign(sms[0], make_mi("seahorse", master, texs, {"SwayAmp": 0.06, "SwayRate": 0.7}))
        b = sms[0].get_bounds()
        rep["species"]["seahorse"] = {"mesh": sms[0].get_path_name(), "extent_cm": [round(b.box_extent.x, 1), round(b.box_extent.y, 1), round(b.box_extent.z, 1)]}
    else:
        rep["errors"].append("seahorse: no static mesh")
except Exception:
    import traceback
    rep["errors"].append(traceback.format_exc())
finally:
    open(os.path.join(OUT, "fab_import.json"), "w").write(json.dumps(rep, indent=1, default=str))
    # save whatever the import left dirty, so quitting doesn't stop on a "save changes?" prompt
    unreal.EditorLoadingAndSavingUtils.save_dirty_packages(False, True)
    unreal.SystemLibrary.quit_editor()
