"""Render the whole streamed Scaleborn world from straight overhead, tile by tile, in PIE.

The player is moved across the world so AScalebornFabRegions streams every region exactly as it does
in game (doors, hearths and scatter included). Each tile is an orthographic SceneCapture2D. Output:
Saved/WorldMap/tiles/tile_<row>_<col>.png and Saved/WorldMap/capture.json (bounds, tile grid, markers).
Then run Scripts/stitch_world_map.py (system Python) and Scripts/import_world_map.py (editor).

Env:
  SCALEBORN_MAP_TILES   tiles per side (default 8 -> 16384 px at 2048 per tile)
  SCALEBORN_MAP_ONLY    "row,col;row,col" captures only those tiles (for tuning), keeps the survey
  SCALEBORN_MAP_SURVEY  path of an earlier capture.json to reuse its bounds/markers and skip the survey
  SCALEBORN_MAP_DIR     optional output directory
  SCALEBORN_MAP_ATLAS   capture one aligned 3072 px frame per region
"""
import json
import math
import os
from pathlib import Path
from time import monotonic
import traceback

import unreal

project = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))
out_dir = Path(os.getenv("SCALEBORN_MAP_DIR", str(project / "Saved" / "WorldMap")))
tile_dir = out_dir / "tiles"
tile_dir.mkdir(parents=True, exist_ok=True)
level_editor = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
editor = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
actor_tools = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)

ATLAS = os.getenv("SCALEBORN_MAP_ATLAS") == "1"
TILES = 1 if ATLAS else int(os.getenv("SCALEBORN_MAP_TILES", "8"))
TILE_PX = 3072 if ATLAS else 2048
ONLY = [tuple(int(v) for v in pair.split(",")) for pair in os.getenv("SCALEBORN_MAP_ONLY", "").split(";") if pair]
SURVEY = os.getenv("SCALEBORN_MAP_SURVEY")
CAPTURE_TAG = "ScalebornWorldMapCapture"
DEPTH_HEIGHT = 120000.0

# Region placement comes from the runtime. The folders identify which streamed actors belong to each capture.
REGION_FOLDERS = {
    "PirateBeach": ("Pirate Beach", ["/Game/Maps/PirateBeach/", "/Game/Atlantis_Ruins/"]),
    "DragonCave": ("Dragon Cave", ["/Game/DragonCave/"]),
    "VolcanoLand": ("Volcano Land", ["/Game/VolcanoLand/"]),
    "PostApocalypticDesert": ("Ashen Wastes", ["/Game/JustBStudios/PostApo/"]),
    "MedievalKingdom": ("Medieval Kingdom", ["/Game/CastleTown/"]),
    "NativeAmericanVillage": ("Plains Village", ["/Game/NativeAmericanVillage/"]),
    "SoutheastCoast": ("Southeast Coast", ["LV_SoutheastCoast"]),
    "NortheastReach": ("Northeast Reach", ["LV_NortheastReach"]),
}
REGIONS = [(name, label, unreal.ScalebornFabRegions.get_region_center(name).to_tuple()[:2], folders)
           for name, (label, folders) in REGION_FOLDERS.items()]
STREAMED = [name for name, *_ in REGIONS if name != "PirateBeach"]
results = {"tiles": [], "markers": [], "regions": {}, "atlas": ATLAS}


def until(condition, detail, timeout=120):
    deadline = monotonic() + timeout
    while not condition():
        if monotonic() > deadline:
            raise AssertionError(detail() if callable(detail) else detail)
        yield


def wait(seconds):
    deadline = monotonic() + seconds
    while monotonic() < deadline:
        yield


def region_folder(path):
    for name, _, _, folders in REGIONS:
        if any(folder in path for folder in folders):
            return name
    return None


