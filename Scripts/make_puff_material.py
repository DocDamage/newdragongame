# Builds /Game/Scaleborn/FX/M_SB_Puff: soft translucent puffs drawn on instanced spheres, coloured per instance, for the
# dragon's wingtip vapour trails, dust clouds and underwater bubbles (UScalebornFlightAnimComponent, ScalebornFlightEffects.cpp).
# PerInstanceCustomData: [0] opacity, [1..3] colour (linear RGB).
import unreal, json
OUT = r"F:/dev/Scaleborn - Dragon Rider Game/ScalebornUnreal/Saved/Review/puff_material.json"
report = {}
try:
    path, name = "/Game/Scaleborn/FX", "M_SB_Puff"
    full = f"{path}/{name}"
    if unreal.EditorAssetLibrary.does_asset_exist(full):
        unreal.EditorAssetLibrary.delete_asset(full)
    mel = unreal.MaterialEditingLibrary
    m = unreal.AssetToolsHelpers.get_asset_tools().create_asset(name, path, unreal.Material, unreal.MaterialFactoryNew())
    m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_DEFAULT_LIT)
    m.set_editor_property("translucency_lighting_mode", unreal.TranslucencyLightingMode.TLM_VOLUMETRIC_NON_DIRECTIONAL)
    m.set_editor_property("used_with_instanced_static_meshes", True)

    def expr(cls, x, y):
        return mel.create_material_expression(m, cls, x, y)

    def custom(index, x, y, default):
        e = expr(unreal.MaterialExpressionPerInstanceCustomData, x, y)
        e.set_editor_property("data_index", index)
        e.set_editor_property("const_default_value", default)
        return e
    alpha = custom(0, -1100, 0, 1.0)
    r, g, b = custom(1, -1100, 150, 1.0), custom(2, -1100, 250, 1.0), custom(3, -1100, 350, 1.0)
    rg = expr(unreal.MaterialExpressionAppendVector, -900, 200)
    mel.connect_material_expressions(r, "", rg, "A")
    mel.connect_material_expressions(g, "", rg, "B")
    rgb = expr(unreal.MaterialExpressionAppendVector, -750, 250)
    mel.connect_material_expressions(rg, "", rgb, "A")
    mel.connect_material_expressions(b, "", rgb, "B")
    mel.connect_material_property(rgb, "", unreal.MaterialProperty.MP_BASE_COLOR)
    # A little self-light so puffs read in shade.
    glow = expr(unreal.MaterialExpressionMultiply, -550, 350)
    mel.connect_material_expressions(rgb, "", glow, "A")
    k = expr(unreal.MaterialExpressionConstant, -750, 420); k.set_editor_property("r", 0.25)
    mel.connect_material_expressions(k, "", glow, "B")
    mel.connect_material_property(glow, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    rough = expr(unreal.MaterialExpressionConstant, -550, 500); rough.set_editor_property("r", 0.9)
    mel.connect_material_property(rough, "", unreal.MaterialProperty.MP_ROUGHNESS)
    # Soft edges: opaque in the middle of the sphere, fading to nothing at its rim.
    fres = expr(unreal.MaterialExpressionFresnel, -1100, 600)
    fres.set_editor_property("exponent", 1.5)
    soft = expr(unreal.MaterialExpressionOneMinus, -900, 600)
    mel.connect_material_expressions(fres, "", soft, "")
    soft2 = expr(unreal.MaterialExpressionMultiply, -750, 600)
    mel.connect_material_expressions(soft, "", soft2, "A")
    mel.connect_material_expressions(soft, "", soft2, "B")
    op = expr(unreal.MaterialExpressionMultiply, -550, 600)
    mel.connect_material_expressions(alpha, "", op, "A")
    mel.connect_material_expressions(soft2, "", op, "B")
    mel.connect_material_property(op, "", unreal.MaterialProperty.MP_OPACITY)
    mel.recompile_material(m)
    unreal.EditorAssetLibrary.save_asset(full)
    report["saved"] = full
except Exception as e:
    report["error"] = repr(e)
finally:
    json.dump(report, open(OUT, "w"))
    unreal.SystemLibrary.quit_editor()
