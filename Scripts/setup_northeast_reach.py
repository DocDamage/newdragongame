"""Author Northeast Reach and its two fixed dungeons in Unreal Editor."""
import math
from pathlib import Path
import random
import runpy

import unreal


PROJECT = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))
COMMON = runpy.run_path(str(PROJECT / "Scripts/setup_fab_locations.py"))
TERRAIN = runpy.run_path(str(PROJECT / "Scripts/setup_fab_terrain.py"))
LEVELS, new_level, vec, spawn, marker, mesh_actor = (
    COMMON[name] for name in ("LEVELS", "new_level", "vec", "spawn", "marker", "mesh_actor")
)
smooth, build_terrain_asset = (TERRAIN[name] for name in ("smooth", "build_terrain_asset"))
assembly_root, attach_piece = (COMMON[key] for key in ("assembly_root", "attach_piece"))
ASSETS = unreal.EditorAssetLibrary
CASTLE = "/Game/CastleofEternalMist/Meshes"
CEMETERY = "/Game/FantasyCemetery/Assets"
BONE = "/Game/BoneTemple/Meshes"
CAVE = "/Game/Cave/Asset"
CRYPT = "/Game/AncientCrypt/Meshes"
VIKING = "/Game/Viking_Village"

LANDING = (-17500, -8600)
VILLAGE = (-12500, -5900)
LANDING_MEADOW = (-11200, -2600)
PIER = (-19300, -9000, 600)
BURIAL = (-5330, -1860)
TEMPLE = (-1400, 7480)
KEEP = (10300, 2600)
TOMB = (7700, -7450)
CRYPT_ENTRY = (-4510, -1280)
FORK = (-1900, 760)
LANDMARKS = (
    ("Landing", "Fjord landing", LANDING, 590, 1030),
    ("Village", "Fjord village", VILLAGE, 770, 2400),
    ("Cemetery", "Churchyard", BURIAL, 1040, 2180),
    ("BoneTemple", "Bone Temple", TEMPLE, 1570, 1650),
    ("Keep", "Castle of Eternal Mist", KEEP, 2610, 2650),
    ("Cave", "Hidden Tomb trailhead", TOMB, 1280, 1200),
)
ROAD_ROUTES = (
    ((LANDING, 590), ((-15000, -7350), 660), (VILLAGE, 770), ((-8720, -4410), 900),
     (BURIAL, 1040), (FORK, 1300), ((2380, 1250), 1840), ((7400, 2600), 2610), (KEEP, 2610)),
    ((FORK, 1300), ((-1600, 3970), 1430), (TEMPLE, 1570)),
    (((2380, 1250), 1840), ((5000, -2330), 1660), ((6750, -5400), 1390), (TOMB, 1280)),
    ((BURIAL, 1040), (CRYPT_ENTRY, 1040)),
)
ROAD_LEGS = tuple(leg for route in ROAD_ROUTES for leg in zip(route, route[1:]))
CUBE = unreal.load_asset("/Engine/BasicShapes/Cube")


def road_profile(x, y):
    nearest, elevation = math.inf, 0
    for ((ax, ay), az), ((bx, by), bz) in ROAD_LEGS:
        dx, dy = bx - ax, by - ay
        t = min(1, max(0, ((x - ax) * dx + (y - ay) * dy) / (dx * dx + dy * dy)))
        distance = (x - ax - dx * t) ** 2 + (y - ay - dy * t) ** 2
        if distance < nearest:
            nearest, elevation = distance, az + (bz - az) * t
    return math.sqrt(nearest), elevation


def ground(x, y):
    edge = math.hypot((x + 1300) / 22200, (y + 150) / 15200)
    edge += .065 * math.sin(x / 2560 + y / 1590) + .03 * math.sin(y / 1210)
    rim = 1 - smooth(.76, 1.05, edge)
    highland = 2450 * math.exp(-((x - 11500) / 6920) ** 2 - ((y - 2310) / 7700) ** 2)
    hills = 150 * math.sin(x / 1390) * math.cos(y / 1140) + 100 * math.sin((x - y) / 1760)
    z = -820 + rim * (1830 + highland + hills)
    for _, _, (px, py), elevation, radius in LANDMARKS:
        blend = 1 - smooth(radius, radius + 900, math.hypot(x - px, y - py))
        z += (elevation - z) * blend
    nearest, road_z = road_profile(x, y)
    return z + (road_z - z) * (1 - smooth(510, 1500, nearest))


