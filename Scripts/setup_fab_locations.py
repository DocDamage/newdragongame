"""Build the Scaleborn house and dungeon levels from the local Fab content."""

import os
import traceback
from pathlib import Path
from math import atan2, cos, degrees, hypot, radians, sin

import unreal


HOUSE = "/Game/Alchemy_Hut"
ROMAN = "/Game/Volcanic_temple"
LOCATIONS = "/Game/Scaleborn/World/Locations"
GENERATED = unreal.Name("ScalebornGeneratedLocation")
HOME_THRESHOLD = unreal.Name("ScalebornHomeThreshold")
ACTORS = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
LEVELS = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
PROJECT = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))


def vec(point):
    return unreal.Vector(*point)


def spawn(actor_class, label, at, rotation=None, tags=()):
    actor = ACTORS.spawn_actor_from_class(actor_class, at, rotation or unreal.Rotator())
    assert actor, label
    actor.set_actor_label(label)
    actor.set_editor_property("tags", [GENERATED, *map(unreal.Name, tags)])
    return actor


def new_level(name):
    path = f"{LOCATIONS}/{name}"
    unreal.EditorAssetLibrary.make_directory(LOCATIONS)
    if unreal.EditorAssetLibrary.does_asset_exist(path):
        assert LEVELS.load_level(path), path
        for actor in ACTORS.get_all_level_actors():
            if GENERATED in actor.tags:
                ACTORS.destroy_actor(actor)
    else:
        assert LEVELS.new_level(path, False), path


def mesh_actor(asset, label, at, rotation, scale=(1, 1, 1), *, tags=(), collision="BlockAll"):
    actor = spawn(unreal.StaticMeshActor, label, at, rotation, tags)
    component = actor.static_mesh_component
    component.set_static_mesh(asset)
    component.set_collision_profile_name(collision)
    actor.set_actor_scale3d(vec(scale))
    return actor


def marker(label, label_tag, at, yaw=0):
    return spawn(unreal.TargetPoint, label, vec(at), unreal.Rotator(yaw=yaw), (label_tag,))


def assembly_root(label, at, stable_id, waterfront=False):
    role = "ScalebornWaterfrontAssembly" if waterfront else "ScalebornLandAssembly"
    return spawn(unreal.StaticMeshActor, label, at, tags=(role, stable_id))


def attach_piece(root, piece):
    keep = unreal.AttachmentRule.KEEP_WORLD
    assert piece.attach_to_actor(root, "", keep, keep, keep, False), piece.get_actor_label()
    return piece


def light(label, at, color, intensity, radius):
    actor = spawn(unreal.PointLight, label, vec(at))
    component = actor.point_light_component
    component.set_mobility(unreal.ComponentMobility.MOVABLE)
    component.set_light_color(unreal.LinearColor(*color))
    component.set_intensity(intensity)
    component.set_attenuation_radius(radius)
    return actor


