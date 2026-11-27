"""Prepare flexible copies of the three stringless bow bodies and their materials."""

import unreal


WEAPONS = "/Game/Scaleborn/Rider/Weapons"
SOURCE = WEAPONS + "/Bowstrings"
OUTPUT = WEAPONS + "/BowFlex"
MATERIALS = OUTPUT + "/Materials"
MODELS = ("SM_AnimalSkinBow", "SM_DarkBow", "SM_EtherealBow")
assets = unreal.EditorAssetLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()
edit = unreal.MaterialEditingLibrary
wpo = unreal.MaterialProperty.MP_WORLD_POSITION_OFFSET


def connect(source, output, target, input_name):
    if not edit.connect_material_expressions(source, output, target, input_name):
        raise RuntimeError(f"Could not connect {source.get_name()} to {target.get_name()}/{input_name}")


def save(asset):
    if not assets.save_loaded_asset(asset, False):
        raise RuntimeError(f"Could not save {asset.get_path_name()}")
    return asset


def create_flex_function():
    name = "MF_BowLimbOffset"
    path = f"{MATERIALS}/{name}"
    if assets.does_asset_exist(path):
        return assets.load_asset(path)
    function = tools.create_asset(name, MATERIALS, unreal.MaterialFunction, unreal.MaterialFunctionFactoryNew())

    def node(node_type, x, y):
        return edit.create_material_expression_in_function(function, node_type, x, y)

    position = node(unreal.MaterialExpressionPreSkinnedPosition, -540, -80)
    flex = node(unreal.MaterialExpressionVectorParameter, -540, 100)
    flex.set_editor_property("parameter_name", "BowLimbFlex")
    flex.set_editor_property("default_value", unreal.LinearColor(0, 0, 1, 1))
    flex.set_editor_property("use_custom_primitive_data", True)
    flex.set_editor_property("primitive_data_index", 8)

    curve = node(unreal.MaterialExpressionCustom, -240, 0)
    curve.set_editor_property("description", "Bend the limbs while keeping the grip rigid")
    inputs = []
    for name in ("BowVertex", "Flex"):
        pin = unreal.CustomInput()
        pin.set_editor_property("input_name", name)
        inputs.append(pin)
    curve.set_editor_property("inputs", inputs)
    curve.set_editor_property("output_type", unreal.CustomMaterialOutputType.CMOT_FLOAT3)
    # Flex carries the local rearward displacement, inward displacement, and both anchor heights.
    curve.set_editor_property("code", """
float side = BowVertex.z >= 0.0 ? 1.0 : -1.0;
float span = side > 0.0 ? Flex.z : Flex.w;
float t = saturate((abs(BowVertex.z) / max(span, 1.0) - 0.16) / 0.84);
return float3(Flex.x, 0.0, -side * Flex.y) * (t * t);
""")
    connect(position, "", curve, "BowVertex")
    connect(flex, "RGBA", curve, "Flex")

    world = node(unreal.MaterialExpressionTransform, 0, 0)
    world.set_editor_property("transform_source_type", unreal.MaterialVectorCoordTransformSource.TRANSFORMSOURCE_LOCAL)
    world.set_editor_property("transform_type", unreal.MaterialVectorCoordTransform.TRANSFORM_WORLD)
    connect(curve, "", world, "")
    output = node(unreal.MaterialExpressionFunctionOutput, 210, 0)
    output.set_editor_property("output_name", "LimbOffset")
    connect(world, "", output, "")
    return save(function)


def flex_material(original, function, cache):
    key = original.get_path_name()
    if key in cache:
        return cache[key]
    path = f"{MATERIALS}/{original.get_name()}_BowFlex"
    if assets.does_asset_exist(path):
        material = assets.load_asset(path)
    else:
        material = assets.duplicate_asset(key, path)
        if isinstance(original, unreal.MaterialInstanceConstant):
            parent = flex_material(original.get_editor_property("parent"), function, cache)
            edit.set_material_instance_parent(material, parent)
        else:
            offset = edit.create_material_expression(material, unreal.MaterialExpressionMaterialFunctionCall, -280, 580)
            if not offset.set_material_function(function):
                raise RuntimeError(f"Could not assign the flex function to {path}")
            existing = edit.get_material_property_input_node(material, wpo)
            name = "LimbOffset"
            if existing:
                combined = edit.create_material_expression(material, unreal.MaterialExpressionAdd, -100, 580)
                connect(existing, edit.get_material_property_input_node_output_name(material, wpo), combined, "A")
                connect(offset, name, combined, "B")
                offset, name = combined, ""
            if not edit.connect_material_property(offset, name, wpo):
                raise RuntimeError(f"Could not connect the flex function to {path}")
        save(material)
    cache[key] = material
    return material


def main():
    function = create_flex_function()
    materials = {}
    for name in MODELS:
        source = assets.load_asset(f"{SOURCE}/{name}")
        path = f"{OUTPUT}/{name}"
        bow = assets.load_asset(path) if assets.does_asset_exist(path) else assets.duplicate_asset(source.get_path_name(), path)
        slots = source.get_editor_property("static_materials")
        expected = {}
        for index, slot in enumerate(slots):
            original = slot.get_editor_property("material_interface")
            if original:
                expected[index] = flex_material(original, function, materials)
                bow.set_material(index, expected[index])
        for index, slot in enumerate(bow.get_editor_property("static_materials")):
            if index in expected and slot.get_editor_property("material_interface") != expected[index]:
                raise RuntimeError(f"The flex material did not bind to {name} slot {index}")
        nanite = bow.get_editor_property("nanite_settings")
        if nanite.get_editor_property("enabled"):
            # Use the regular vertex path for the moving limbs, regardless of Nanite's WPO settings.
            nanite.set_editor_property("enabled", False)
            bow.set_editor_property("nanite_settings", nanite)
        save(bow)
    unreal.log(f"BOW FLEX BAKED {len(MODELS)} bodies and {len(materials)} surfaces")


if __name__ == "__main__":
    main()
