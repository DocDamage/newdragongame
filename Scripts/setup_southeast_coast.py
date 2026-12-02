"""Build the Southeast Coast level in Unreal Editor with GeometryScripting enabled."""
import math
from pathlib import Path
import random
import runpy

import unreal


PROJECT = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))
COMMON = runpy.run_path(str(PROJECT / "Scripts/setup_fab_locations.py"))
TERRAIN = runpy.run_path(str(PROJECT / "Scripts/setup_fab_terrain.py"))
ACTORS, LEVELS = COMMON["ACTORS"], COMMON["LEVELS"]
vec, spawn, marker, mesh_actor, light = (COMMON[key] for key in ("vec", "spawn", "marker", "mesh_actor", "light"))
assembly_root, attach_piece = (COMMON[key] for key in ("assembly_root", "attach_piece"))
smooth, build_terrain_asset = (TERRAIN[key] for key in ("smooth", "build_terrain_asset"))
ASSETS = unreal.EditorAssetLibrary
LOCATION = COMMON["LOCATIONS"]
TOWN = "/Game/CastleTown"
CASTLE = "/Game/Medieval_Megapack"
VILLAGE = "/Game/Demonic_Village"
MOUNTAIN = "/Game/TheMessenger"
GLADIATOR = "/Game/Gladiator_Arena/Mesh"
BUILDING = f"{TOWN}/Static_Mesh/Village/Building_Kit"
PROPS = f"{TOWN}/Static_Mesh/Props"
CUBE = unreal.load_asset("/Engine/BasicShapes/Cube")
LANDING = (10500, -4700)
PIER = (14380, -5010, 565)
HARBOR = (7750, -3850)
INN_DOOR = (8280, -2990)
INN = (8280, -2530)
INN_ASSEMBLY = "Assembly.Southeast.Inn"
INN_FLOOR = "ScalebornSoutheastInnFloor"
ARENA = (6400, 850)
ARENA_APPROACH = (6400, -1490)
ARENA_ENTRY = (6400, -250)
FORT = (2150, -1820)
SHRINE = (-4410, 550)
SHRINE_OVERLOOK = (-4380, -1130)
HAMLET = (-9050, 1900)
CEMETERY = (-10800, 1450)
ROUTE = (
    (LANDING, 550), (HARBOR, 760), ((5090, -2550), 800), ((3260, -1820), 1030), (FORT, 1030),
    ((1040, -1820), 1030), ((-920, -600), 1550), (SHRINE, 2500), ((-7020, 1480), 2170),
    (HAMLET, 1470), (CEMETERY, 970),
)
ARENA_ROAD = ((HARBOR, 760), ((6850, -2100), 760), (ARENA_APPROACH, 760))
SHRINE_PATH = ((SHRINE, 2500), ((-4400, -330), 2490), (SHRINE_OVERLOOK, 2410))
ROAD_LEGS = tuple(leg for road in (ROUTE, ARENA_ROAD, SHRINE_PATH) for leg in zip(road, road[1:]))
PADS = ((LANDING, 1250, 550), (HARBOR, 1950, 760), (ARENA, 2300, 760),
        (FORT, 1260, 1030), (SHRINE, 800, 2500), (SHRINE_OVERLOOK, 680, 2410),
        (HAMLET, 1220, 1470), (CEMETERY, 730, 970))


def base_height(x, y):
    edge = math.hypot((x + 630) / 15100, y / 10400)
    edge += .043 * math.sin(x / 1070 + y / 1840) + .027 * math.sin(y / 590)
    coast = 1 - smooth(.74, 1.03, edge)
    ridge = 2030 * math.exp(-((x + 4490) / 4770) ** 2 - ((y + 200) / 5900) ** 2)
    hills = 117 * math.sin(x / 1080) * math.cos(y / 900) + 85 * math.sin((x - y) / 1580)
    height = -575 + coast * (1330 + ridge + hills)
    mesh_edge = max(abs(x), abs(y)) / 16000
    shelf = max(smooth(.98, 1.18, edge), smooth(.89, .99, mesh_edge))
    return height - 3200 * shelf * (1 - smooth(-450, -150, height))