def home_threshold_ramp(cube):
    # Preserve the exposed wood and bridge the measured 24.4 cm return step.
    assert cube and (cube.get_bounding_box().max - cube.get_bounding_box().min - vec((100., 100., 100.))).length() < .05
    low_x, high_x, center_y = 247., 310., -282.
    low_z, high_z, width, thickness = -221., -196.75, 100., 4.
    run, rise = high_x - low_x, high_z - low_z
    radians_up = atan2(rise, run)
    pitch = degrees(radians_up)
    scale = (hypot(run, rise) / 100., width / 100., thickness / 100.)
    # Offset the center down from the specified top plane.
    at = vec(((low_x + high_x + thickness * sin(radians_up)) * .5, center_y,
              (low_z + high_z - thickness * cos(radians_up)) * .5))
    pawn = unreal.CollisionChannel.ECC_PAWN
    visibility = unreal.CollisionChannel.ECC_VISIBILITY
    candidates = [actor for actor in ACTORS.get_all_level_actors() if HOME_THRESHOLD in actor.tags]
    assert len(candidates) <= 1, "Duplicate Scarlett home threshold support"
    if candidates:
        actor = candidates[0]
    else:
        actor = mesh_actor(cube, "Scarlett home doorway threshold support", at, unreal.Rotator(pitch=pitch),
                           scale, tags=(HOME_THRESHOLD,))
        component = actor.static_mesh_component
        # Read the reflected response values from the standard engine profiles.
        component.set_collision_profile_name("NoCollision")
        ignore_response = component.get_collision_response_to_channel(visibility)
        component.set_collision_profile_name("BlockAll")
        block_response = component.get_collision_response_to_channel(pawn)
        assert ignore_response.value == 0 and block_response.value == 2
        component.set_collision_enabled(unreal.CollisionEnabled.QUERY_ONLY)
        component.set_collision_response_to_all_channels(ignore_response)
        component.set_collision_response_to_channel(pawn, block_response)
        component.set_editor_property("generate_overlap_events", False)
        actor.set_actor_hidden_in_game(True)

    component = actor.static_mesh_component
    angular = actor.get_actor_rotation()
    assert component.get_editor_property("static_mesh") == cube and actor.get_editor_property("hidden")
    assert (actor.get_actor_location() - at).length() < .05
    assert (actor.get_actor_transform().scale3d - vec(scale)).length() < .001
    assert abs(angular.pitch - pitch) < .01 and abs(angular.yaw) < .01 and abs(angular.roll) < .01
    assert component.get_collision_enabled() == unreal.CollisionEnabled.QUERY_ONLY
    assert component.get_collision_object_type() == unreal.CollisionChannel.ECC_WORLD_STATIC
    assert component.get_collision_response_to_channel(pawn).value == 2
    assert component.get_collision_response_to_channel(visibility).value == 0
    assert not component.get_editor_property("generate_overlap_events")
    unreal.log(f"HOME THRESHOLD {actor.get_name()} top ({low_x}, {low_z}) to ({high_x}, {high_z}) pitch {pitch:.3f}")


def patch_home_threshold():
    # Apply the same generated piece without replacing any existing Home actors.
    assert LEVELS.load_level(f"{LOCATIONS}/LV_ScarlettHome")
    actors = ACTORS.get_all_level_actors()
    for tag, expected in (("ScalebornLocationArrival", (404, -288, -197)), ("ScalebornLocationExit", (389, -334, -197))):
        markers = [actor for actor in actors if unreal.Name(tag) in actor.tags]
        assert len(markers) == 1 and (markers[0].get_actor_location() - vec(expected)).length() < .05, tag
    platform = [actor for actor in actors if actor.get_name() == "StaticMeshActor_368"]
    assert len(platform) == 1 and isinstance(platform[0], unreal.StaticMeshActor), "Expected surveyed Home platform"
    mesh = platform[0].static_mesh_component.get_editor_property("static_mesh")
    assert mesh and mesh.get_path_name() == f"{HOUSE}/Meshes/SM_WoodenPlatform_01.SM_WoodenPlatform_01"
    home_threshold_ramp(unreal.load_asset("/Engine/BasicShapes/Cube"))
    assert LEVELS.save_current_level(), "Scarlett's home threshold fit"


