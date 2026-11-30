"""Author the Dwarven Citadel and Elven Winter Watchtower as fixed Scaleborn encounters."""

import math
import os
from pathlib import Path
import runpy

import unreal


PROJECT = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))
COMMON = runpy.run_path(str(PROJECT / "Scripts/setup_fab_locations.py"))
ACTORS, LEVELS = COMMON["ACTORS"], COMMON["LEVELS"]
vec, spawn, marker = COMMON["vec"], COMMON["spawn"], COMMON["marker"]
light, mesh_actor, new_level = COMMON["light"], COMMON["mesh_actor"], COMMON["new_level"]
CUBE = unreal.load_asset("/Engine/BasicShapes/Cube")
DWARVEN = "/Game/DwarvenCitadel"
ELVEN = "/Game/ElvenWatchtower"
TOWER_CENTER = vec((69, 10, 128))
TOWER_VERTICAL_SCALE = 1.55


def tower_scale(point):
    # Keep the prefab's individual risers within Scarlett's maximum walking step.
    return vec((point.x * 2, point.y * 2, point.z * TOWER_VERTICAL_SCALE))


def mesh(pack, asset_name):
    asset = unreal.load_asset(f"{pack}/Meshes/{asset_name}")
    assert asset, f"Missing {pack}/Meshes/{asset_name}"
    return asset


def fit(pack, asset_name, label, at, *, yaw=0, size=(None, None, None), ceiling=False, collision="BlockAll", tags=()):
    asset = mesh(pack, asset_name)
    bounds = asset.get_bounding_box()
    extents = bounds.max - bounds.min
    scale = tuple(v / max(1.0, d) if v is not None else 1.0 for v, d in zip(size, extents.to_tuple()))
    center = (bounds.max + bounds.min) * .5
    angle = math.radians(yaw)
    x, y = center.x * scale[0], center.y * scale[1]
    lift = (bounds.max.z if ceiling else bounds.min.z) * scale[2]
    offset = vec((x * math.cos(angle) - y * math.sin(angle), x * math.sin(angle) + y * math.cos(angle), lift))
    return mesh_actor(asset, label, vec(at) - offset, unreal.Rotator(yaw=yaw), scale, tags=tags, collision=collision)


def box(label, center, dimensions, yaw=0, tags=()):
    actor = mesh_actor(CUBE, label, vec(center), unreal.Rotator(yaw=yaw),
                       tuple(dimension / 100 for dimension in dimensions), tags=tags)
    actor.set_actor_hidden_in_game(True)
    return actor


def guard(label, point, role, facing=180):
    return spawn(unreal.ScalebornBeachSentry, label, vec(point), unreal.Rotator(yaw=facing),
                 ("ScalebornLocationGuard", f"ScalebornLocation{role}"))


def hearth(label, at):
    actor = spawn(unreal.ScalebornRiderInteractable, label, vec(at), tags=("ScalebornOutpostHearth",))
    actor.set_editor_property("interaction", unreal.ScalebornInteraction.HEARTH)