def mesh(path):
    asset = unreal.load_asset(path)
    if not asset:
        raise RuntimeError(f"Missing Northeast Reach mesh {path}")
    return asset


def fit(asset, label, at, *, size=(None, None, None), yaw=0, pitch=0, top=False, tags=(), collision="BlockAll"):
    if isinstance(asset, str):
        asset = mesh(asset)
    bounds = asset.get_bounding_box()
    span = bounds.max - bounds.min
    scale = tuple(target / max(1, original) if target else 1 for target, original in zip(size, span.to_tuple()))
    center = (bounds.min + bounds.max) * .5
    theta = math.radians(yaw)
    x, y = center.x * scale[0], center.y * scale[1]
    z = (bounds.max.z if top else bounds.min.z) * scale[2]
    tilt = math.radians(pitch)
    x, z = x * math.cos(tilt) - z * math.sin(tilt), x * math.sin(tilt) + z * math.cos(tilt)
    pivot = vec((x * math.cos(theta) - y * math.sin(theta), x * math.sin(theta) + y * math.cos(theta), z))
    return mesh_actor(asset, label, vec(at) - pivot, unreal.Rotator(yaw=yaw, pitch=pitch), scale,
                      tags=tags, collision=collision)


def surface(asset, label, point, *, dz=0, **kwargs):
    return fit(asset, label, (*point, ground(*point) + dz), **kwargs)


def ground_marker(label, tag, point, yaw=0):
    return marker(label, tag, (*point, ground(*point)), yaw)


def box(label, center, dimensions, tags=()):
    actor = mesh_actor(CUBE, label, vec(center), unreal.Rotator(), tuple(v / 100 for v in dimensions), tags=tags)
    actor.set_actor_hidden_in_game(True)
    return actor


def guard(label, point, role, site):
    return spawn(unreal.ScalebornBeachSentry, label, vec(point), unreal.Rotator(yaw=180),
                 ("ScalebornLocationGuard", f"ScalebornLocation{role}", f"ScalebornNortheast{site}Guard"))


def surface_guard(label, point, role, site):
    return guard(label, (*point, ground(*point) + 96), role, site)


def hearth(label, at, tag):
    actor = spawn(unreal.ScalebornRiderInteractable, label, vec(at), tags=(tag,))
    actor.set_editor_property("interaction", unreal.ScalebornInteraction.HEARTH)
    fit(f"{VIKING}/Meshes/Props/Brasero/SM_Brasero_02a", f"{label} brazier", at,
        size=(105, 105, 80), collision="NoCollision")


def dungeon_light(label, at, color, intensity, radius):
    actor = spawn(unreal.PointLight, label, vec(at))
    lamp = actor.point_light_component
    lamp.set_mobility(unreal.ComponentMobility.MOVABLE)
    lamp.set_light_color(unreal.LinearColor(*color))
    lamp.set_intensity(intensity)
    lamp.set_attenuation_radius(radius)
    lamp.set_editor_property("volumetric_scattering_intensity", 0.0)


def sign(text, point, yaw=180):
    actor = spawn(unreal.TextRenderActor, text, vec((*point, ground(*point) + 180)), unreal.Rotator(yaw=yaw))
    actor.text_render.set_text(unreal.Text(text))
    actor.text_render.set_world_size(36)
    actor.text_render.set_horizontal_alignment(unreal.HorizTextAligment.EHTA_CENTER)
    actor.text_render.set_text_render_color(unreal.Color(238, 226, 190, 255))


