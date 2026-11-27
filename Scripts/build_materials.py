"""Build Scaleborn's character master materials and Scarlett's material instances.

FBX cannot carry Blender node graphs (mix nodes, tints, channel splits), so Scarlett's skin, face,
hair, eyes and lashes arrive untextured. This script:
  1. imports the textures saved by blender_dump_textures.py,
  2. builds two master materials (opaque, masked two-sided),
  3. makes one material instance per Scarlett material slot from SPEC,
  4. assigns them to the skeletal mesh by slot name.
Run headless: UnrealEditor-Cmd Scaleborn.uproject -run=pythonscript -script=Scripts/build_materials.py
"""
import unreal, os

PROJ = unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir())
TEX_SRC = os.path.join(PROJ, "SourceArt", "Scarlett", "Textures")
TEX_DST = "/Game/Characters/Scarlett/Textures"
MAT_DST = "/Game/Characters/Scarlett/Materials"
MASTER_DIR = "/Game/Materials/Masters"
MESH = "/Game/Characters/Scarlett/Scarlett"
at = unreal.AssetToolsHelpers.get_asset_tools()
eal = unreal.EditorAssetLibrary
mel = unreal.MaterialEditingLibrary

# slot -> settings. Colours are linear, as in Blender.
SPEC = {
    "MI_Skin_F_Body_A":  dict(base="T_M_Skin_A_DIFF_1", normal="T_M_Skin_A_NRM_UNITY_7", orm="T_Skin_Body_ORM"),
    "M_Skin_F_Body_A":   dict(base="Ollie_Body_DIFF", normal="T_Skin_Ollie_Body_NRM", orm="T_Skin_Body_ORM_V2"),
    "MI_Skin_F_Face_A":  dict(base="T_Skin_Face_Talia_DIFF", normal="T_M_Skin_A_DirectX_NRM", orm="T_M_Skin_A_ORM"),
    "MI_Eyes_B":         dict(base="Eyes_Grey_DIFF", rough=0.05),
    "MI_Mouth":          dict(base="T_Teeth_DIFF", rough=0.35),
    "MI_Lashes":         dict(masked=True, tint=(0.098, 0.071, 0.059), tint_amount=1.0, opacity="T_Eyelashes_C_OP", rough=0.55),
    "M_Fluid":           dict(masked=True, opacity_const=0.0),       # eye moisture shell: hidden
    "M_Hair_Brown_B":    dict(masked=True, tint=(0.169, 0.162, 0.084), tint_amount=1.0, normal="hair_n",
                              opacity="hair_opacity", rough=0.45),
    "M_WarriorF02_Belt":   dict(base="T_Belt_WarriorF02_DIFF", normal="T_Belt_WarriorF02_NRM", rough=0.6),
    "M_WarriorF01_Boots":  dict(base="T_Boots_WarriorF_A_DIFF", normal="T_Boots_WarriorF_A_NRM", rough=0.55),
    "MI_WarriorF_02_Gloves": dict(base="T_WarriorF_02_Hands_DIFF", normal="T_WarriorF02_Hands_NRM", rough=0.6),
    "M_WarriorF02_Pants":  dict(base="T_WarriorF_02_Pants_DIFF", normal="T_WarriorF02_Legs_NRM_UNITY", rough=0.7),
    "M_WarriorF02_Torso":  dict(base="T_WarriorF_02_Torso_DIFF", normal="T_WarriorF02_Torso_NRM", rough=0.6),
    # cape: single-layer cloth, so it uses the two-sided master; deep crimson wool
    "M_SB_Cape":           dict(masked=True, tint=(0.056, 0.00042, 0.0046), tint_amount=1.0, rough=0.85),
}