def road_profile(x, y):
    nearest, road_z = math.inf, 0
    for ((ax, ay), az), ((bx, by), bz) in ROAD_LEGS:
        dx, dy = bx - ax, by - ay
        t = min(1, max(0, ((x - ax) * dx + (y - ay) * dy) / (dx * dx + dy * dy)))
        distance = (x - (ax + dx * t)) ** 2 + (y - (ay + dy * t)) ** 2
        if distance < nearest:
            nearest, road_z = distance, az + (bz - az) * t
    return math.sqrt(nearest), road_z


def ground(x, y):
    z = base_height(x, y)
    for (px, py), radius, elevation in PADS:
        blend = 1 - smooth(radius, radius + 650, math.hypot(x - px, y - py))
        z += (elevation - z) * blend
    distance, road_z = road_profile(x, y)
    blend = 1 - smooth(430, 1370, distance)
    return z + (road_z - z) * blend


def required(path):
    asset = unreal.load_asset(path)
    if not asset:
        raise RuntimeError(f"Missing Southeast Coast asset {path}")
    return asset


def build_terrain():
    return build_terrain_asset(f"{LOCATION}/SM_SoutheastCoastTerrain", ground,
                               f"{TOWN}/Materials/Instances/MI_Mountain_Grass", 129, 250)


def fit(asset, label, at, dimensions, *, yaw=0, pitch=0, top=False, collision="BlockAll", tags=()):
    if isinstance(asset, str):
        asset = required(asset)
    bounds = asset.get_bounding_box()
    span = bounds.max - bounds.min
    scale = tuple(target / max(1, original) if target else 1 for target, original in zip(dimensions, span.to_tuple()))
    center = (bounds.min + bounds.max) * .5
    x, y = center.x * scale[0], center.y * scale[1]
    z = (bounds.max.z if top else bounds.min.z) * scale[2]
    tilt, bearing = math.radians(pitch), math.radians(yaw)
    x, z = x * math.cos(tilt) - z * math.sin(tilt), x * math.sin(tilt) + z * math.cos(tilt)
    pivot = vec((x * math.cos(bearing) - y * math.sin(bearing), x * math.sin(bearing) + y * math.cos(bearing), z))
    return mesh_actor(asset, label, vec(at) - pivot, unreal.Rotator(yaw=yaw, pitch=pitch), scale,
                      tags=tags, collision=collision)


def place(asset, label, xy, *, yaw=0, scale=(1, 1, 1), dz=0, collision="BlockAll", tags=()):
    if isinstance(asset, str):
        asset = required(asset)
    x, y = xy
    bounds = asset.get_bounding_box()
    center = (bounds.min + bounds.max) * .5
    cx, cy = center.x * scale[0], center.y * scale[1]
    angle = math.radians(yaw)
    offset_x = cx * math.cos(angle) - cy * math.sin(angle)
    offset_y = cx * math.sin(angle) + cy * math.cos(angle)
    return mesh_actor(asset, label, vec((x - offset_x, y - offset_y, ground(x, y) - bounds.min.z * scale[2] + dz)),
                      unreal.Rotator(yaw=yaw),
                      scale, tags=tags, collision=collision)


def level_marker(label, tag, point, yaw=0):
    return marker(label, tag, (*point, ground(*point)), yaw)


def house_pieces(name):
    path = f"{TOWN}/Levels/LevelInstances/{name}"
    assert LEVELS.load_level(path), path
    pieces = [(actor.static_mesh_component.static_mesh, actor.get_actor_transform(), actor.get_actor_rotation(),
               list(actor.static_mesh_component.get_materials()), actor.get_actor_bounds(False))
              for actor in ACTORS.get_all_level_actors() if isinstance(actor, unreal.StaticMeshActor)
              and actor.static_mesh_component.static_mesh]
    if not pieces:
        raise RuntimeError(f"No building pieces in {path}")
    x = sum(bounds[0].x for _, _, _, _, bounds in pieces) / len(pieces)
    y = sum(bounds[0].y for _, _, _, _, bounds in pieces) / len(pieces)
    z = min(bounds[0].z - bounds[1].z for _, _, _, _, bounds in pieces)
    return pieces, unreal.Vector(x, y, z)