def build_roads():
    paving = mesh("/Game/CastleTown/Static_Mesh/Cobblestone_Road/SM_Cobbles_4M")
    for (a, az), (b, bz) in ROAD_LEGS:
        dx, dy = b[0] - a[0], b[1] - a[1]
        yaw = math.degrees(math.atan2(dy, dx))
        distance = math.hypot(dx, dy)
        pitch = math.degrees(math.atan2(bz - az, distance))
        count = math.ceil(distance / 480)
        for i in range(count):
            t = (i + .5) / count
            point = (a[0] + dx * t, a[1] + dy * t)
            surface(paving, "Fjord road", point, yaw=yaw, pitch=pitch, dz=-13,
                    size=(500, 410, 22), collision="NoCollision")


def build_cemetery():
    x, y = BURIAL
    for row in range(3):
        for n in range(4):
            surface(f"{CEMETERY}/SM_Tombs{chr(65 + (row + n) % 5)}", "Churchyard grave",
                    (x - 890 + row * 365, y - 1290 - n * 295), yaw=88 + n * 3)
    surface(f"{CEMETERY}/SM_MausoleumWallsA", "Crypt antechamber", (-4120, -510), size=(650, 610, 440))
    surface(f"{CEMETERY}/SM_MausoleumRoofA", "Crypt roof", (-4120, -510), dz=433, size=(710, 660, 190))
    surface(f"{CEMETERY}/SM_ChurchAltar", "Churchyard shrine", (x - 210, y + 1120), yaw=105)
    for side in (-1, 1):
        surface(f"{CEMETERY}/SM_Cross", "Crypt path cross", (CRYPT_ENTRY[0] - 130, CRYPT_ENTRY[1] + side * 245),
                size=(95, 84, 190), collision="NoCollision")
    sign("CryptForge", (CRYPT_ENTRY[0] + 255, CRYPT_ENTRY[1] + 355))
    ground_marker("CryptForge entrance marker", "ScalebornCryptForgeEntrance", CRYPT_ENTRY, 213)
    surface_guard("Cemetery sentry", (x - 770, y + 640), "Shield", "Cemetery")
    place_vigil_monument()


def place_vigil_monument():
    tag = "ScalebornNortheastVigilMonument"
    actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
    if any(tag in [str(entry) for entry in actor.tags] for actor in actors.get_all_level_actors()):
        return
    folder = "/Game/TA_Sample_Statue/Models"
    pieces = (("Pedestal", (0, 0, 0), 0), ("Statue", (0, 5.731, 30.205), 0),
              ("Sword", (-48.544, 41.967, 167.071), -90))
    assets = [unreal.load_asset(f"{folder}/SM_TA_Sample_{part}_01") for part, _, _ in pieces]
    if not all(assets):
        unreal.log_warning("The Fab stone statue pack is required to place the Vigil of Stone in Northeast Reach")
        return
    x, y = -5040, -680
    scale = 1.2
    anchor = unreal.Vector(x, y, ground(x, y) - assets[0].get_bounding_box().min.z * scale)
    yaw = -90
    sine, cosine = math.sin(math.radians(yaw)), math.cos(math.radians(yaw))
    for (part, (dx, dy, dz), facing), asset in zip(pieces, assets):
        at = anchor + unreal.Vector(dx * cosine - dy * sine, dx * sine + dy * cosine, dz) * scale
        mesh_actor(asset, f"Vigil of Stone — {part}", at, unreal.Rotator(yaw=yaw + facing),
                   scale=(scale, scale, scale), collision="BlockAll" if part == "Pedestal" else "NoCollision", tags=(tag,))


def build_bone_temple():
    x, y = TEMPLE
    surface(f"{BONE}/SM_WoodenGate01_Light", "Bone Temple gate", (x - 720, y + 150),
            yaw=90, size=(950, 290, 670), collision="NoCollision")
    surface(f"{BONE}/SM_BonesSkeleton03_Light", "Bone Temple effigy", (x + 440, y + 550),
            yaw=-90, size=(470, 305, 540))
    for side in (-1, 1):
        for j in range(3):
            surface(f"{BONE}/SM_SkullPile01_Item03_Rope", "Bound skull offering", (x - 300 + j * 400, y + side * 560),
                    yaw=side * 25, size=(205, 200, 190))
        surface(f"{BONE}/SM_Fabrics_Tents_Item01_Light", "Temple canopy", (x + 880, y + side * 980),
                yaw=65 * side, size=(630, 620, 380))
    surface_guard("Temple charger", (x + 440, y - 470), "Charger", "Temple")
    surface_guard("Temple archer", (x + 790, y + 260), "Archer", "Temple")
    sign("Bone Temple", (x - 645, y + 460), -90)


