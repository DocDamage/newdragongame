"""Try clearer ocean settings on LV_PirateBeach so the fish schools show from above the water.

Makes /Game/Scaleborn/Water/MI_SB_Ocean_Clear (child of the pack's M_Water, which stays untouched), puts it on
WaterBodyOcean for this session only (nothing is saved), starts PIE so the schools spawn, then for each variant sets
Water Albedo / Absorption and films the BayCenter school from above plus a wide view of the bay.
Frames: Saved/Review/fish/water/<variant>_<view>.png
Env SCALEBORN_WATERTUNE (json, optional): {"variants": [[name, [abs_r, abs_g, abs_b scale], scattering_a, fish_shadows, fish_metal, {ocean scalar: value}], ...]}
The Water_Material's single-layer-water absorption is Absorption.a / Absorption.rgb / 2 (per cm), so scaling the
RGB "distances" up makes the water clearer; scattering is Scattering.rgb * Scattering.a / 1000.
"""
import unreal, json, math, os
cfg = json.loads(os.environ.get("SCALEBORN_WATERTUNE", "{}"))
# each: name, absorption scale (r, g, b), scattering a, fish shadows, fish metal scale, ocean scalar overrides
VARIANTS = cfg.get("variants", [
    ["i", [8, 30, 30], 0.1, True, 0.45, {}],
    ["k", [8, 30, 30], 0.1, True, 0.45, {"Refraction": 1.04}],
    ["l", [8, 30, 30], 0.1, True, 0.45, {"Refraction": 1.04, "Default Near Normal Strength": 0.1, "Default Distant Normal Strength": 0.15}],
    ["m", [8, 30, 30], 0.1, True, 0.3, {"Refraction": 1.0, "Default Near Normal Strength": 0.1, "Default Distant Normal Strength": 0.15}]])
OUT = r"F:/dev/Scaleborn - Dragon Rider Game/ScalebornUnreal/Saved/Review/fish/water"
os.makedirs(OUT, exist_ok=True)
for f in os.listdir(OUT):
    os.remove(os.path.join(OUT, f))
MI = "/Game/Scaleborn/Water/MI_SB_Ocean_Clear"
eal = unreal.EditorAssetLibrary
MEL = unreal.MaterialEditingLibrary
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
ues = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
les.load_level("/Game/Maps/PirateBeach/LV_PirateBeach")
pack = unreal.load_asset("/Game/PIrateIsland/Materials/M_Water")
if eal.does_asset_exist(MI):
    mi = unreal.load_asset(MI)
else:
    mi = unreal.AssetToolsHelpers.get_asset_tools().create_asset("MI_SB_Ocean_Clear", "/Game/Scaleborn/Water",
            unreal.MaterialInstanceConstant, unreal.MaterialInstanceConstantFactoryNew())
    MEL.set_material_instance_parent(mi, pack)
base_abs = MEL.get_material_instance_vector_parameter_value(pack, "Absorption")
base_scat = MEL.get_material_instance_vector_parameter_value(pack, "Scattering")
ocean = [a for a in eas.get_all_level_actors() if a.get_class().get_name() == "WaterBodyOcean"][0]
ocean.get_component_by_class(unreal.WaterBodyComponent).set_editor_property("water_material", mi)
cam_ed = eas.spawn_actor_from_class(unreal.SceneCapture2D, unreal.Vector(0, 0, -30000))
cam_ed.tags = ["ReviewCam"]
les.editor_request_begin_play()
log = {"base_absorption": [base_abs.r, base_abs.g, base_abs.b, base_abs.a], "base_scattering": [base_scat.r, base_scat.g, base_scat.b, base_scat.a], "errors": []}
G = {}

def setv(sc, scat_a):
    MEL.set_material_instance_vector_parameter_value(mi, "Scattering", unreal.LinearColor(base_scat.r, base_scat.g, base_scat.b, scat_a))
    MEL.set_material_instance_vector_parameter_value(mi, "Absorption", unreal.LinearColor(base_abs.r * sc[0], base_abs.g * sc[1], base_abs.b * sc[2], base_abs.a))
    MEL.update_material_instance(mi)