def home():
    assert LEVELS.load_level(f"{HOUSE}/Levels/L_Alchemy_Hut")
    furnishings = []
    for actor in ACTORS.get_all_level_actors():
        if not isinstance(actor, unreal.StaticMeshActor):
            continue
        component = actor.static_mesh_component
        mesh = component.get_editor_property("static_mesh")
        if not mesh or not mesh.get_path_name().startswith(f"{HOUSE}/"):
            continue
        furnishings.append((mesh, actor.get_actor_label(), actor.get_actor_transform(),
                            str(component.get_collision_profile_name()), list(component.get_materials())))
    assert len(furnishings) > 600, "The vendor house layout was incomplete"
    new_level("LV_ScarlettHome")
    for mesh, label, transform, profile, materials in furnishings:
        at = transform.translation
        size = transform.scale3d
        if label == "wall_doors" or label.startswith("curtains_cristals_chain"):
            profile = "NoCollision"
        actor = mesh_actor(mesh, label, at, transform.rotation.rotator(), (size.x, size.y, size.z),
                           collision=profile,
                           tags=("ScalebornHomeFloor",) if label == "parquet" else ())
        for index, material in enumerate(materials):
            if material:
                actor.static_mesh_component.set_material(index, material)
    cube = unreal.load_asset("/Engine/BasicShapes/Cube")
    # Keep the visitable porch and balcony bounded while the house is instanced.
    for label, at, scale in (
            ("House footing", (15, 88, -263), (23.4, 16, .3)),
            ("Front door west jamb", (301, -465, -40), (.2, .8, 3.8)),
            ("Front door east jamb", (301, -214, -40), (.2, .3, 3.8)),
            ("North yard boundary", (1185, 88, 50), (.22, 16, 6)),
            ("South yard boundary", (-1155, 88, 50), (.22, 16, 6)),
            ("East yard boundary", (15, 888, 50), (23.4, .22, 6)),
            ("West yard boundary", (15, -712, 50), (23.4, .22, 6))):
        actor = mesh_actor(cube, label, vec(at), unreal.Rotator(), scale)
        actor.set_actor_hidden_in_game(True)
    home_threshold_ramp(cube)
    marker("House porch arrival", "ScalebornLocationArrival", (404, -288, -197), 180)
    marker("House porch return", "ScalebornLocationExit", (389, -334, -197))
    hearth = spawn(unreal.ScalebornRiderInteractable, "Scarlett's hearth", vec((145, -53, -196)),
                   tags=("ScalebornHomeHearth",))
    hearth.set_editor_property("interaction", unreal.ScalebornInteraction.HEARTH)
    plot_mesh = unreal.load_asset("/Game/Hyper/ResourcePack/Structures/Growing_Plot/SM_Growing_Plot_Small")
    assert plot_mesh, "Install Hyper Farming before building the house"
    for crop_name, x in (("Strawberry", 370), ("Blackberry", 425)):
        crop = spawn(unreal.ScalebornHyperSite, f"{crop_name} porch plot", vec((x, -405, -197)),
                     tags=("ScalebornHomeHyperFarmSite",))
        crop.set_editor_property("site_kind", unreal.ScalebornHyperSiteType.FARMING)
        crop.set_editor_property("crop", unreal.Name(crop_name))
        crop.set_editor_property("placement_offset", vec((0, 0, 12)))
        mesh_actor(plot_mesh, f"{crop_name} planter", vec((x, -405, -197)), unreal.Rotator(),
                   (.35, .35, .35), collision="NoCollision")
    deck = unreal.load_asset(f"{HOUSE}/Meshes/SM_WoodenPlatform_01")
    deck_bounds = deck.get_bounding_box()
    deck_center = (deck_bounds.min + deck_bounds.max) * .5
    deck_scale = vec((2.40, 2.45, 1))
    deck_at = vec((860, -27, -220)) - vec((deck_center.x * deck_scale.x, deck_center.y * deck_scale.y, deck_bounds.max.z))
    mesh_actor(deck, "Home building yard", deck_at, unreal.Rotator(), deck_scale.to_tuple())
    for index, y in enumerate((-290, 180), start=1):
        bay = spawn(unreal.ScalebornHyperSite, f"Building bay {index}", vec((687, y, -220)),
                    tags=("ScalebornHomeHyperBuildSite",))
        bay.set_editor_property("placement_offset", vec((275, 0, 0)))
    light("Workshop yard lantern", (800, -50, 40), (1., .78, .51), 950.0, 810.0)
    light("Porch lantern", (424, -335, 32), (1., .71, .42), 1150.0, 630.0)
    light("Hearth warmth", (204, -49, -63), (1., .50, .22), 1700.0, 600.0)
    light("Workshop daylight", (-255, -118, 13), (.73, .83, 1.), 1600.0, 680.0)
    light("Upper landing lantern", (91, 122, 230), (1., .78, .51), 1200.0, 560.0)
    assert LEVELS.save_current_level(), "Scarlett's home"


def stone(name, label, center, yaw=0, scale=(1, 1, 1), *, top=False, tags=(), collision="BlockAll"):
    mesh = unreal.load_asset(f"{ROMAN}/Meshes/{name}")
    assert mesh, name
    bounds = mesh.get_bounding_box()
    middle = (bounds.min + bounds.max) * .5
    z = bounds.max.z if top else bounds.min.z
    rotation = unreal.Rotator(yaw=yaw)
    angle = radians(yaw)
    x, y = middle.x * scale[0], middle.y * scale[1]
    offset = vec((x * cos(angle) - y * sin(angle), x * sin(angle) + y * cos(angle), z * scale[2]))
    return mesh_actor(mesh, label, vec(center) - offset, rotation, scale, tags=tags, collision=collision)