def town_house(label, kit, xy, yaw):
    pieces, pivot = kit
    rotation = unreal.Rotator(yaw=yaw)
    at = vec((*xy, ground(*xy) - 12))
    root = assembly_root(f"{label} assembly", at, f"Assembly.Southeast.House.{xy[0]}.{xy[1]}")
    sine, cosine = math.sin(math.radians(yaw)), math.cos(math.radians(yaw))
    for index, (asset, transform, original, materials, _) in enumerate(pieces):
        offset = transform.translation - pivot
        point = at + unreal.Vector(offset.x * cosine - offset.y * sine, offset.x * sine + offset.y * cosine, offset.z)
        angle = unreal.MathLibrary.compose_rotators(original, rotation)
        actor = mesh_actor(asset, f"{label} {index + 1}", point, angle, transform.scale3d.to_tuple())
        attach_piece(root, actor)
        for slot, material in enumerate(materials):
            actor.static_mesh_component.set_material(slot, material)


def packed_village_building(name, label, point, yaw):
    actor_class = ASSETS.load_blueprint_class(f"{VILLAGE}/Blueprints/{name}")
    if not actor_class:
        raise RuntimeError(f"Missing packed village building {name}")
    location = vec((*point, ground(*point)))
    actor = spawn(actor_class, label, location, unreal.Rotator(yaw=yaw))
    center, extent = actor.get_actor_bounds(False)
    offset = location - unreal.Vector(center.x, center.y, center.z - extent.z)
    actor.set_actor_location(location + offset, False, True)


def guard(label, point, group, role):
    return spawn(unreal.ScalebornBeachSentry, label, vec((*point, ground(*point) + 96)), unreal.Rotator(yaw=0),
                 ("ScalebornSoutheastGuard", f"ScalebornSoutheast{group}", f"ScalebornLocation{role}"))


def hearth(label, point, tag):
    at = (*point, ground(*point) + 5)
    camp = spawn(unreal.ScalebornRiderInteractable, label, vec(at), tags=(tag,))
    camp.set_editor_property("interaction", unreal.ScalebornInteraction.HEARTH)
    firepit = fit(f"{PROPS}/SM_FirePit_01", f"{label} firepit", at, (100, 100, 42), collision="NoCollision")
    firelight = light(f"{label} firelight", (*point, at[2] + 52), (.93, .52, .21), 430, 580)
    return camp, firepit, firelight


def sign(text, point, yaw):
    actor = spawn(unreal.TextRenderActor, text, vec((*point, ground(*point) + 185)), unreal.Rotator(yaw=yaw))
    component = actor.text_render
    component.set_text(unreal.Text(text))
    component.set_world_size(34)
    component.set_horizontal_alignment(unreal.HorizTextAligment.EHTA_CENTER)
    component.set_text_render_color(unreal.Color(237, 222, 179, 255))
    return actor


def build_road():
    # Short pieces follow the terrain grade so the inland climb stays walkable.
    cobbles = f"{TOWN}/Static_Mesh/Cobblestone_Road/SM_Cobbles_4M"
    for (start, low), (end, high) in ROAD_LEGS:
        x, y = end[0] - start[0], end[1] - start[1]
        length = math.hypot(x, y)
        yaw = math.degrees(math.atan2(y, x))
        pitch = math.degrees(math.atan2(high - low, length))
        count = math.ceil(length / 370)
        for i in range(count):
            t = (i + .5) / count
            point = (start[0] + x * t, start[1] + y * t)
            fit(cobbles, "Southeast road paving", (*point, ground(*point) - 10), (395, 390, 22),
                yaw=yaw, pitch=pitch, collision="NoCollision")