def look(loc, tgt):
    G["cam"].set_actor_location_and_rotation(loc, unreal.MathLibrary.find_look_at_rotation(loc, tgt), False, False)

def script():
    for _ in range(3000):
        w = ues.get_game_world()
        if w and unreal.GameplayStatics.get_all_actors_of_class(w, unreal.ScalebornFishSchool):
            break
        yield
    G["world"] = w
    schools = {s.get_actor_label(): s for s in unreal.GameplayStatics.get_all_actors_of_class(w, unreal.ScalebornFishSchool)}
    main = schools["FishSchool_BayCenter"]
    G["cam"] = unreal.GameplayStatics.get_all_actors_with_tag(w, "ReviewCam")[0]
    cap = G["cam"].capture_component2d
    rt = unreal.RenderingLibrary.create_render_target2d(w, 1280, 720, unreal.TextureRenderTargetFormat.RTF_RGBA8_SRGB)
    cap.set_editor_property("texture_target", rt)
    cap.set_editor_property("capture_source", unreal.SceneCaptureSource.SCS_FINAL_COLOR_LDR)
    cap.set_editor_property("capture_every_frame", False)
    cap.set_editor_property("fov_angle", 55.0)
    # freeze the fish so every variant films the same school pose
    for _ in range(90):
        yield
    unreal.GameplayStatics.set_global_time_dilation(w, 0.0001)
    c = main.get_school_center()
    cc = schools["FishSchool_Cove"].get_school_center()
    log["school"] = [c.x, c.y, c.z]
    log["cove"] = [cc.x, cc.y, cc.z]
    views = {
        "top": (unreal.Vector(c.x + 250, c.y, 900), c),
        "oblique": (unreal.Vector(c.x + 900, c.y + 600, 700), c),
        "high": (unreal.Vector(c.x + 1500, c.y + 1500, 2600), c),
        "wide": (unreal.Vector(-17000, -6000, 4500), unreal.Vector(-9500, 0, 0)),
        "cove": (unreal.Vector(cc.x + 300, cc.y, 800), cc),
        "beach": (unreal.Vector(-9900, -8800, 650), unreal.Vector(-10600, -2000, 0)),
    }
    fish_mis = [unreal.load_asset("/Game/Scaleborn/Fish/MI_SB_Fish_" + sp) for sp in ("Salmon", "Trout", "WhiteFish")]
    base_scalars = {}
    for name, sc, scat_a, shadows, metal, scalars in VARIANTS:
        setv(sc, scat_a)
        for k in set(base_scalars) | set(scalars):
            if k not in base_scalars:
                base_scalars[k] = MEL.get_material_instance_scalar_parameter_value(pack, k)
            MEL.set_material_instance_scalar_parameter_value(mi, k, scalars.get(k, base_scalars[k]))
        MEL.update_material_instance(mi)
        for s in schools.values():
            s.fish_instances.set_cast_shadow(shadows)
        for fm in fish_mis:
            MEL.set_material_instance_scalar_parameter_value(fm, "MetalScale", metal)
            MEL.update_material_instance(fm)
        for view, (loc, tgt) in views.items():
            look(loc, tgt)
            for _ in range(25):      # let the frame (and auto exposure) settle
                cap.capture_scene(); yield
            cap.capture_scene(); yield
            unreal.RenderingLibrary.export_render_target(w, rt, OUT, f"{name}_{view}.png")
    log["variants"] = VARIANTS

def finish():
    open(os.path.join(OUT, "tune_log.json"), "w").write(json.dumps(log, indent=1, default=str))
    unreal.unregister_slate_post_tick_callback(h)
    les.editor_request_end_play()
    unreal.SystemLibrary.quit_editor()

gen = script()
def tick(dt):
    try:
        next(gen)
    except StopIteration:
        finish()
    except Exception:
        import traceback
        log["errors"].append(traceback.format_exc())
        finish()
h = unreal.register_slate_post_tick_callback(tick)