def build_keep():
    x, y = KEEP
    wall = f"{CASTLE}/Walls/Base/SM_Wall_400x800"
    tower = f"{CASTLE}/Tower/SM_TowerRound_Window_8m_A"
    arch = f"{CASTLE}/Arch/Window/SM_ArchWall_Window_Bricks_4x6_A"
    for side in (-1, 1):
        for offset in (-840, 0, 840):
            surface(wall, "Eternal Mist curtain wall", (x + offset, y + side * 1240), size=(880, 260, 920))
        for offset in (-1190, 1190):
            surface(tower, "Eternal Mist bastion", (x + offset, y + side * 1240),
                    yaw=90 if side < 0 else -90, size=(610, 580, 1360))
            surface(wall, "Eternal Mist gate wing", (x + offset, y + side * 760),
                    yaw=90, size=(960, 250, 910))
        surface(arch, "Eternal Mist open archway", (x + side * 1190, y),
                yaw=90, size=(650, 230, 670), collision="NoCollision")
    surface_guard("Keep shield guard", (x - 450, y + 470), "Shield", "Keep")
    surface_guard("Keep archer", (x + 770, y - 650), "Archer", "Keep")
    surface_guard("Keep charger", (x + 470, y + 665), "Charger", "Keep")
    sign("Castle of Eternal Mist", (x - 1390, y + 420))


def build_tomb_trailhead():
    x, y = TOMB
    for dx, dy, name in ((-400, -410, "A"), (420, -480, "B"), (455, 390, "C"), (400, 970, "D")):
        surface(f"{CAVE}/Boulder/{name}/SM_Boulder_{name}", "Hidden Tomb trailhead boulder", (x + dx, y + dy),
                size=(545, 585, 560), yaw=dx / 7)
    surface(f"{CAVE}/Arch/A/SM_Arch_A", "Hidden Tomb exterior arch", (x + 85, y - 100),
            size=(490, 220, 530), collision="NoCollision")
    ground_marker("Hidden Tomb entrance marker", "ScalebornHiddenTombEntrance", TOMB, 135)
    sign("Hidden Tomb", (x - 320, y + 460), 120)


def decorate_fjord():
    rng = random.Random(33)
    rocks = [mesh(f"{CAVE}/Boulder/{name}/SM_Boulder_{name}") for name in "ABCD"]
    for i in range(36):
        angle = i * math.tau / 36
        x, y = 19400 * math.cos(angle) - 1000, 12500 * math.sin(angle)
        if x < -14100 and y < -4300:
            continue
        width = rng.randint(650, 1500)
        surface(rng.choice(rocks), "Fjord coastal cliff", (x, y), size=(width, width * .8, width * .68),
                dz=-210, yaw=math.degrees(angle))
    for i, point in enumerate(((-6560, 3510), (-7050, 4730), (1050, 4950), (2970, -5250),
                               (11640, 6870), (13300, -3550))):
        surface(rocks[i % 4], "Fjord headland outcrop", point, size=(775, 960, 510), yaw=i * 38)

    foliage = f"{VIKING}/Meshes/Foliage"
    pines = [mesh(f"{foliage}/SM_TreePine_01{suffix}") for suffix in "abc"]
    undergrowth = [mesh(f"{foliage}/{name}") for name in ("SM_FernPlant_01a", "SM_GrassPatch_01a")]
    for cx, cy, radius in ((-12100, -1950, 2400), (-9100, 4400, 3600), (-5200, -6720, 2600),
                           (1700, -4300, 2600), (4250, 5780, 2700), (10800, -2720, 2300),
                           (12900, 6400, 2150)):
        trees = []
        for _ in range(65):
            angle = rng.uniform(0, math.tau)
            distance = radius * math.sqrt(rng.random())
            x, y = cx + distance * math.cos(angle), cy + distance * math.sin(angle)
            meadow_distance = math.hypot(x - LANDING_MEADOW[0], y - LANDING_MEADOW[1])
            if ground(x, y) < 680 or road_profile(x, y)[0] < 790 or meadow_distance < 1650:
                continue
            if any(math.hypot(x - px, y - py) < min(site_radius, 1950) for _, _, (px, py), _, site_radius in LANDMARKS):
                continue
            if any(math.hypot(x - px, y - py) < 510 for px, py in trees):
                continue
            trees.append((x, y))
            width = rng.randint(365, 655)
            surface(rng.choice(pines), "Fjord pine", (x, y), yaw=rng.uniform(0, 360), dz=-35,
                    size=(width, width, width * 1.95))
            surface(rng.choice(undergrowth), "Fjord undergrowth", (x + 125, y - 140),
                    yaw=rng.uniform(0, 360), collision="NoCollision")
            if len(trees) == 16:
                break


