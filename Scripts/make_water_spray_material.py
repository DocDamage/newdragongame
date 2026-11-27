# Builds /Game/Scaleborn/FX/M_SB_WaterSpray: lit translucent water for the dragon's spray droplets (instanced spheres).
# PerInstanceCustomData[0] is the droplet's opacity, so each droplet fades out on its own.
import unreal, json
OUT = r"F:/dev/Scaleborn - Dragon Rider Game/ScalebornUnreal/Saved/Review/spray_material.json"
report = {}
try:
    path, name = "/Game/Scaleborn/FX", "M_SB_WaterSpray"
    full = f"{path}/{name}"
    if unreal.EditorAssetLibrary.does_asset_exist(full):
        unreal.EditorAssetLibrary.delete_asset(full)
    mel = unreal.MaterialEditingLibrary
    m = unreal.AssetToolsHelpers.get_asset_tools().create_asset(name, path, unreal.Material, unreal.MaterialFactoryNew())
    m.set_editor_property("blend_mode", unreal.BlendMode.BLEND_TRANSLUCENT)
    m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_DEFAULT_LIT)
    m.set_editor_property("translucency_lighting_mode", unreal.TranslucencyLightingMode.TLM_SURFACE)
    m.set_editor_property("two_sided", False)
    m.set_editor_property("used_with_instanced_static_meshes", True)

    def expr(cls, x, y):
        return mel.create_material_expression(m, cls, x, y)
    base = expr(unreal.MaterialExpressionConstant3Vector, -600, -200)
    base.set_editor_property("constant", unreal.LinearColor(0.70, 0.84, 0.92, 1))
    mel.connect_material_property(base, "", unreal.MaterialProperty.MP_BASE_COLOR)
    rough = expr(unreal.MaterialExpressionConstant, -600, 0); rough.set_editor_property("r", 0.08)
    mel.connect_material_property(rough, "", unreal.MaterialProperty.MP_ROUGHNESS)
    spec = expr(unreal.MaterialExpressionConstant, -600, 80); spec.set_editor_property("r", 1.0)
    mel.connect_material_property(spec, "", unreal.MaterialProperty.MP_SPECULAR)
    # A little self-light so droplets read as bright white against the sea even in shade.
    emis = expr(unreal.MaterialExpressionConstant3Vector, -600, 160)
    emis.set_editor_property("constant", unreal.LinearColor(0.16, 0.20, 0.24, 1))
    mel.connect_material_property(emis, "", unreal.MaterialProperty.MP_EMISSIVE_COLOR)
    # Opacity = per-instance alpha * (denser in the middle of each droplet than at its rim).
    pid = expr(unreal.MaterialExpressionPerInstanceCustomData, -900, 300)
    pid.set_editor_property("data_index", 0)
    pid.set_editor_property("const_default_value", 1.0)
    fres = expr(unreal.MaterialExpressionFresnel, -900, 420)
    fres.set_editor_property("exponent", 1.5)
    one_minus = expr(unreal.MaterialExpressionOneMinus, -700, 420)
    mel.connect_material_expressions(fres, "", one_minus, "")
    lerp = expr(unreal.MaterialExpressionLinearInterpolate, -500, 420)
    lerp.set_editor_property("const_a", 0.0); lerp.set_editor_property("const_b", 0.8)
    mel.connect_material_expressions(one_minus, "", lerp, "Alpha")
    mul = expr(unreal.MaterialExpressionMultiply, -300, 340)
    mel.connect_material_expressions(pid, "", mul, "A")
    mel.connect_material_expressions(lerp, "", mul, "B")
    mel.connect_material_property(mul, "", unreal.MaterialProperty.MP_OPACITY)
    mel.recompile_material(m)
    unreal.EditorAssetLibrary.save_asset(full)
    report["saved"] = full
except Exception as e:
    report["error"] = repr(e)
finally:
    json.dump(report, open(OUT, "w"))
    unreal.SystemLibrary.quit_editor()
