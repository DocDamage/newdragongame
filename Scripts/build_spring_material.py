"""Create the shallow, animated surface used by the Three Wells trough."""

import unreal


def build():
    folder = "/Game/Scaleborn/Water"
    name = "M_SB_SettlementSpring"
    path = f"{folder}/{name}"
    assets = unreal.EditorAssetLibrary
    materials = unreal.MaterialEditingLibrary
    material = assets.load_asset(path) if assets.does_asset_exist(path) else (
        unreal.AssetToolsHelpers.get_asset_tools().create_asset(name, folder, unreal.Material, unreal.MaterialFactoryNew()))
    assert material, f"Could not create {path}"
    materials.delete_all_material_expressions(material)
    material.set_editor_property("blend_mode", unreal.BlendMode.BLEND_OPAQUE)
    material.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_DEFAULT_LIT)

    uv = materials.create_material_expression(material, unreal.MaterialExpressionTextureCoordinate, -520, -60)
    time = materials.create_material_expression(material, unreal.MaterialExpressionTime, -520, 90)
    water = materials.create_material_expression(material, unreal.MaterialExpressionCustom, -200, 0)
    output_type = unreal.CustomMaterialOutputType
    water.set_editor_property("description", "Shallow spring ripples")
    water.set_editor_property("output_type", output_type.CMOT_FLOAT3)
    inputs = []
    for label in ("UV", "Time"):
        item = unreal.CustomInput()
        item.set_editor_property("input_name", label)
        inputs.append(item)
    water.set_editor_property("inputs", inputs)
    outputs = []
    for label, kind in (("WaterNormal", output_type.CMOT_FLOAT3), ("WaterRoughness", output_type.CMOT_FLOAT1),
                        ("WaterAmbient", output_type.CMOT_FLOAT3)):
        item = unreal.CustomOutput()
        item.set_editor_property("output_name", label)
        item.set_editor_property("output_type", kind)
        outputs.append(item)
    water.set_editor_property("additional_outputs", outputs)
    water.set_editor_property("code", """
float first = 6.28318 * (dot(UV, float2(4.1, 2.4)) - Time * 0.45);
float second = 6.28318 * (dot(UV, float2(-2.7, 6.2)) + Time * 0.34);
float wave = sin(first) * 0.32 + sin(second) * 0.23 + sin(first + second) * 0.11;
float depth = saturate(3.6 * min(min(UV.x, 1.0 - UV.x), min(UV.y, 1.0 - UV.y)));
float3 tint = lerp(float3(0.083, 0.30, 0.25), float3(0.027, 0.135, 0.145), depth);
WaterNormal = normalize(float3(0.16 * cos(first) - 0.11 * cos(second),
                              0.08 * cos(first) + 0.19 * cos(second), 1.0));
WaterRoughness = 0.16 + wave * 0.075;
WaterAmbient = tint * 0.07;
return tint * (1.0 + wave * 0.48);
""")
    materials.connect_material_expressions(uv, "", water, "UV")
    materials.connect_material_expressions(time, "", water, "Time")
    for output, channel in (
        ("", unreal.MaterialProperty.MP_BASE_COLOR),
        ("WaterNormal", unreal.MaterialProperty.MP_NORMAL),
        ("WaterRoughness", unreal.MaterialProperty.MP_ROUGHNESS),
        ("WaterAmbient", unreal.MaterialProperty.MP_EMISSIVE_COLOR),
    ):
        assert materials.connect_material_property(water, output, channel), output
    materials.recompile_material(material)
    assert assets.save_loaded_asset(material), f"Could not save {path}"
    unreal.log(f"Scaleborn spring material saved to {path}")


try:
    build()
finally:
    unreal.SystemLibrary.quit_editor()