def build_viking_village():
    modular = "ModularBuildings/ModularSet"
    merged = "ModularBuildings/Merged"
    architecture = ("ScalebornNortheastVikingArchitecture",)

    def viking_mesh(path):
        return f"{VIKING}/Meshes/{path}"

    for house, label, point, size, yaw in (
        ("001", "Fjord longhouse", (-12480, -4240), (1660, 960, None), 8),
        ("002", "Netmaker's house", (-14000, -7800), (1050, 720, None), 29),
        ("003", "Harbor storehouse", (-11250, -7350), (1180, 790, None), -12),
    ):
        surface(viking_mesh(f"{merged}/SM_HouseBuilding_{house}/SM_HouseBuilding_{house}_a"),
                label, point, size=size, yaw=yaw, dz=-22, tags=architecture)
    surface(viking_mesh(f"{merged}/SM_WoodTower_001/SM_WoodTower_01a"), "Fjord lookout",
            (-15350, -6240), dz=-34, yaw=155, tags=architecture)

    px, py, pz = PIER
    root = assembly_root("Fjord pier assembly", vec((px + 1800, py, pz)), "Assembly.Northeast.Pier", waterfront=True)
    plank = mesh(viking_mesh(f"{modular}/SM_WoodPlatformFloor_01a"))
    pile = mesh(viking_mesh(f"{modular}/SM_WoodSupportCylinder_01a"))
    for x in range(px, px + 1801, 300):
        attach_piece(root, fit(plank, "Fjord pier decking", (x, py, pz), size=(302, 390, 42), top=True,
                              collision="NoCollision", tags=architecture))
        attach_piece(root, box("Pier deck footing", (x, py, pz - 40), (302, 388, 76), ("ScalebornNortheastPier",)))
        for side in (-1, 1):
            attach_piece(root, fit(pile, "Fjord pier pile", (x, py + side * 166, pz - 24), size=(65, 65, 1510),
                                  top=True, collision="NoCollision", tags=architecture))
    for point, yaw, length in (((-18840, -9580), 7, 1160), ((-20130, -8450), 103, 1040)):
        fit(viking_mesh("Props/VikingBoat/SM_VikingBoat_01a"), "Moored Viking boat", (*point, -72),
            size=(length, None, None), yaw=yaw, tags=architecture)

    hx, hy = VILLAGE
    for path, label, dx, dy, yaw in (
        ("WoodTable/SM_WoodTable_01a", "Provision table", -200, 765, -20),
        ("WoodChairKit/SM_WoodBench_01a", "Provision bench", 390, 755, 24),
        ("WoodBarrel_01a/SM_WoodBarrel_01a", "Harbor supplies", -370, 674, 51),
        ("WoodCrate/SM_WoodCrate_01a", "Harbor supplies", 180, 826, 22),
        ("VikingFlags/SM_VikingFlag_01a", "Village banner", -630, 560, 30),
        ("WoodCart/SM_WoodCart_01a", "Village handcart", 810, -610, -23),
    ):
        surface(viking_mesh(f"Props/{path}"), label, (hx + dx, hy + dy), yaw=yaw, tags=architecture)
    fire = (hx + 160, hy + 560)
    hearth("Fjord resupply hearth", (*fire, ground(*fire) + 6), "ScalebornNortheastHearth")
    sign("Fjord village  |  Churchyard", (hx - 640, hy + 590))