def survey_bounds(world, raw):
    """Record each region's landscape boxes and static mesh footprints (kept in capture.json)."""
    for cls, key in ((unreal.LandscapeProxy, "land"), (unreal.StaticMeshActor, "mesh")):
        for actor in unreal.GameplayStatics.get_all_actors_of_class(world, cls):
            try:
                if actor.get_editor_property("hidden"):
                    continue
                name = region_folder(actor.get_outer().get_path_name())
                if not name:
                    continue
                origin, extent = actor.get_actor_bounds(False)
            except Exception:
                continue
            # Skip skydomes, ocean planes and props too small to shape the layout.
            if extent.x > 250000 or extent.y > 250000 or (key == "mesh" and max(extent.x, extent.y) < 800):
                continue
            entry = raw.setdefault(name, {"land": {}, "mesh": {}})
            entry[key][actor.get_path_name()] = [origin.x, origin.y, extent.x, extent.y]


def percentile(values, q):
    values = sorted(values)
    return values[min(len(values) - 1, max(0, int(q * (len(values) - 1))))]


def bounds_from_raw(entry):
    """Union of the landscapes and the 3rd-97th percentile of the meshes, so backdrop props far out
    in a showcase map don't stretch the region."""
    boxes = []
    # Island terrain meshes (300-400 m) count with their full footprint; bigger meshes are the backdrop
    # mountains the showcase packs ring their maps with, which would stretch the map over empty sea.
    big = [m for m in entry["mesh"].values() if 15000 < max(m[2], m[3]) <= 20000]
    for x, y, ex, ey in list(entry["land"].values()) + big:
        boxes.append([x - ex, y - ey, x + ex, y + ey])
    meshes = list(entry["mesh"].values())
    if meshes:
        xs, ys = [m[0] for m in meshes], [m[1] for m in meshes]
        boxes.append([percentile(xs, .03), percentile(ys, .03), percentile(xs, .97), percentile(ys, .97)])
    if not boxes:
        return None
    return [min(b[0] for b in boxes), min(b[1] for b in boxes), max(b[2] for b in boxes), max(b[3] for b in boxes)]


def add_markers(world):
    for marker in unreal.ScalebornWorldMapLibrary.collect_live_markers(world):
        loc = marker.location
        kind = marker.kind.name
        if any(m["kind"] == kind and math.hypot(m["x"] - loc.x, m["y"] - loc.y) < 3000 for m in results["markers"]):
            continue
        results["markers"].append({"kind": kind, "label": marker.label, "x": loc.x, "y": loc.y, "z": loc.z})