def dwarven_citadel():
    new_level("LV_DwarvenCitadel")
    floor = "SM_ST_FloorTile_01"
    stone = "SM_ST_BrickWall_05"
    arch = "SM_ST_MainGate_Arch_A_01"
    floor_tag = ("ScalebornCitadelFloor",)
    for x in (0, 400, 800, 1200, 3200, 3600, 4000, 4400):
        for y in (-400, 0, 400):
            name = "SM_ST_TreasureRoomFloor_01" if x >= 4000 else floor
            fit(DWARVEN, name, f"Citadel paving {x}, {y}", (x, y, 0), size=(404, 404, None), ceiling=True, collision="NoCollision")
            fit(DWARVEN, floor, f"Stone vault roof {x}, {y}", (x, y, 645), size=(404, 404, None), collision="NoCollision")
        for y in (-600, 600):
            fit(DWARVEN, stone, f"Citadel outer wall {x}, {y}", (x, y, -6), size=(405, None, 660), collision="NoCollision")
    for label, center in (("Gatehouse foundation", (600, 0, -24)), ("Treasury foundation", (3800, 0, -24))):
        box(label, center, (1601, 1200, 48), tags=floor_tag)
    box("Chasm bridge deck collision", (2200, 0, -18), (1601, 414, 36), tags=floor_tag)
    for x in (1800, 2600):
        fit(DWARVEN, "SM_ST_TreasureRoom_BridgePart_07", f"Citadel chasm bridge {x}", (x, 0, -1),
            yaw=90, size=(415, 802, None), ceiling=True, collision="NoCollision")
    for x in range(1540, 3000, 290):
        for y in (-208, 208):
            fit(DWARVEN, "SM_ST_TreasureRoom_Balustrades_01", f"Chasm balustrade {x}, {y}",
                (x, y, 0), size=(295, 56, 104), collision="NoCollision")
    for y in (-218, 218):
        box("Solid bridge balustrade", (2200, y, 57), (1600, 29, 114))
    for y in (-602, 602):
        for x in (600, 3800):
            box("Solid citadel wall", (x, y, 312), (1610, 33, 640))
    for x in (-210, 4610):
        for y in (-400, 0, 400):
            fit(DWARVEN, stone, f"Citadel end wall {x}, {y}", (x, y, -10),
                yaw=90, size=(404, 30, 670), collision="NoCollision")
        box("Solid end wall", (x, 0, 317), (30, 1200, 652))
    for x in (1390, 3005):
        for y in (-411, 411):
            fit(DWARVEN, stone, f"Bridge abutment {x}, {y}", (x, y, -13), yaw=90,
                size=(380, 35, 654), collision="NoCollision")
            box("Solid bridge abutment", (x, y, 310), (35, 380, 646))
    for x in (460, 1350, 3034, 3890):
        fit(DWARVEN, arch, f"Dwarven stone arch {x}", (x, 0, 0), size=(154, 550, 492), collision="NoCollision")
    for x in (350, 1040, 3270, 4240):
        for y in (-476, 476):
            fit(DWARVEN, "SM_ST_MainHallColumn_01_Merged", f"Dwarven hall column {x}, {y}", (x, y, 0),
                size=(145, 145, 652), collision="NoCollision")
    for x in (1750, 2230, 2710):
        for y in (-385, 385):
            fit(DWARVEN, "SM_Rocks_M_01", f"Excavated chasm wall {x}, {y}", (x, y, -935), size=(550, 230, 1540), collision="NoCollision")
        fit(DWARVEN, floor, f"Chasm vault roof {x}", (x, 0, 642), size=(548, 1180, None), collision="NoCollision")
        light(f"Chasm glow {x}", (x, 0, -360), (.10, .54, .76), 8500, 920)
    for x, power in ((120, 2200), (710, 3600), (1140, 2700), (3245, 3800), (3730, 2800), (4200, 4800), (4485, 3000)):
        for y in (-380, 380):
            fit(DWARVEN, "SM_PR_Torch_A", f"Citadel torch {x}, {y}", (x, y, 105), collision="NoCollision")
            light(f"Citadel torch light {x}, {y}", (x, y, 220), (1, .62, .29), power, 820)
    # The trophy shelves flank the opened route to the resupply room.
    for y in (-420, 420):
        fit(DWARVEN, "SM_ST_GuardianDwarf_01", f"Vault guardian statue {y}", (4420, y, 0),
            yaw=180, size=(230, 225, 450), collision="NoCollision")
        fit(DWARVEN, "SM_Chest_low035", f"Citadel treasury chest {y}", (4290, y * .68, 0), yaw=180, collision="NoCollision")
    for y in (-405, 405):
        fit(DWARVEN, stone, f"Treasury gate wing {y}", (3890, y, 0), yaw=90, size=(393, 45, 650), collision="NoCollision")
        box("Solid treasury wing", (3890, y, 310), (46, 392, 620))
    fit(DWARVEN, stone, "Sealed treasury gate", (3890, 0, 0), yaw=90, size=(433, 45, 530),
        tags=("ScalebornEncounterGate",))
    hearth("Citadel treasury hearth", (4410, -32, 2))
    marker("Citadel arrival", "ScalebornLocationArrival", (86, 0, 4))
    marker("Citadel return to Dragon Cave", "ScalebornLocationExit", (-119, 0, 3), 180)
    guard("Gatehouse shield guard", (930, -36, 97), "Shield")
    guard("Bridgehead archer", (3370, 32, 97), "Archer")
    guard("Treasury charger", (3560, -345, 97), "Charger")
    assert LEVELS.save_current_level(), "Dwarven Citadel"