def build_harbor(houses):
    for label, kit, point, yaw in (
        ("Shipwright", houses[1], (9010, -5600), 0),
        ("Harbor storehouse", houses[1], (6820, -4680), 90),
        ("Harbor watch house", houses[0], (9770, -3090), 180),
    ):
        town_house(label, kit, point, yaw)
    for point, yaw in (((8220, -1730), 20), ((8750, -1900), 190), ((7670, -4480), 120)):
        place(f"{TOWN}/Static_Mesh/Props/Market/SM_Market_Stand_01", "Harbor market stall", point, yaw=yaw)
    build_inn()
    build_pier()
    sign("Harbor  |  Inland Road", (9300, -4790), -25)
    sign("Harbor  |  Arena Grounds", (6910, -2450), -24)


def foundation(label, at, dimensions, tags=()):
    actor = fit(CUBE, label, at, dimensions, top=True, tags=tags)
    actor.set_actor_hidden_in_game(True)
    return actor


def build_pier():
    px, py, pz = PIER
    root = assembly_root("Harbor pier assembly", vec((px - 3500, py, pz)), "Assembly.Southeast.Pier", waterfront=True)
    deck = required(f"{BUILDING}/WoodenFloor/SM_WoodFloor_A_01")
    pile = required(f"{TOWN}/Static_Mesh/DockWalls/SM_DockBeam_01")
    for x in range(px - 3500, px + 1, 350):
        attach_piece(root, fit(deck, "Harbor pier decking", (x, py, pz), (351, 480, 25), top=True, collision="NoCollision"))
        attach_piece(root, foundation("Pier support", (x, py, pz - 1), (352, 475, 58), ("ScalebornSoutheastPier",)))
        for side in (-1, 1):
            attach_piece(root, fit(pile, "Harbor pier piling", (x, py + side * 210, pz - 8), (62, 66, 3180),
                                  top=True, collision="NoCollision"))
    for point, yaw in (((13240, -5770), 7), ((14420, -4610), -48)):
        fit("/Game/PIrateIsland/StaticMeshes/Props/JollyBoat/SM_JollyBoat_01", "Moored harbor boat",
            (*point, -63), (620, 265, 195), yaw=yaw)
    for x in (11100, 12440, 13720):
        attach_piece(root, fit(f"{PROPS}/SM_Barrel_01", "Pier cargo", (x, py - 196, pz),
                              (65, 65, 84), collision="NoCollision"))


def build_inn():
    x, y = INN
    z = ground(x, y)
    root = assembly_root("Harbor Inn assembly", vec((x, y, z)), INN_ASSEMBLY)
    wall = f"{BUILDING}/Walls/SM_Wall_01"
    window = f"{BUILDING}/Walls/SM_Wall_Window_01"
    floor = f"{BUILDING}/WoodenFloor/SM_WoodFloor_A_01"
    pieces = []
    for dx in (-288, 288):
        for dy in (-220, 220):
            pieces.append(fit(floor, "Inn plank floor", (x + dx, y + dy, z + 9), (577, 441, 21),
                              top=True, collision="NoCollision"))
    pieces.append(foundation("Inn floor support", (x, y, z + 8), (1153, 882, 44), (INN_FLOOR,)))
    for dx in (-568, 568):
        pieces.append(fit(wall, "Inn side wall", (x + dx, y, z), (917, 48, 320), yaw=90))
    for dx in (-382, 382):
        pieces.append(fit(window, "Inn front wall", (x + dx, INN_DOOR[1], z), (387, 47, 320)))
    pieces.append(fit(window, "Inn rear wall", (x, y + 454, z), (1150, 47, 320)))
    pieces.append(fit(f"{BUILDING}/Roofs/B/SM_Roof_B_01", "Inn tiled roof", (x, y, z + 306), (1240, 1010, 220),
                      collision="NoCollision"))
    beam = f"{BUILDING}/Beams/SM_Beam_A_02"
    pieces.append(fit(beam, "Inn door header", (x, INN_DOOR[1], z + 244), (380, 63, 62), collision="NoCollision"))
    for dx in (-190, 190):
        pieces.append(fit(beam, "Inn door post", (x + dx, INN_DOOR[1], z), (37, 62, 258), collision="NoCollision"))
    for path, label, dx, dy, yaw in (("Furniture/SM_Table_Rectangle", "Inn table", -284, 108, 0),
                                      ("Furniture/SM_Bench_01", "Inn bench", -420, -86, 90),
                                      ("SM_Barrel_01", "Inn provisions", 407, -228, 13)):
        pieces.append(place(f"{PROPS}/{path}", label, (x + dx, y + dy), yaw=yaw, dz=7))
    pieces.extend(hearth("Sailors' hearth", (x + 150, y + 238), "ScalebornSoutheastHearth"))
    pieces.append(sign("Harbor Inn", (x - 390, INN_DOOR[1] - 52), -90))
    pieces.append(level_marker("Inn entrance", "ScalebornSoutheastInnDoorMarker", INN_DOOR, 90))
    pieces.append(level_marker("Inn common room", "ScalebornSoutheastInnMarker", INN))
    for actor in pieces:
        attach_piece(root, actor)