def build_outdoors():
    assert ASSETS.does_asset_exist(f"{VIKING}/Meshes/ModularBuildings/ModularSet/SM_WoodPlatformFloor_01a"), (
        "Install Fab's native Unreal Engine version of Modular Viking Village before authoring Northeast Reach"
    )
    new_level("LV_NortheastReach")
    terrain = build_terrain_asset(f"{COMMON['LOCATIONS']}/SM_NortheastReachTerrain", ground,
                                  "/Game/CastleTown/Materials/Instances/MI_Mountain_Grass", 145, 340)
    mesh_actor(terrain, "Northeast fjord terrain", unreal.Vector(), unreal.Rotator(), tags=("ScalebornNortheastTerrain",))
    build_roads()
    build_viking_village()
    build_cemetery()
    build_bone_temple()
    build_keep()
    build_tomb_trailhead()
    decorate_fjord()
    for key, label, point, _, _ in LANDMARKS:
        ground_marker(label, f"ScalebornNortheast{key}Marker", point)
    assert LEVELS.save_current_level(), "Could not save Northeast Reach"


def author_dungeon(name, floor, walls, arch, gate, props, widths, theme_color, prefix):
    new_level(name)
    def dungeon_mesh(asset, label, at, **options):
        actor = fit(asset, label, at, **options)
        if asset.startswith(CAVE + "/"):
            component = actor.static_mesh_component
            component.set_editor_property("disallow_nanite", True)
            component.set_evaluate_world_position_offset(False)
        return actor

    # Each rectangular chamber has continuous authored floor collision, with stone dressing above.
    cell = 400
    for i, width in enumerate(widths):
        x = i * cell
        tag = (f"ScalebornNortheast{prefix}Floor",)
        box("Walkable chamber foundation", (x, 0, -27), (cell + 2, width, 54), tag)
        tiles = math.ceil(width / 360)
        tile_width = width / tiles
        for column in range(tiles):
            y = (column + .5) * tile_width - width / 2
            dungeon_mesh(floor, "Stone floor", (x, y, 0), size=(400, tile_width, 18), top=True, collision="NoCollision")
        for side in (-1, 1):
            y = side * width / 2
            dungeon_mesh(walls[i % len(walls)], "Chamber side wall", (x, y, -1),
                         size=(400, 75, 500), collision="NoCollision")
            box("Solid chamber boundary", (x, y, 249), (400, 56, 500))
            if i and widths[i - 1] != width:
                low, high = sorted((widths[i - 1] / 2, width / 2))
                dungeon_mesh(walls[i % len(walls)], "Corridor shoulder", (x - 200, side * (low + high) / 2, -1),
                             yaw=90, size=(high - low + 8, 65, 510), collision="NoCollision")
                box("Solid corridor shoulder", (x - 200, side * (low + high) / 2, 249), (55, high - low, 500))
        dungeon_mesh(floor, "Stone ceiling", (x, 0, 505), size=(402, width + 55, 71), collision="NoCollision")
        if i % 2 == 0:
            dungeon_light(f"{prefix} chamber light", (x, -width * .27, 300), theme_color, 1950, 780)
    end = (len(widths) - 1) * cell
    shell = unreal.load_asset("/Game/CastleTown/Materials/Instances/MI_Ground_Rock_A")
    half_width = max(widths) / 2 + 75
    for at, size in (
        ((end / 2, 0, 570), (end + 550, half_width * 2, 50)),
        ((end / 2, 0, -82), (end + 550, half_width * 2, 55)),
        ((end / 2, -half_width, -60), (end + 550, 55, 690)),
        ((end / 2, half_width, -60), (end + 550, 55, 690)),
        ((-250, 0, -60), (65, half_width * 2, 690)),
        ((end + 250, 0, -60), (65, half_width * 2, 690)),
    ):
        liner = fit(CUBE, "Dungeon stone backing", at, size=size, collision="NoCollision")
        liner.static_mesh_component.set_material(0, shell)
    for x, width in ((-200, widths[0]), (end + 200, widths[-1])):
        dungeon_mesh(walls[0], "Dungeon end wall", (x, 0, 0), size=(width + 35, 68, 510), yaw=90,
                     collision="NoCollision")
        box("Solid end wall", (x, 0, 246), (50, width + 25, 510))
    gate_x = end - 580
    for x in (440, 1260, gate_x):
        dungeon_mesh(arch, "Dungeon stone portal", (x, 0, 0), yaw=90, size=(570, 180, 470), collision="NoCollision")
    for side in (-1, 1):
        y = side * 380
        dungeon_mesh(walls[0], "Treasure gate wing", (gate_x, y, 0), yaw=90, size=(405, 62, 500), collision="NoCollision")
        box("Solid treasure gate wing", (gate_x, y, 252), (65, 405, 504))
    dungeon_mesh(gate, "Sealed inner gate", (gate_x, 0, 0), yaw=90, size=(367, 65, 475),
                 tags=("ScalebornEncounterGate", f"ScalebornNortheast{prefix}Gate"))
    for i, prop in enumerate(props):
        dungeon_mesh(prop, "Dungeon offering", (end - 330 + i * 160, (-1) ** i * 297, 0),
                     size=(145, 148, 118), collision="NoCollision")
    marker("Arrival", "ScalebornLocationArrival", (55, 0, 3), 0)
    marker("Return outside", "ScalebornLocationExit", (-112, 0, 3), 180)
    guard(f"{prefix} shield guard", (1030, -90, 96), "Shield", prefix)
    guard(f"{prefix} charger", (1790, 240, 96), "Charger", prefix)
    guard(f"{prefix} archer", (2300, -280, 96), "Archer", prefix)
    hearth("Inner vault hearth", (end - 95, 45, 8), f"ScalebornNortheast{prefix}Hearth")
    dungeon_light("Hearth light", (end - 95, 45, 112), (.85, .45, .21), 420, 520)
    assert LEVELS.save_current_level(), name


