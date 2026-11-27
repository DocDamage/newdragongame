# Builds /Game/Scaleborn/FX/M_SB_FireJet: glowing, additive flame blobs for the dragon's fire breath (instanced spheres).
# PerInstanceCustomData[0] = brightness (fades each blob out), [1] = heat (1 at the jaws -> 0 at the far end).
# Colour runs from HotColor at the jaws to CoolColor as it cools; the defaults match the pack's purple flame.
import unreal, json
OUT = r"F:/dev/Scaleborn - Dragon Rider Game/ScalebornUnreal/Saved/Review/fire_material.json"
report = {}
try:
    path, name = "/Game/Scaleborn/FX", "M_SB_FireJet"
    full = f"{path}/{name}"
    if unreal.EditorAssetLibrary.does_asset_exist(full):
        unreal.EditorAssetLibrary.delete_asset(full)
    mel = unreal.MaterialEditingLibrary
    m = unreal.AssetToolsHelpers.get_asset_tools().create_asset(name, path, unreal.Material, unreal.MaterialFactoryNew())
    m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_ADDITIVE)
    m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_UNLIT)
    m.set_editor_property("used_with_instanced_static_meshes", True)

    def expr(cls, x, y):
        return mel.create_material_expression(m, cls, x, y)
    alpha = expr(unreal.MaterialExpressionPerInstanceCustomData, -1200, 0)
    alpha.set_editor_property("data_index", 0); alpha.set_editor_property("const_default_value", 1.0)
    heat = expr(unreal.MaterialExpressionPerInstanceCustomData, -1200, 150)
    heat.set_editor_property("data_index", 1); heat.set_editor_property("const_default_value", 1.0)
    hot = expr(unreal.MaterialExpressionVectorParameter, -1200, 300)
    hot.set_editor_property("parameter_name", "HotColor"); hot.set_editor_property("default_value", unreal.LinearColor(1.0, 0.72, 1.0, 1))
    cool = expr(unreal.MaterialExpressionVectorParameter, -1200, 500)
    cool.set_editor_property("parameter_name", "CoolColor"); cool.set_editor_property("default_value", unreal.LinearColor(0.45, 0.04, 0.95, 1))
    strength = expr(unreal.MaterialExpressionScalarParameter, -1200, 700)
    strength.set_editor_property("parameter_name", "Glow"); strength.set_editor_property("default_value", 6.0)

    col = expr(unreal.MaterialExpressionLinearInterpolate, -900, 400)
    mel.connect_material_expressions(cool, "", col, "A")
    mel.connect_material_expressions(hot, "", col, "B")
    mel.connect_material_expressions(heat, "", col, "Alpha")
    # Soft blob: bright through the middle, fading to nothing at the rim.
    fres = expr(unreal.MaterialExpressionFresnel, -1200, 850)
    fres.set_editor_property("exponent", 1.2)
    soft = expr(unreal.MaterialExpressionOneMinus, -1000, 850)
    mel.connect_material_expressions(fres, "", soft, "")
    soft2 = expr(unreal.MaterialExpressionMultiply, -850, 850)
    mel.connect_material_expressions(soft, "", soft2, "A")
    mel.connect_material_expressions(soft, "", soft2, "B")

    m1 = expr(unreal.MaterialExpressionMultiply, -650, 400)
    mel.connect_material_expressions(col, "", m1, "A")
    mel.connect_material_expressions(strength, "", m1, "B")
    m2 = expr(unreal.MaterialExpressionMultiply, -500, 400)
    mel.connect_material_expressions(m1, "", m2, "A")
    mel.connect_material_expressions(alpha, "", m2, "B")
    m3 = expr(unreal.MaterialExpressionMultiply, -350, 400)
    mel.connect_material_expressions(m2, "", m3, "A")
    mel.connect_material_expressions(soft2, "", m3, "B")
    mel.connect_material_property(m3, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    mel.recompile_material(m)
    unreal.EditorAssetLibrary.save_asset(full)
    report["saved"] = full
except Exception as e:
    report["error"] = repr(e)
finally:
    json.dump(report, open(OUT, "w"))
    unreal.SystemLibrary.quit_editor()