def tower_prefab():
    assert LEVELS.load_level(f"{ELVEN}/Level/Prefabs/L_Watchtower_Set"), "Watchtower assembly could not open"
    pieces = []
    for actor in ACTORS.get_all_level_actors():
        if not isinstance(actor, unreal.StaticMeshActor):
            continue
        component = actor.static_mesh_component
        asset = component.static_mesh
        if not asset:
            continue
        transform = actor.get_actor_transform()
        pieces.append((asset, actor.get_actor_label(), transform, str(component.get_collision_profile_name()),
                       list(component.get_materials())))
    assert sum(asset.get_name() == "SM_Stairs" for asset, *_ in pieces) == 2, "Missing Elven stair flights"
    return pieces


def tower_stair_collision(at, yaw, label):
    # Short, overlapping treads follow the source spiral and leave the center open.
    # The asset's original collision fills part of the approach.
    for i in range(26):
        angle = 95 - i * 7.5 + yaw
        theta = math.radians(angle)
        center = at + vec((292 * math.cos(theta), 292 * math.sin(theta), 11 + i * 20.7 - 9))
        box(f"{label} walkable tread {i + 1}", center.to_tuple(), (216, 60, 18),
            yaw=angle, tags=("ScalebornStairs",))


def tower_landing_mesh():
    # Use the visible landing's actual cutout for the spiral staircase.
    source = f"{ELVEN}/Meshes/SM_Ground2"
    target = "/Game/Scaleborn/World/Locations/SM_ElvenWatchtowerLanding"
    landing = unreal.load_asset(target) if unreal.EditorAssetLibrary.does_asset_exist(target) else (
        unreal.EditorAssetLibrary.duplicate_asset(source, target)
    )
    assert landing, "Could not create the Watchtower landing collision mesh"
    body_setup = landing.get_editor_property("body_setup")
    body_setup.set_editor_property("collision_trace_flag", unreal.CollisionTraceFlag.CTF_USE_COMPLEX_AS_SIMPLE)
    assert unreal.EditorAssetLibrary.save_loaded_asset(landing), "Could not save the Watchtower landing collision mesh"
    return landing