def temple():
    new_level("LV_RomanVolcanicTemple")
    tile = "SM_Flore"
    wall = "SM_Brick_Wall_3_m"
    arch = "SM_Brick_Wall_3_m_Door"
    for x in range(0, 2500, 500):
        for y in (-500, 0, 500):
            stone(tile, f"Basalt paving {x}, {y}", (x, y, 0), top=True, tags=("ScalebornTempleFloor",))
            stone(tile, f"Vault roof {x}, {y}", (x, y, 444), 180)
    for x in range(-100, 2300, 300):
        for y in (-748, 748):
            stone(wall, f"Outer gallery wall {x}, {y}", (x, y, 0))
    for x in (-249, 2249):
        for y in (-600, -300, 0, 300, 600):
            stone(arch if x < 0 and y == 0 else wall, f"Vault end wall {x}, {y}", (x, y, 0), 90)
    for x in (530, 1680):
        for y in (-600, -300, 0, 300, 600):
            stone(arch if y == 0 else wall, f"Inner arch wall {x}, {y}", (x, y, 0), 90,
                  collision="NoCollision" if y == 0 else "BlockAll")
        # The pack's simple collision fills the doorway. Retain solid jambs around the opening.
        cube = unreal.load_asset("/Engine/BasicShapes/Cube")
        for y in (-128, 128):
            jamb = mesh_actor(cube, f"Arch jamb collision {x}, {y}", vec((x, y, 162)),
                              unreal.Rotator(), (.63, .46, 3.24))
            jamb.set_actor_hidden_in_game(True)
    # The inner gate covers the arch until both encounter guards are defeated.
    stone(wall, "Basalt sanctum seal", (1680, 0, 0), 90, (1.02, 1., .72),
          tags=("ScalebornTempleSeal",))
    lock = spawn(unreal.ScalebornHyperSite, "Sanctum lock", vec((1580, 0, 2)),
                 tags=("ScalebornTempleHyperSite",))
    lock.set_editor_property("site_kind", unreal.ScalebornHyperSiteType.LOCK)
    for x, y in ((720, -480), (720, 480), (1450, -480), (1450, 480), (2030, -340), (2030, 340)):
        stone("SM_Column_7_5m_01", f"Roman column {x}, {y}", (x, y, 0), scale=(1., 1., .60))
    for index, (x, y) in enumerate(((155, -470), (155, 470), (1050, -580), (1050, 580), (2000, 0))):
        tags = ("ScalebornCampfire",) if index == 4 else ()
        stone("SM_Fire_Bowl_1", f"Temple brazier {index + 1}", (x, y, 0), tags=tags)
        light(f"Brazier glow {index + 1}", (x, y, 155), (1., .43, .16), 3250.0, 890.0)
    light("Vault entry light", (0, 0, 220), (.65, .77, 1.), 1450.0, 590.0)
    stone("SM_Stand_For_Bust", "Sanctum votive plinth", (2140, 245, 0))
    stone("SM_Statue_6", "Sanctum votive statue", (2140, 245, 95), 180, (.40, .40, .40))
    marker("Temple vestibule arrival", "ScalebornLocationArrival", (-15, 0, 2))
    marker("Temple vestibule return", "ScalebornLocationExit", (-175, 0, 2), 180)
    for label, point, role in (("Temple shield guard", (875, -230, 94), "Shield"),
                               ("Temple gallery archer", (1360, 300, 94), "Archer")):
        spawn(unreal.ScalebornBeachSentry, label, vec(point), unreal.Rotator(yaw=180),
              (f"ScalebornTemple{role}",))
    assert LEVELS.save_current_level(), "Roman Volcanic Temple"


if __name__ == "__main__":
    status = PROJECT / "Saved" / "setup_fab_locations.txt"
    try:
        selection = os.environ.get("SCALEBORN_FAB_LOCATION", "both")
        assert selection in {"home", "home_threshold", "temple", "both"}, selection
        if selection == "home_threshold":
            patch_home_threshold()
        if selection in {"home", "both"}:
            home()
        if selection in {"temple", "both"}:
            temple()
        status.write_text("PASS\n", encoding="utf-8")
        unreal.log("SCALEBORN FAB LOCATIONS GENERATED")
    except Exception:
        failure = traceback.format_exc()
        status.write_text(failure, encoding="utf-8")
        unreal.log_error(failure)
        raise