def build_arena():
    x, y = ARENA
    z = ground(x, y)
    # The arena kit's curved walls share an origin at the center of the ring.
    # Rotating their native 20-degree sectors keeps the seams and entrance aligned.
    walls = [required(f"{GLADIATOR}/SM_OutWall_M_A{letter}") for letter in "BCDE"]
    inner = [required(f"{GLADIATOR}/SM_InWall_M_A{letter}") for letter in "BCDE"]
    for sector in range(18):
        if sector == 9:
            continue
        yaw = unreal.Rotator(yaw=sector * 20)
        mesh_actor(walls[sector % len(walls)], f"Arena outer wall {sector}", vec((x, y, z - 2)), yaw, (.30, .30, .55))
        mesh_actor(inner[sector % len(inner)], f"Arena inner wall {sector}", vec((x, y, z - 2)), yaw, (.30, .30, .49))
    mesh_actor(required(f"{GLADIATOR}/SM_MainEntrance"), "Arena walk-in entrance", vec((x, y - 1420, z - 3)),
               unreal.Rotator(yaw=180), (.37, .37, .55), tags=("ScalebornSoutheastArenaArchitecture",),
               collision="NoCollision")
    place(f"{GLADIATOR}/SM_Plane_Sand", "Arena sand floor", ARENA, scale=(.56, .56, .09), dz=-3,
          collision="NoCollision")
    for side in (-1, 1):
        place(f"{GLADIATOR}/SM_Statue_O", "Arena entrance statue", (x + side * 565, y - 1930),
              yaw=180, scale=(.75, .75, .75))
        place(f"{GLADIATOR}/SM_Torch_Holder", "Arena gate torch", (x + side * 310, y - 1660),
              yaw=180, dz=138, collision="NoCollision")
    sign("Gladiator Arena", (x + 460, y - 2035), -90)
    for side in (-1, 1):
        fit(f"{GLADIATOR}/SM_BigFlag_{'A' if side < 0 else 'B'}", "Arena colors", (x + side * 850, y - 1160, z + 365),
            (215, 50, 302), yaw=180, collision="NoCollision")
        place(f"{GLADIATOR}/SM_Bench", "Ringside bench", (x + side * 980, y - 180), yaw=90, scale=(.75, .75, .75))
    opening = [guard(label, point, "Arena", role) for label, point, role in (
        ("Arena shield guard", (x - 420, y + 240), "Shield"),
        ("Arena charger", (x + 390, y + 450), "Charger"),
        ("Arena archer", (x + 40, y + 1030), "Archer"),
    )]
    trial = spawn(unreal.ScalebornArenaTrial, "Arena trial", vec((x, y, z)))
    trial.set_editor_property("opening_guards", opening)
    posts = [level_marker(f"Arena second round {role}", f"ScalebornLocation{role}", (x + dx, y + 710), -90)
             for role, dx in (("Shield", -650), ("Charger", 652))]
    trial.set_editor_property("reinforcement_posts", posts)
    prize = (x, y + 950)
    trial.set_editor_property("reward_post", level_marker("Arena prize brazier", "ScalebornSoutheastArenaRewardPost", prize))
    fit(f"{PROPS}/SM_FirePit_01", "Arena winner's brazier", (*prize, z), (110, 110, 48), collision="NoCollision")
    level_marker("Arena outer approach", "ScalebornSoutheastArenaApproachMarker", ARENA_APPROACH)
    level_marker("Arena inside entrance", "ScalebornSoutheastArenaEntryMarker", ARENA_ENTRY)