def import_textures():
    tasks = []
    for f in sorted(os.listdir(TEX_SRC)):
        if f.lower().endswith(".png"):
            t = unreal.AssetImportTask()
            t.filename = os.path.join(TEX_SRC, f); t.destination_path = TEX_DST
            t.automated = True; t.replace_existing = True; t.save = False
            tasks.append(t)
    at.import_asset_tasks(tasks)
    for f in os.listdir(TEX_SRC):
        name = os.path.splitext(f)[0]
        tex = eal.load_asset(f"{TEX_DST}/{name}")
        if not tex:
            unreal.log_warning("texture missing after import: " + name); continue
        low = name.lower()
        if "nrm" in low or low.endswith("_n"):
            tex.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_NORMALMAP)
            tex.set_editor_property("srgb", False)
            tex.set_editor_property("flip_green_channel", "unity" in low)   # OpenGL-style maps
        elif "orm" in low:
            tex.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_MASKS)
            tex.set_editor_property("srgb", False)
        elif "opacity" in low or "_op" in low:
            tex.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_GRAYSCALE)
            tex.set_editor_property("srgb", False)
        eal.save_loaded_asset(tex)


def import_defaults():
    """White placeholder textures whose compression matches the Masks / Grayscale samplers."""
    src = os.path.join(PROJ, "SourceArt", "Common")
    tasks = []
    for f in ("T_Default_Mask.png", "T_Default_Gray.png"):
        t = unreal.AssetImportTask(); t.filename = os.path.join(src, f); t.destination_path = MASTER_DIR
        t.automated = True; t.replace_existing = True; tasks.append(t)
    at.import_asset_tasks(tasks)
    for n, comp in (("T_Default_Mask", unreal.TextureCompressionSettings.TC_MASKS),
                    ("T_Default_Gray", unreal.TextureCompressionSettings.TC_GRAYSCALE)):
        tex = eal.load_asset(f"{MASTER_DIR}/{n}")
        tex.set_editor_property("compression_settings", comp); tex.set_editor_property("srgb", False)
        eal.save_loaded_asset(tex, only_if_is_dirty=False)


def param_tex(mat, name, default, sampler, x, y):
    e = mel.create_material_expression(mat, unreal.MaterialExpressionTextureSampleParameter2D, x, y)
    e.set_editor_property("parameter_name", name)
    e.set_editor_property("texture", unreal.load_asset(default))
    e.set_editor_property("sampler_type", sampler)
    return e


def param_scalar(mat, name, val, x, y):
    e = mel.create_material_expression(mat, unreal.MaterialExpressionScalarParameter, x, y)
    e.set_editor_property("parameter_name", name); e.set_editor_property("default_value", val)
    return e


def build_master(name, masked):
    path = f"{MASTER_DIR}/{name}"
    if eal.does_asset_exist(path):
        eal.delete_asset(path)
    mat = at.create_asset(name, MASTER_DIR, unreal.Material, unreal.MaterialFactoryNew())
    if masked:
        mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_MASKED)
        mat.set_editor_property("two_sided", True)
    white = "/Engine/EngineResources/WhiteSquareTexture"
    # base colour = lerp(texture, tint, TintAmount)
    base = param_tex(mat, "BaseColor", white, unreal.MaterialSamplerType.SAMPLERTYPE_COLOR, -900, -300)
    tint = mel.create_material_expression(mat, unreal.MaterialExpressionVectorParameter, -900, -100)
    tint.set_editor_property("parameter_name", "Tint"); tint.set_editor_property("default_value", unreal.LinearColor(1, 1, 1, 1))
    amt = param_scalar(mat, "TintAmount", 0.0, -900, 0)
    lerp = mel.create_material_expression(mat, unreal.MaterialExpressionLinearInterpolate, -500, -200)
    mel.connect_material_expressions(base, "RGB", lerp, "A")
    mel.connect_material_expressions(tint, "", lerp, "B")
    mel.connect_material_expressions(amt, "", lerp, "Alpha")
    mel.connect_material_property(lerp, "", unreal.MaterialProperty.MP_BASE_COLOR)
    # normal
    nrm = param_tex(mat, "Normal", "/Engine/EngineMaterials/FlatNormal", unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL, -900, 150)
    mel.connect_material_property(nrm, "RGB", unreal.MaterialProperty.MP_NORMAL)
    # ORM (R occlusion, G roughness, B metallic) blended against constants by UseORM
    orm = param_tex(mat, "ORM", f"{MASTER_DIR}/T_Default_Mask", unreal.MaterialSamplerType.SAMPLERTYPE_MASKS, -900, 400)
    use = param_scalar(mat, "UseORM", 0.0, -900, 650)
    for out, prop, const_name, const_val, y in (("G", unreal.MaterialProperty.MP_ROUGHNESS, "Roughness", 0.6, 350),
                                                ("B", unreal.MaterialProperty.MP_METALLIC, "Metallic", 0.0, 500),
                                                ("R", unreal.MaterialProperty.MP_AMBIENT_OCCLUSION, "Occlusion", 1.0, 650)):
        c = param_scalar(mat, const_name, const_val, -650, y)
        l = mel.create_material_expression(mat, unreal.MaterialExpressionLinearInterpolate, -350, y)
        mel.connect_material_expressions(c, "", l, "A")
        mel.connect_material_expressions(orm, out, l, "B")
        mel.connect_material_expressions(use, "", l, "Alpha")
        mel.connect_material_property(l, "", prop)
    if masked:
        op = param_tex(mat, "Opacity", f"{MASTER_DIR}/T_Default_Gray", unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_GRAYSCALE, -900, 900)
        oc = param_scalar(mat, "OpacityConst", 1.0, -650, 1000)
        uo = param_scalar(mat, "UseOpacityTex", 0.0, -650, 1100)
        l = mel.create_material_expression(mat, unreal.MaterialExpressionLinearInterpolate, -350, 950)
        mel.connect_material_expressions(oc, "", l, "A")
        mel.connect_material_expressions(op, "R", l, "B")
        mel.connect_material_expressions(uo, "", l, "Alpha")
        mel.connect_material_property(l, "", unreal.MaterialProperty.MP_OPACITY_MASK)
    mel.recompile_material(mat)
    eal.save_loaded_asset(mat)
    return mat