def run():
    assert level_editor.load_level("/Game/Maps/PirateBeach/LV_PirateBeach")
    # PIE copies editor-world actors, so the capture rig is placed before Play.
    rig = actor_tools.spawn_actor_from_class(unreal.SceneCapture2D, unreal.Vector(0, 0, 300000), unreal.Rotator(0, -90, 0))
    rig.tags = [CAPTURE_TAG]
    level_editor.editor_request_begin_play()
    yield from until(editor.get_game_world, "Pirate Beach PIE did not open")
    world = editor.get_game_world()
    pc = unreal.GameplayStatics.get_player_controller(world, 0)
    # The background editor runs at a few fps; give streaming a big per-frame budget.
    for command in ("s.LevelStreamingActorsUpdateTimeLimit 200", "s.PriorityLevelStreamingActorsUpdateExtraTime 200",
                    "s.LevelStreamingComponentsRegistrationGranularity 500", "s.LevelStreamingComponentsUnregistrationGranularity 500",
                    "s.UnregisterComponentsTimeLimit 200", "s.AsyncLoadingTimeLimit 200"):
        unreal.SystemLibrary.execute_console_command(world, command, None)
    if ATLAS:
        for command in ("r.Streaming.PoolSize 1536", "r.Streaming.MipBias 1", "r.Shadow.Virtual.MaxPhysicalPages 1536"):
            unreal.SystemLibrary.execute_console_command(world, command, None)
    yield from until(lambda: pc and pc.get_controlled_pawn(), "Scarlett did not spawn")
    rider = pc.get_controlled_pawn()
    rider.set_editor_property("can_be_damaged", False)
    movement = rider.get_component_by_class(unreal.CharacterMovementComponent)
    regions, = unreal.GameplayStatics.get_all_actors_of_class(world, unreal.ScalebornFabRegions)
    unreal.ScalebornWorldMapLibrary.set_map_widgets_hidden(world, True)
    dragons = unreal.GameplayStatics.get_all_actors_with_tag(world, "ScalebornDragon")
    for dragon in dragons:
        dragon.set_editor_property("can_be_damaged", False)

    def stand(x, y):
        movement.set_movement_mode(unreal.MovementMode.MOVE_NONE)
        movement.stop_movement_immediately()
        rider.set_actor_location(unreal.Vector(x, y, 60000), False, True)

    def settled():
        return all(regions.get_streaming_status(name).startswith("out of range") or regions.is_region_visible(name)
                   for name in STREAMED)

    # 1. Survey: visit every region, measure it, and record the entrances and hearths it places.
    if ATLAS:
        for name, label, (x, y), _ in REGIONS:
            results["regions"][name] = {"label": label, "center": [x, y]}
        for name, label in (("NorthwestIsland", "Northwest Island"), ("SouthwestIsland", "Southwest Island")):
            results["regions"][name] = {"label": label,
                                         "center": list(unreal.ScalebornFabRegions.get_region_center(name).to_tuple()[:2])}
    elif SURVEY:
        previous = json.loads(Path(SURVEY).read_text(encoding="utf-8"))
        results["regions"], results["markers"] = previous["regions"], previous["markers"]
        results["tiles"] = previous.get("tiles", [])
    else:
        bounds = results.setdefault("survey_raw", {})
        for name, label, (x, y), _ in REGIONS:
            stand(x, y)
            yield from wait(1.0)
            if name != "PirateBeach":
                yield from until(lambda: regions.is_region_visible(name),
                                 lambda: f"{name} did not stream: {regions.get_streaming_status(name)}", 1200)
            yield from wait(6.0)
            survey_bounds(world, bounds)
            add_markers(world)
            (out_dir / "capture.json").write_text(json.dumps(results), encoding="utf-8")
            unreal.log(f"WORLD_MAP survey {name} {bounds_from_raw(bounds[name]) if name in bounds else None} markers={len(results['markers'])}")
        for name, label, (x, y), _ in REGIONS:
            box = bounds_from_raw(bounds[name]) if name in bounds else None
            if name == "PirateBeach":
                box = [-50400, -50400, 50400, 50400]  # the beach landscape; its level also holds far-off helpers
            if not box:
                unreal.log_warning(f"WORLD_MAP no bounds for {name}")
                continue
            results["regions"][name] = {"label": label, "min": box[:2], "max": box[2:],
                                        "center": [(box[0] + box[2]) / 2, (box[1] + box[3]) / 2]}

    world_min, world_max = ([point.x, point.y] for point in unreal.ScalebornFabRegions.get_layout_map_bounds())
    side = world_max[0] - world_min[0]
    tile = side / TILES
    capture_info = out_dir / "capture.json"
    if ATLAS and os.getenv("SCALEBORN_MAP_FRESH") != "1" and capture_info.is_file():
        previous = json.loads(capture_info.read_text(encoding="utf-8"))
        if previous.get("atlas") and previous.get("regions") == results["regions"] and previous.get("world_min") == world_min:
            results["markers"] = previous["markers"]
            results["layers"] = previous.get("layers", [])
    results.update(world_min=world_min, world_max=world_max, tiles_per_side=TILES, tile_px=TILE_PX, tile_world=tile)
    (out_dir / "capture.json").write_text(json.dumps(results, indent=2), encoding="utf-8")
    unreal.log(f"WORLD_MAP bounds {world_min} {world_max} side={side / 100000:.2f} km tile={tile / 100:.0f} m")

    # 2. Tiles. Row 0 is the north edge, column 0 the west edge.
    rig = next(a for a in unreal.GameplayStatics.get_all_actors_with_tag(world, CAPTURE_TAG))
    capture = rig.capture_component2d
    target = unreal.RenderingLibrary.create_render_target2d(world, TILE_PX, TILE_PX, unreal.TextureRenderTargetFormat.RTF_RGBA8)
    depth_target = unreal.RenderingLibrary.create_render_target2d(world, TILE_PX, TILE_PX, unreal.TextureRenderTargetFormat.RTF_RGBA32F)
    capture.set_editor_property("texture_target", target)
    capture.set_editor_property("projection_type", unreal.CameraProjectionMode.ORTHOGRAPHIC)
    capture.set_editor_property("ortho_width", tile)
    capture.set_editor_property("capture_source", unreal.SceneCaptureSource.SCS_FINAL_COLOR_LDR)
    capture.set_editor_property("capture_every_frame", False)
    capture.set_editor_property("capture_on_movement", False)
    capture.set_editor_property("always_persist_rendering_state", True)
    hidden = [rider, *rider.get_attached_actors(), *dragons]
    for dragon in dragons:
        hidden += dragon.get_attached_actors()
    capture.set_editor_property("hidden_actors", hidden)
    flags = [unreal.EngineShowFlagsSetting(show_flag_name=flag, enabled=False)
             for flag in ("Fog", "VolumetricFog", "Cloud", "Particles", "MotionBlur", "DepthOfField", "LensFlares", "Bloom",
                         "Vignette", "Grain")]
    capture.set_editor_property("show_flag_settings", flags)
    post = capture.get_editor_property("post_process_settings")
    post.set_editor_property("override_auto_exposure_method", True)
    post.set_editor_property("auto_exposure_method", unreal.AutoExposureMethod.AEM_BASIC)
    post.set_editor_property("override_auto_exposure_min_brightness", True)
    post.set_editor_property("auto_exposure_min_brightness", float(os.getenv("SCALEBORN_MAP_EXPOSURE", "1.0")))
    post.set_editor_property("override_auto_exposure_max_brightness", True)
    post.set_editor_property("auto_exposure_max_brightness", float(os.getenv("SCALEBORN_MAP_EXPOSURE", "1.0")))
    post.set_editor_property("override_auto_exposure_bias", True)
    post.set_editor_property("auto_exposure_bias", float(os.getenv("SCALEBORN_MAP_BIAS", "4.0")))
    # Same exposure on every tile: no adaptation history carried from one tile to the next, no vignette.
    for prop, value in (("override_vignette_intensity", True), ("vignette_intensity", 0.0),
                        ("override_auto_exposure_speed_up", True), ("auto_exposure_speed_up", 100.0),
                        ("override_auto_exposure_speed_down", True), ("auto_exposure_speed_down", 100.0)):
        post.set_editor_property(prop, value)
    capture.set_editor_property("post_process_settings", post)
    # Lumen needs dozens of frames to converge in a capture and drifts between tiles, so the map is lit by
    # sun + sky only, which is identical on every tile from the first frame.
    for prop, value in (("override_dynamic_global_illumination_method", True),
                        ("dynamic_global_illumination_method", unreal.DynamicGlobalIlluminationMethod.NONE),
                        ("override_reflection_method", True), ("reflection_method", unreal.ReflectionMethod.SCREEN_SPACE)):
        post.set_editor_property(prop, value)
    capture.set_editor_property("post_process_settings", post)
    capture.set_editor_property("post_process_blend_weight", 1.0)

    def tile_box(row, col):
        x1 = world_max[0] - row * tile
        y0 = world_min[1] + col * tile
        return x1 - tile, y0, x1, y0 + tile

    def is_big(actor):
        extent = actor.get_actor_bounds(False)[1]
        return max(extent.x, extent.y) > 200000

    SKIP = ("Sky", "Water", "LightBeam", "Fog", "PostProcess", "Volume", "Light", "Camera", "Sequence", "Debugger", "SceneCapture")

    def layer_actors(name):
        """Every map-worthy actor streamed in from this region's packages."""
        chosen = []
        for actor in unreal.GameplayStatics.get_all_actors_of_class(world, unreal.Actor):
            try:
                if actor.actor_has_tag('ScalebornReferenceTerrain'):
                    if actor.actor_has_tag(name) or (name == 'NativeAmericanVillage' and any(
                            actor.actor_has_tag(island) for island in ('NorthwestIsland', 'SouthwestIsland'))):
                        chosen.append(actor)
                    continue
                if region_folder(actor.get_outer().get_path_name()) != name or actor in hidden:
                    continue
                kind = actor.get_class().get_name()
                if any(word in kind for word in SKIP) or is_big(actor):
                    continue
            except Exception:
                continue
            chosen.append(actor)
        return chosen

    def tiles_for(actors):
        """Tiles touched by these actors (backdrop mountains included: they are part of the region)."""
        cells = set()
        for actor in actors:
            origin, extent = actor.get_actor_bounds(False)
            if max(extent.x, extent.y) < 300:
                continue
            r0 = int((world_max[0] - (origin.x + extent.x)) // tile)
            r1 = int((world_max[0] - (origin.x - extent.x)) // tile)
            c0 = int((origin.y - extent.y - world_min[1]) // tile)
            c1 = int((origin.y + extent.y - world_min[1]) // tile)
            for r in range(max(r0, 0), min(r1, TILES - 1) + 1):
                for c in range(max(c0, 0), min(c1, TILES - 1) + 1):
                    cells.add((r, c))
        return sorted(cells)

    def shoot(row, col, file, mask_file=None):
        x0, y0, x1, y1 = tile_box(row, col)
        # 1.2 km up: the automatic ortho clip planes don't reach the ground from much higher.
        rig.set_actor_location(unreal.Vector((x0 + x1) / 2, (y0 + y1) / 2, 120000), False, True)
        capture.set_editor_property("capture_source", unreal.SceneCaptureSource.SCS_FINAL_COLOR_LDR)
        for _ in range(4 if ATLAS else 8):
            capture.capture_scene()
            yield
        unreal.RenderingLibrary.export_render_target(world, target, tile_dir.as_posix(), file)
        if mask_file:
            # Scene depth from DEPTH_HEIGHT up (32-bit float target): the stitcher keeps pixels
            # whose ground is above sea level, which also drops the black background of show-only layers.
            rig.set_actor_location(unreal.Vector((x0 + x1) / 2, (y0 + y1) / 2, DEPTH_HEIGHT), False, True)
            capture.set_editor_property("capture_source", unreal.SceneCaptureSource.SCS_SCENE_DEPTH)
            capture.set_editor_property("texture_target", depth_target)
            for _ in range(2):
                capture.capture_scene()
                yield
            unreal.RenderingLibrary.export_render_target(world, depth_target, tile_dir.as_posix(), mask_file)
            capture.set_editor_property("texture_target", target)
            capture.set_editor_property("capture_source", unreal.SceneCaptureSource.SCS_FINAL_COLOR_LDR)

    def done(file):
        return not ONLY and not os.getenv("SCALEBORN_MAP_FRESH") and (tile_dir / file).exists()

    # Let the capture's exposure settle before the first tile, or it comes out darker than the rest.
    stand(0, 0)
    rig.set_actor_location(unreal.Vector(0, 0, 120000), False, True)
    big = [a for a in unreal.GameplayStatics.get_all_actors_of_class(world, unreal.Actor)
           if "Water" not in a.get_class().get_name() and "Landscape" not in a.get_class().get_name() and is_big(a)]
    capture.set_editor_property("hidden_actors", hidden + big)
    if not ATLAS:
        yield from until(settled, "Streaming did not settle", 1200)
        yield from wait(4.0)
        for _ in range(30):
            capture.capture_scene()
            yield

    # 2a. Base layer: ocean, beach and Atlantis with the player at the beach (no other region loaded).
    #     Row 0 is the north edge, column 0 the west edge.
    legacy = unreal.SceneCapturePrimitiveRenderMode.PRM_LEGACY_SCENE_CAPTURE
    show_only = unreal.SceneCapturePrimitiveRenderMode.PRM_USE_SHOW_ONLY_LIST
    capture.set_editor_property("primitive_render_mode", legacy)
    cells = [] if ATLAS else ONLY or [(r, c) for r in range(TILES) for c in range(TILES)]
    for row, col in cells:
        name = f"base_{row:02d}_{col:02d}.png"
        if not done(name):
            yield from shoot(row, col, name)
            unreal.log(f"WORLD_MAP base {row},{col}")
    add_markers(world)

    # 2b. One cut-out layer per region, loaded on its own exactly as the game streams it. The stitcher
    #     stacks them in this order over the base, then the beach again on top (it is the hub).
    layers = results.setdefault("layers", [])
    # Layers leave the ocean out, so the stitcher keeps only land above sea level (from a depth pass),
    # not each map's sea floor.
    oceans = [a for a in unreal.GameplayStatics.get_all_actors_of_class(world, unreal.Actor)
              if "WaterBodyOcean" in a.get_class().get_name()]
    sea = oceans[0].get_actor_location().z if oceans else 0.0
    results["sea_level"] = sea
    results["depth_height"] = DEPTH_HEIGHT
    unreal.log(f"WORLD_MAP sea level {sea} from {[a.get_name() for a in oceans]}")
    order = ["MedievalKingdom", "NativeAmericanVillage", "PostApocalypticDesert", "VolcanoLand", "DragonCave",
             "SoutheastCoast", "NortheastReach", "PirateBeach"]
    anchors = {name: xy for name, _, xy, _ in REGIONS}
    for index, name in enumerate(order):
        if ATLAS and any(layer["name"] == name for layer in layers):
            files = (tile_dir / f"layer_{index}_{name}_00_00.png", tile_dir / f"depth_{index}_{name}_00_00.hdr")
            if all(file.is_file() and file.stat().st_size > 0 for file in files):
                continue
            layers[:] = [layer for layer in layers if layer["name"] != name]
        x, y = anchors[name]
        # The coast can be captured from seaward without loading the keep in the same sample.
        stand(x, y + 45000 if ATLAS and name == "SoutheastCoast" else y)
        yield from wait(1.0)
        if name != "PirateBeach":
            yield from until(lambda: regions.is_region_visible(name),
                             lambda: f"{name} did not stream: {regions.get_streaming_status(name)}", 1200)
        if not ATLAS:
            yield from until(settled, "Streaming did not settle", 1200)
        yield from wait(5.0)
        add_markers(world)
        actors = layer_actors(name)
        cells = [(0, 0)] if ATLAS and actors else [c for c in tiles_for(actors) if not ONLY or c in ONLY]
        unreal.log(f"WORLD_MAP layer {name}: {len(actors)} actors, {len(cells)} tiles")
        capture.set_editor_property("primitive_render_mode", show_only)
        capture.set_editor_property("show_only_actors", actors)
        for row, col in cells:
            file = f"layer_{index}_{name}_{row:02d}_{col:02d}.png"
            if ATLAS or not done(file):
                yield from shoot(row, col, file, f"depth_{index}_{name}_{row:02d}_{col:02d}.hdr")
        capture.set_editor_property("show_only_actors", [])
        capture.set_editor_property("primitive_render_mode", legacy)
        if not any(layer["name"] == name for layer in layers):
            layers.append({"index": index, "name": name, "tiles": cells})
        if ATLAS:
            assert cells, f"No visible terrain in {name}"
        (out_dir / "capture.json").write_text(json.dumps(results, indent=2), encoding="utf-8")


sequence = run()


def step(_):
    try:
        next(sequence)
        return
    except StopIteration:
        results["passed"] = True
    except Exception:
        results["passed"] = False
        results["error"] = traceback.format_exc()
        unreal.log_error(results["error"])
    (out_dir / "capture.json").write_text(json.dumps(results, indent=2), encoding="utf-8")
    unreal.log("WORLD_MAP done " + json.dumps({"passed": results["passed"], "tiles": len(results["tiles"])}))
    unreal.unregister_slate_post_tick_callback(handle)
    level_editor.editor_request_end_play()
    unreal.SystemLibrary.quit_editor()


unreal.EditorPythonScripting.set_keep_python_script_alive(True)
handle = unreal.register_slate_post_tick_callback(step)