def main():
    build_outdoors()
    author_dungeon("LV_NortheastHiddenTomb", f"{CAVE}/Ground/SM_TempleFloor",
                   (f"{CAVE}/AztecMuralWall/A/SM_Wall_A_flat", f"{CAVE}/AztecMuralWall/AztecMural/F/SM_Wall_Aztec_F"),
                   f"{CAVE}/Arch/B/SM_Arch_B", f"{CAVE}/AztecMuralWall/A/SM_Wall_A_flat",
                   (f"{CAVE}/Pillar/A/SM_Pillar_A", f"{CAVE}/Pillar/C/SM_Pillar_C"),
                   (460, 460, 700, 1020, 1020, 1200, 1200, 1200, 950, 950, 950), (.54, .38, .14), "Tomb")
    author_dungeon("LV_NortheastCryptForge", f"{CRYPT}/Modular/SM_Floor_01",
                   (f"{CRYPT}/Modular/SM_Entry_Wall_01", f"{CRYPT}/Modular/SM_Main_Room_Wall_01"),
                   f"{CRYPT}/Modular/SM_Arc", f"{CRYPT}/Modular/SM_Gate_01",
                   (f"{CRYPT}/SM_Tomb_Crypt_Damage_Var_01", f"{CRYPT}/SM_Tomb_Crypt_Damage_Var_02"),
                   (510, 510, 780, 1300, 1300, 1090, 1090, 1200, 950, 950, 950, 950), (.18, .36, .48), "Crypt")
    unreal.log("NORTHEAST_REACH outdoors and both dungeons rebuilt with all six native Unreal packs")


if __name__ == "__main__":
    main()