def make_instance(slot, spec, masters):
    name = "MI_SB_" + slot
    path = f"{MAT_DST}/{name}"
    if eal.does_asset_exist(path):
        eal.delete_asset(path)
    mi = at.create_asset(name, MAT_DST, unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    mel.set_material_instance_parent(mi, masters["masked" if spec.get("masked") else "opaque"])
    tex = lambda n: eal.load_asset(f"{TEX_DST}/{n}")
    if "base" in spec: mel.set_material_instance_texture_parameter_value(mi, "BaseColor", tex(spec["base"]))
    if "normal" in spec: mel.set_material_instance_texture_parameter_value(mi, "Normal", tex(spec["normal"]))
    if "orm" in spec:
        mel.set_material_instance_texture_parameter_value(mi, "ORM", tex(spec["orm"]))
        mel.set_material_instance_scalar_parameter_value(mi, "UseORM", 1.0)
    if "tint" in spec:
        mel.set_material_instance_vector_parameter_value(mi, "Tint", unreal.LinearColor(*spec["tint"], 1.0))
        mel.set_material_instance_scalar_parameter_value(mi, "TintAmount", spec.get("tint_amount", 1.0))
    if "rough" in spec: mel.set_material_instance_scalar_parameter_value(mi, "Roughness", spec["rough"])
    if "opacity" in spec:
        mel.set_material_instance_texture_parameter_value(mi, "Opacity", tex(spec["opacity"]))
        mel.set_material_instance_scalar_parameter_value(mi, "UseOpacityTex", 1.0)
    if "opacity_const" in spec: mel.set_material_instance_scalar_parameter_value(mi, "OpacityConst", spec["opacity_const"])
    mel.update_material_instance(mi)
    eal.save_loaded_asset(mi)
    return mi


import_textures()
import_defaults()
masters = {"opaque": build_master("M_SB_Character", False), "masked": build_master("M_SB_Character_Masked", True)}
mesh = eal.load_asset(MESH)
mats = list(mesh.get_editor_property("materials"))   # struct copies: write each back by index
done = []
for i, sm in enumerate(mats):
    slot = str(sm.get_editor_property("material_slot_name"))
    if slot in SPEC:
        sm.set_editor_property("material_interface", make_instance(slot, SPEC[slot], masters))
        mats[i] = sm
        done.append(slot)
    else:
        unreal.log_warning("no material spec for slot " + slot)
mesh.set_editor_property("materials", mats)
eal.save_loaded_asset(mesh, only_if_is_dirty=False)
unreal.log("MATERIALS DONE " + ", ".join(done))
