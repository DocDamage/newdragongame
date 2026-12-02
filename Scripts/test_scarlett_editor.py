"""Verify Scarlett's in-game editor, preview isolation, saved looks, and persistent morphs."""

import ast
import json
import os
from pathlib import Path
from time import monotonic
import traceback

import unreal


LEVEL = "/Game/Maps/PirateBeach/LV_PirateBeach"
PROJECT = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))
EDITOR = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
LEVELS = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
REPORT = {"passed": False, "checks": {}}
MATERIALS_ONLY = os.environ.get("SCALEBORN_WARDROBE_MATERIALS_ONLY") == "1"
CAPTURE_WARDROBE = os.environ.get("SCALEBORN_CAPTURE_WARDROBE") == "1"
REPORT_PATH = ("Saved/PlanVerification/wardrobe_materials_playtest.json" if MATERIALS_ONLY
               else "Saved/scarlett_editor_playtest.json")


def wait_for(condition, failure, timeout=45):
    deadline = monotonic() + timeout
    while not condition():
        assert monotonic() < deadline, failure
        yield


def exercise():
    if MATERIALS_ONLY:
        command_line = unreal.SystemLibrary.get_command_line()
        assert "-UserDir=" in command_line and "ScalebornWardrobeVerification-" in command_line, (
            "Run the wardrobe materials test with a fresh isolated user directory")
    assert LEVELS.load_level(LEVEL), LEVEL
    pause_class = unreal.load_class(None, "/Script/Scaleborn.ScalebornPauseMenu")
    appearance_class = unreal.load_class(None, "/Script/Scaleborn.ScalebornAppearanceMenu")
    outfit_class = unreal.load_class(None, "/Script/Scaleborn.ScalebornOutfitComponent")
    widget_class = unreal.load_class(None, "/Script/UMG.Widget")

    def widget(kind):
        return next((w for w in unreal.ObjectIterator(kind)
                     if w.call_method("IsInViewport") or w.call_method("GetParent")), None)

    def field(menu, name):
        return next((w for w in unreal.ObjectIterator(widget_class) if w.get_name() == name
                     and w.get_outer() and w.get_outer().get_outer() == menu), None)

    def click(menu, name):
        button = field(menu, name)
        assert button and button.call_method("GetIsEnabled"), name
        button.get_editor_property("OnClicked").broadcast()

    def adjust(menu, key, value):
        slider = field(menu, "CreatorShape" + key)
        assert slider and slider.call_method("GetParent").call_method("GetParent").call_method(
            "GetVisibility") != unreal.SlateVisibility.COLLAPSED, key
        assert slider.get_editor_property("MinValue") <= value <= slider.get_editor_property("MaxValue"), key
        slider.get_editor_property("OnValueChanged").broadcast(value)

    def start():
        LEVELS.editor_request_begin_play()
        yield from wait_for(EDITOR.get_game_world, "Play-in-editor did not start", 160)
        current = EDITOR.get_game_world()
        player = unreal.GameplayStatics.get_player_controller(current, 0)
        yield from wait_for(lambda: player and player.get_controlled_pawn(), "Scarlett did not spawn")
        outfit = player.get_controlled_pawn().get_component_by_class(outfit_class)
        yield from wait_for(lambda: outfit and outfit.get_outfit_actor(), "Scarlett's XANDRA outfit was not created")
        parts = {part.get_name(): part for part in outfit.get_outfit_actor()
                 .get_components_by_class(unreal.SkeletalMeshComponent)}
        assert all(name in parts for name in ("CharacterMesh0", "Torso", "Legs")), tuple(parts)
        return current, player, parts

    def open_menu():
        player.toggle_pause_menu()
        yield from wait_for(lambda: widget(pause_class), "The pause menu did not open")
        widget(pause_class).call_method("OpenAppearance")
        yield from wait_for(lambda: widget(appearance_class), "Rider Appearance did not open")
        look_menu = widget(appearance_class)
        status = field(look_menu, "AppearanceStatus")
        yield from wait_for(lambda: str(status.call_method("GetText")) != "Updating preview…", "The wardrobe preview never finished")
        assert str(status.call_method("GetText")) != "This look could not be previewed."
        return look_menu

    def visible_prop(name):
        return next((part for part in player.get_controlled_pawn().get_components_by_class(unreal.StaticMeshComponent)
                     if part.get_name() == name and part.is_visible()), None)

    def equip(key, name):
        player.simulate_key(key, True)
        for _ in range(3):
            yield
        player.simulate_key(key, False)
        yield from wait_for(lambda: visible_prop(name), f"{name} did not equip", 12)
        return visible_prop(name)

    def stand_on_test_floor():
        source = PROJECT / "Scripts/test_rider_animation_catalog.py"
        function, = [node for node in ast.parse(source.read_text(encoding="utf-8-sig")).body
                     if isinstance(node, ast.FunctionDef) and node.name == "platform"]
        scope = {"unreal": unreal}
        exec(compile(ast.Module(body=[function], type_ignores=[]), str(source), "exec"), scope)
        rider = player.get_controlled_pawn()
        movement = rider.get_component_by_class(unreal.CharacterMovementComponent)
        rider.set_actor_location_and_rotation(scope["platform"](world), unreal.Rotator(), False, True)
        movement.stop_movement_immediately()
        movement.set_movement_mode(unreal.MovementMode.MOVE_FALLING)
        yield from wait_for(movement.is_moving_on_ground, "Scarlett did not reach the test floor")

    def weights(parts):
        return tuple(part.get_morph_target(target) for part, target in (
            (parts["Torso"], "Body_ChestSizePos"),
            (parts["Torso"], "Body_HipsBigger"),
            (parts["Legs"], "Body_HipsBigger"),
            (parts["CharacterMesh0"], "NoseTipHeightPos"),
        ))

    def face_settings(parts):
        face = parts["CharacterMesh0"]
        eyes = face.get_material(1).get_vector_parameter_value("EyeColour")
        freckles = face.get_material(0).get_scalar_parameter_value("FrecklesAmount")
        return (eyes.r, eyes.g, eyes.b, freckles)

    def live_materials(mesh_name):
        torso = parts["Torso"]
        mesh = torso.get_skinned_asset()
        assert mesh.get_name() == mesh_name, mesh.get_path_name()
        slots = mesh.get_editor_property("materials")
        return {str(slot.get_editor_property("material_slot_name")): torso.get_material(index)
                for index, slot in enumerate(slots)}

    def material_paths(materials):
        return {name: material.get_path_name() if material else None for name, material in materials.items()}

    def apply_wardrobe():
        yield from wait_for(lambda: field(menu, "AppearanceApply").call_method("GetIsEnabled"),
                            "The requested wardrobe material could not be previewed")
        click(menu, "AppearanceApply")

    def capture_portrait(name):
        if not CAPTURE_WARDROBE:
            return
        for _ in range(12):
            yield
        target = next((item for item in unreal.ObjectIterator(unreal.TextureRenderTarget2D) if item.get_outer() == menu), None)
        assert target, "The wardrobe portrait render target is missing"
        directory = PROJECT / "Saved/PlanVerification/WardrobePortraits"
        directory.mkdir(parents=True, exist_ok=True)
        unreal.RenderingLibrary.export_render_target(world, target, str(directory), name + ".png")

    def verify_materials():
        edit = unreal.MaterialEditingLibrary
        skin_parameters = []
        for part_name, part in parts.items():
            if not part.is_visible():
                continue
            for slot, material in enumerate(part.get_materials()):
                if isinstance(material, unreal.MaterialInstanceDynamic):
                    texture_at = material.get_texture_parameter_value
                elif isinstance(material, unreal.MaterialInstanceConstant):
                    texture_at = lambda name: edit.get_material_instance_texture_parameter_value(material, name)
                else:
                    continue
                for parameter in edit.get_texture_parameter_names(material):
                    texture = texture_at(parameter)
                    if texture and "/_Master/Materials/Skin/Textures/" in texture.get_path_name():
                        skin_parameters.append({"part": part_name, "slot": slot, "parameter": str(parameter),
                                                "path": texture.get_path_name(),
                                                "virtual_streaming": texture.get_editor_property("virtual_texture_streaming")})
        REPORT["warrior_visible_skin_texture_parameters"] = skin_parameters
        click(menu, "AppearanceWardrobe")
        yield from capture_portrait("Warrior")
        for _ in range(3):
            click(menu, "AppearanceNext0")
        yield from apply_wardrobe()
        originals = live_materials("SK_Poncho")
        panel = "Poncho_poncho"
        assert len(originals) > 1 and panel in originals, list(originals)
        assert originals[panel].get_name() == "MI_Poncho_WovenFabric"
        original_paths = material_paths(originals)
        REPORT["poncho_materials_before_dye"] = original_paths
        yield from capture_portrait("PonchoOriginal")
        click(menu, "AppearanceNext1")
        yield from apply_wardrobe()
        dyed = live_materials("SK_Poncho")
        dyed_paths = material_paths(dyed)
        REPORT["poncho_materials_after_dye"] = dyed_paths
        assert set(dyed) == set(originals)
        assert all(dyed_paths[name] == path for name, path in original_paths.items() if name != panel)
        assert isinstance(dyed[panel], unreal.MaterialInstanceDynamic)
        tint = dyed[panel].get_vector_parameter_value("ClothColourA")
        assert abs(tint.r - .49) < .001 and abs(tint.g - .044) < .001 and abs(tint.b - .055) < .001, tint
        yield from capture_portrait("PonchoOxblood")
        click(menu, "AppearancePrevious1")
        yield from apply_wardrobe()
        assert material_paths(live_materials("SK_Poncho")) == original_paths
        REPORT["checks"]["Poncho applies Oxblood to the woven panel and restores Original"] = original_paths

        for _ in range(2):
            click(menu, "AppearanceNext0")
        yield from apply_wardrobe()
        plate = live_materials("SK_PlateArmor")
        plate_sources = {material.get_name() for material in plate.values() if material.get_name().endswith("_SourcePBR")}
        assert plate_sources == {f"MI_PlateArmor_{slot}_SourcePBR" for slot in ("Arm2", "ArmArmor", "Chest1", "Chest2")}, plate
        plate_paths = material_paths(plate)
        yield from capture_portrait("PlateArmor")
        click(menu, "AppearanceNext1")
        yield from apply_wardrobe()
        assert material_paths(live_materials("SK_PlateArmor")) == plate_paths
        REPORT["checks"]["Plate Armor preserves four source materials when dye changes"] = plate_paths

        click(menu, "AppearanceNext0")
        yield from apply_wardrobe()
        atlas, = [material for material in live_materials("SK_VikingSet").values()
                  if material.get_name() == "MI_VikingSet_aiStandardSurface1_SourcePBR"]
        metal = edit.get_material_instance_scalar_parameter_value(atlas, "MetallicSourceFactor")
        roughness = edit.get_material_instance_scalar_parameter_value(atlas, "RoughnessSourceFactor")
        assert abs(metal) < .001 and abs(roughness - .6) < .001, (metal, roughness)
        REPORT["checks"]["Viking Set uses the measured atlas and material factors"] = {
            "atlas": atlas.get_path_name(), "metallic": metal, "roughness": roughness}
        yield from capture_portrait("VikingSet")
        REPORT["passed"] = True

    world, player, parts = yield from start()
    yield from wait_for(lambda: unreal.GameplayStatics.get_time_seconds(world) > 1., "The beach did not initialize")
    if MATERIALS_ONLY:
        menu = yield from open_menu()
        yield from verify_materials()
        return
    yield from stand_on_test_floor()
    baseline = weights(parts)
    initial_face = face_settings(parts)
    assert player.set_quick_swap_slot(0, "Bow"), "The starter bow is missing"
    bow = yield from equip("Gamepad_LeftShoulder", "HeldWeapon")
    quiver = visible_prop("BowQuiver")
    assert str(bow.get_attach_socket_name()) == "hand_l" and quiver, "The bow or quiver was not attached"
    original_grip = bow.get_relative_transform().translation
    original_quiver = quiver.get_relative_transform().translation
    menu = yield from open_menu()
    click(menu, "AppearanceBody")
    adjust(menu, "Weight", 1.)
    adjust(menu, "Chest", .85)
    adjust(menu, "Hips", .65)
    click(menu, "AppearanceFace")
    adjust(menu, "NoseTip", .75)
    adjust(menu, "Freckles", .2)
    click(menu, "AppearanceNext7")  # Eye color
    assert weights(parts) == baseline and face_settings(parts) == initial_face, (
        "The preview changed live Scarlett before Apply")
    REPORT["checks"]["Preview leaves live Scarlett alone"] = baseline

    click(menu, "SavedLooksButton")
    name = field(menu, "SavedLookName")
    name.set_text("Tidemark custom look")
    name.get_editor_property("OnTextChanged").broadcast(name.call_method("GetText"))
    click(menu, "SavedLookSave")
    click(menu, "AppearanceApply")
    expected = (.85, .65, .65, .75)
    yield from wait_for(lambda: all(abs(got - want) < .001 for got, want in zip(weights(parts), expected)),
                        "Body or face morphs did not reach the live modular meshes")
    edited_face = face_settings(parts)
    assert edited_face[:3] != initial_face[:3] and abs(edited_face[3] - .2) < .001, edited_face
    REPORT["checks"]["Apply updates the live face and body"] = weights(parts)
    assert (bow.get_relative_transform().translation - original_grip).length() < .01
    carry_shift = (quiver.get_relative_transform().translation - original_quiver).length()
    assert 5. < carry_shift < 6., carry_shift
    REPORT["checks"]["Bow grip stays fixed and quiver gains body clearance"] = carry_shift

    click(menu, "AppearanceBack")
    click(menu, "AppearanceBody")
    click(menu, "ResetBodyShape")
    click(menu, "AppearanceFace")
    click(menu, "ResetFaceShape")
    click(menu, "AppearanceApply")
    assert all(abs(got - want) < .001 for got, want in zip(weights(parts), baseline)), (
        "Reset did not restore the authored preset", baseline, weights(parts))
    REPORT["checks"]["Reset restores Scarlett's authored proportions"] = weights(parts)

    click(menu, "SavedLooksButton")
    look_list = field(menu, "SavedLookList")
    assert look_list.get_children_count() == 1
    look_list.get_child_at(0).get_editor_property("OnClicked").broadcast()
    click(menu, "AppearanceApply")
    assert all(abs(got - want) < .001 for got, want in zip(weights(parts), expected)), weights(parts)
    REPORT["checks"]["Named looks restore proportions"] = weights(parts)

    click(menu, "AppearanceBack")
    click(menu, "AppearanceWardrobe")
    for _ in range(5):
        click(menu, "AppearanceNext0")  # Warrior to Plate Armor.
    yield from wait_for(lambda: field(menu, "AppearanceApply").call_method("GetIsEnabled"), "Plate Armor preview failed")
    click(menu, "AppearanceApply")
    armor = parts["Torso"].get_skinned_asset()
    assert armor.get_name() == "SK_PlateArmor", armor.get_path_name()
    assert all(abs(got - want) < .001 for got, want in zip(weights(parts), expected)), weights(parts)
    assert abs(parts["Torso"].get_morph_target("Body_WeightPos") - 1.) < .001
    assert (bow.get_relative_transform().translation - original_grip).length() < .01
    REPORT["checks"]["Plate Armor follows body morphs with the bow equipped"] = weights(parts)

    LEVELS.editor_request_end_play()
    yield from wait_for(lambda: EDITOR.get_game_world() is None, "The first session did not end")
    world, player, parts = yield from start()
    yield from wait_for(lambda: all(abs(got - want) < .001 for got, want in zip(weights(parts), expected)),
                        "The next session did not restore the applied proportions")
    REPORT["checks"]["Restart restores the applied look"] = weights(parts)

    inventory = player.get_controlled_pawn().get_component_by_class(unreal.InventoryComponent)
    yield from wait_for(lambda: inventory.get_all_items() and unreal.GameplayStatics.get_time_seconds(world) > 1.,
                        "The restarted armory did not initialize")
    yield from stand_on_test_floor()
    fixture = "ScalebornInventoryPIE"
    assert not unreal.GameplayStatics.does_save_game_exist(fixture, 0), "Use an isolated PIE profile"
    progress = unreal.GameplayStatics.create_save_game_object(unreal.ScalebornOathProgress)
    progress.set_editor_property("collected_mask", 31)
    progress.set_editor_property("defeated_gates", {
        unreal.Name("Oath.Wreck"), unreal.Name("Oath.Cave"), unreal.Name("Oath.Keep"),
        unreal.Name("Oath.Desert"), unreal.Name("Oath.Volcano"),
    })
    assert unreal.GameplayStatics.save_game_to_slot(progress, fixture, 0)
    try:
        assert player.scaleborn_load() and player.get_oath_shard_count() == 5
    finally:
        unreal.GameplayStatics.delete_game_in_slot(fixture, 0)
    yield from wait_for(lambda: visible_prop("StowedShatteredOath"), "The restored sword was not carried")
    stowed = visible_prop("StowedShatteredOath")
    offset = stowed.get_relative_transform().translation
    assert str(stowed.get_attach_socket_name()) == "pelvis"
    assert (offset - unreal.Vector(-10, 10, -8)).length() > 6., offset
    sword = yield from equip("O", "HeldWeapon")
    assert str(sword.get_attach_socket_name()) == "hand_r" and not stowed.is_visible()
    REPORT["checks"]["Shattered Oath clears the wider hip and draws to the right hand"] = offset.to_tuple()
    REPORT["passed"] = True


sequence = exercise()


def tick(_dt):
    try:
        next(sequence)
        return
    except StopIteration:
        pass
    except Exception:
        REPORT["error"] = traceback.format_exc()
        unreal.log_error(REPORT["error"])
    report = PROJECT / REPORT_PATH
    report.parent.mkdir(parents=True, exist_ok=True)
    report.write_text(json.dumps(REPORT, indent=2), encoding="utf-8")
    unreal.unregister_slate_post_tick_callback(handle)
    if EDITOR.get_game_world():
        LEVELS.editor_request_end_play()
    unreal.SystemLibrary.quit_editor()


unreal.EditorPythonScripting.set_keep_python_script_alive(True)
handle = unreal.register_slate_post_tick_callback(tick)