def build_fort():
    wall = f"{CASTLE}/Meshes/Walls/SM_Wall_9M"
    tower = f"{CASTLE}/Meshes/Towers/SM_Tower_Bottom_01"
    arch = f"{CASTLE}/Meshes/Towers/SM_Gate_SM_Arch_Tall"
    for a in (-790, 790):
        for b in (-720, 720):
            place(tower, "Fortress corner tower", (FORT[0] + a, FORT[1] + b))
        for dx in (-405, 405):
            place(wall, "Fortress curtain wall", (FORT[0] + dx, FORT[1] + a))
    for dx in (-755, 755):
        for dy in (-535, 535):
            place(wall, "Fortress gate wing", (FORT[0] + dx, FORT[1] + dy),
                  yaw=90, scale=(.63, 1, 1))
        place(arch, "Fortress open arch", (FORT[0] + dx, FORT[1]), yaw=90, collision="NoCollision")
    guard("Fortress shield guard", (2490, -2200), "Fortress", "Shield")
    guard("Fortress archer", (1720, -2180), "Fortress", "Archer")


def build_shrine():
    statue = (-4560, 1280)
    fit(f"{MOUNTAIN}/Meshes/HeroProps/SM_AngelStatue_02", "Messenger shrine statue",
        (*statue, ground(*statue)), (355, 325, 580), yaw=-85)
    for index, point in enumerate(((-5490, 1670), (-5080, 1900), (-4570, 1900), (-3990, 1530)), 1):
        fit(f"{MOUNTAIN}/Meshes/Ruins/SM_Ruin_{index:02}", "Ancient shrine ruin",
            (*point, ground(*point)), (490, 410, 455), yaw=index * 80)
    for i, point in enumerate(((-3920, -540), (-5120, -240), (-5420, 1670), (-3430, 1430),
                               (-6390, 640), (-5970, 2270), (-1670, 430), (-7490, 2650))):
        place(f"{MOUNTAIN}/Meshes/Trees/SM_MountainTree_{1 + i % 4:02}", "Ancient Mountain tree", point, yaw=i * 53)
    crags = (((-5610, 2770), 1.75), ((-4730, 2780), 1.9), ((-8270, -2380), .72),
             ((-6370, -3320), .85), ((-1800, -2600), .84))
    for i, (point, size) in enumerate(crags):
        place(f"{MOUNTAIN}/Meshes/Rocks/SM_Rock_{1 + i:02}", "Ancient Mountain outcrop", point, yaw=i * 82,
              scale=(size, size, size))
    sign("Messenger Shrine  |  Village Pass", (-4150, 390), -12)
    place(f"{PROPS}/Furniture/SM_Bench_01", "Shrine overlook bench", (-4760, -1270), yaw=175)
    hearth("Messenger's rest", (-4400, -330), "ScalebornSoutheastShrineHearth")
    level_marker("Shrine overlook", "ScalebornSoutheastOverlookMarker", SHRINE_OVERLOOK)
    sign("Overlook  |  Shrine", (-4075, -480), 90)