def winter_watchtower():
    pieces = tower_prefab()
    new_level("LV_ElvenWinterWatchtower")
    landing_mesh = tower_landing_mesh()
    for asset, label, transform, collision, materials in pieces:
        name = asset.get_name()
        if label == "Cube_69" and name == "SM_Wall_Ornament":
            # This panel covers the showcase's closed doorway.
            continue
        at = tower_scale(transform.translation - TOWER_CENTER)
        rotation = transform.rotation.rotator()
        if name in ("SM_DoorL_low", "SM_DoorR_low"):
            left = name == "SM_DoorL_low"
            at.y = 108 if left else -108
            rotation.yaw = 84 if left else -84
            collision = "NoCollision"
        elif name not in ("SM_Ground", "SM_Ground2", "SM_Floor2", "SM_Balcony",
                           "SM_Stairs", "SM_Wall", "SM_Wall_Window", "SM_Railing", "SM_Roof"):
            collision = "NoCollision"
        tags = ("ScalebornWatchtowerFloor",) if name in ("SM_Ground", "SM_Ground2", "SM_Balcony") else ()
        if name == "SM_Stairs":
            tower_stair_collision(at, rotation.yaw, label)
            collision = "NoCollision"
        elif name == "SM_Ground2":
            asset = landing_mesh
            collision = "BlockAll"
        elif name == "SM_Balcony":
            collision = "NoCollision"
        actor = mesh_actor(asset, label, at, rotation, tower_scale(transform.scale3d).to_tuple(),
                           tags=tags, collision=collision)
        for index, material in enumerate(materials):
            if material:
                actor.static_mesh_component.set_material(index, material)

    for y in (-172, 172):
        box("Tower entry jamb collision", (-558, y, 231), (66, 131, 462))
    for x in (-1150, -610, -70, 470):
        for y in (-980, 0, 980):
            fit(ELVEN, "SM_Ground", f"Snowy watchtower plateau {x}, {y}", (x, y, -18),
                size=(555, 1000, 55), ceiling=True, collision="NoCollision")
    box("Watchtower approach solid ground", (-320, 0, -53), (2250, 2990, 70), tags=("ScalebornWatchtowerFloor",))
    box("Walkable gateway path", (-936, 0, -20), (790, 245, 40), tags=("ScalebornWatchtowerFloor",))
    fit(ELVEN, "SM_Wall_Gate", "Watchtower courtyard gate", (-960, 0, 0),
        size=(110, 520, 380), collision="NoCollision")
    for x, y in ((-1210, -875), (-1100, 840), (-300, -1115), (-120, 1050), (560, -1035), (650, 1080)):
        fit(ELVEN, "SM_Glaciar_03", f"Glacial ridge {x}, {y}", (x, y, -58), size=(550, 330, 288), collision="NoCollision")
    for x, y in ((-1350, 610), (-1210, -625), (-750, 865), (718, -805), (680, 760)):
        fit(ELVEN, "SM_Spruce_tree", f"Snowy spruce {x}, {y}", (x, y, -21), size=(265, 265, 1140), collision="NoCollision")
    for x, y in ((-1100, 320), (-993, -365), (-845, 539), (-760, -587), (456, 625), (498, -638)):
        fit(ELVEN, "SM_SnowPile_2", f"Watchtower snowdrift {x}, {y}", (x, y, -11),
            size=(255, 250, 60), collision="NoCollision")
    fit(ELVEN, "SM_Mountain", "Glacier basin skyline", (0, 0, -1080), size=(10800, 10800, 2300), collision="NoCollision")
    for y in (-1510, 1510):
        box("Snowbank edge collision", (-315, y, 255), (2290, 65, 570))
    for x in (-1470, 828):
        box("Cliff edge collision", (x, 0, 255), (60, 3075, 570))
    for at in ((-730, -188, 160), (-730, 188, 160), (-240, 225, 220), (-218, -238, 755), (-198, -178, 1275)):
        light(f"Watchtower lantern {at}", at, (1, .72, .42), 2600, 770)
    light("Northern blue fill", (-1020, 0, 530), (.46, .68, 1.0), 4800, 1450)
    light("Balcony hearth light", (-660, -485, 1230), (1.0, .6, .31), 2700, 600)

    first = (473 - TOWER_CENTER.z) * TOWER_VERTICAL_SCALE
    floor = (819 - TOWER_CENTER.z) * TOWER_VERTICAL_SCALE
    box("Watchtower outlook threshold", (-474, -307, floor - 12), (242, 155, 24), yaw=50)
    box("Watchtower balcony floor", (-608, -445, floor - 12), (254, 227, 24), yaw=42)
    for x, y in ((-690, -362), (-527, -530)):
        box("Watchtower balcony side railing", (x, y, floor + 50), (252, 18, 100), yaw=42)
    box("Watchtower balcony outer railing", (-711, -534, floor + 50), (222, 18, 100), yaw=132)
    fit(ELVEN, "SM_Wall", "Watchtower balcony shutter", (-422, -311, floor),
        yaw=33, size=(35, 208, 283), tags=("ScalebornEncounterGate",))
    hearth("Watchtower balcony hearth", (-675, -478, floor + 36))
    marker("Watchtower approach arrival", "ScalebornLocationArrival", (-1090, 0, 3))
    marker("Watchtower return to Medieval Kingdom", "ScalebornLocationExit", (-1257, 0, 3), 180)
    marker("Watchtower first landing", "ScalebornWatchtowerLanding", (-260, 98, first + 2))
    marker("Watchtower roofed outlook", "ScalebornWatchtowerOutlook", (-250, -50, floor + 4))
    guard("Courtyard archer", (-677, -337, 110), "Archer", facing=157)
    guard("Watchtower landing shield guard", (-235, -250, first + 96), "Shield", facing=30)
    guard("Watchtower outlook guard", (-152, 255, floor + 96), "Sentry", facing=-90)
    assert LEVELS.save_current_level(), "Elven Winter Watchtower"


if __name__ == "__main__":
    selected = os.environ.get("SCALEBORN_OUTPOSTS", "both")
    assert selected in ("both", "citadel", "watchtower"), selected
    if selected in ("both", "citadel"):
        dwarven_citadel()
    if selected in ("both", "watchtower"):
        winter_watchtower()
    unreal.log("SCALEBORN OUTPOSTS GENERATED")