def build_hamlet():
    packed_village_building("BPP_PLA_House02_Dressed", "Cursed house above the pass", (-8650, 3850), -90)
    packed_village_building("BPP_PLA_House03", "Cursed village house", (-9280, 240), 95)
    packed_village_building("BPP_PLA_Church", "Cemetery chapel", (-11370, 2920), 90)
    for i in range(10):
        point = (-10150 - (i // 5) * 270 - (i % 5) * 92, 1950 + (i % 5) * 146)
        name = f"SM_Cemetery{1 + i:02}"
        place(f"{VILLAGE}/Meshes/Cemetery/{name}", f"Cemetery monument {i + 1}", point, yaw=90 + i * 7)
    for i in range(5):
        place(f"{VILLAGE}/Meshes/ModularKit/Fence/SM_WattleFence", "Cemetery boundary", (-11180, 2550 - i * 305),
              yaw=90, scale=(.62, .62, .62))
    guard("Cursed village charger", (-9200, 2340), "Village", "Charger")
    guard("Cursed village archer", (-8910, 2770), "Village", "Archer")
    guard("Cemetery guardian", (-10580, 910), "Cemetery", "Shield")


def dress_coast():
    rng = random.Random(28)
    rocks = [required(f"{TOWN}/Static_Mesh/Rock_Kit/SM_RockCliff_{i:02}") for i in range(1, 5)]
    for i in range(47):
        angle = i / 47 * math.tau
        point = (13250 * math.cos(angle) - 630, 9000 * math.sin(angle))
        if point[0] > 7200 and point[1] < -2400:
            continue
        scale = rng.uniform(.86, 2.1)
        place(rng.choice(rocks), "Coastal rock outcrop", point, yaw=math.degrees(angle),
              scale=(scale, scale, scale), dz=-420)
    for point in ((-1850, -2450), (-3320, -2110), (-5660, -1830), (-4620, 2760), (-6950, -770)):
        place(rng.choice(rocks), "Highland cliff", point, yaw=rng.randrange(360), scale=(1.88, 1.5, 1.4), dz=-245)
    trees = [required(f"{MOUNTAIN}/Meshes/Trees/SM_MountainTree_{i:02}") for i in range(1, 5)]
    leafy = [required(f"{MOUNTAIN}/Meshes/Trees/SM_LeafTree_{i:02}") for i in range(1, 3)]
    for cx, cy, radius in ((-10600, -2280, 2050), (-7950, -3540, 2020), (-5520, 3950, 2600),
                           (-2370, 2080, 2550), (800, 3250, 2200), (3550, -4700, 2050), (6500, 3820, 2100)):
        placed = []
        for _ in range(60):
            angle = rng.uniform(0, math.tau)
            distance = radius * math.sqrt(rng.random())
            x, y = cx + distance * math.cos(angle), cy + distance * math.sin(angle)
            z = ground(x, y)
            if z < 570 or road_profile(x, y)[0] < 820:
                continue
            if any(math.hypot(x - px, y - py) < min(site_radius + 300, 2520) for (px, py), site_radius, _ in PADS):
                continue
            if any(math.hypot(x - px, y - py) < 560 for px, py in placed):
                continue
            placed.append((x, y))
            width = rng.randint(380, 630)
            tree = rng.choice(leafy if cx > -3000 else trees)
            fit(tree, "Highland grove", (x, y, z - 36), (width, width, width * 1.95), yaw=rng.randrange(360))
            if len(placed) == 14:
                break


def main():
    houses = (house_pieces("LI_Building_02_Fix"), house_pieces("LI_Building_04a_Fix"))
    COMMON["new_level"]("LV_SoutheastCoast")
    mesh_actor(build_terrain(), "Southeast island terrain", unreal.Vector(), unreal.Rotator(),
               tags=("ScalebornSoutheastTerrain",))
    build_road()
    build_harbor(houses)
    build_arena()
    build_fort()
    build_shrine()
    build_hamlet()
    dress_coast()
    for label, key, point in (("Harbor landing", "Landing", LANDING), ("Harbor plaza", "Harbor", HARBOR),
                              ("Arena grounds", "Arena", ARENA), ("Roadside fortress", "Fortress", FORT),
                              ("Shrine ridge", "Shrine", SHRINE), ("Demonic Village", "Village", HAMLET),
                              ("Demonic cemetery", "Cemetery", CEMETERY)):
        level_marker(label, f"ScalebornSoutheast{key}Marker", point)
    assert LEVELS.save_current_level(), "Could not save LV_SoutheastCoast"
    unreal.log("SOUTHEAST_COAST terrain, harbor, arena, fortress, shrine, and village saved")


if __name__ == "__main__":
    main()
