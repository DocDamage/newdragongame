"""Probe: does the Chaos cloth interactor's wind move Scarlett's cape? PIE on LV_PirateBeach, Scarlett standing.
Applies a few wind / drag settings in turn and snapshots the cape from the side after each settles.
Frames: Saved/Review/capewind/<case>.png
"""
import unreal, math, os

OUT = r"F:/dev/Scaleborn - Dragon Rider Game/ScalebornUnreal/Saved/Review/capewind"
os.makedirs(OUT, exist_ok=True)
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
ues = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
les.load_level("/Game/Maps/PirateBeach/LV_PirateBeach")
cam_ed = eas.spawn_actor_from_class(unreal.SceneCapture2D, unreal.Vector(0, 0, -30000))
cam_ed.tags = ["ReviewCam"]
les.editor_request_begin_play()
G = {}

def frames(n):
    for _ in range(n):
        yield

def shoot(name):
    r = G["rider"]; loc = r.get_actor_location()
    right = r.get_actor_right_vector(); fwd = r.get_actor_forward_vector()
    cam = loc + right * 420 - fwd * 160 + unreal.Vector(0, 0, 60)
    G["cam"].set_actor_location_and_rotation(cam, unreal.MathLibrary.find_look_at_rotation(cam, loc + unreal.Vector(0, 0, 40)), False, False)
    G["cap"].capture_scene()
    yield
    unreal.RenderingLibrary.export_render_target(G["world"], G["rt"], OUT, name + ".png")

def cloth():
    cape = [m for m in G["rider"].get_components_by_class(unreal.SkeletalMeshComponent) if m.get_name() == "ScarlettCape"][0]
    sim = cape.get_clothing_simulation_interactor()
    asset = cape.get_skeletal_mesh_asset().get_editor_property("mesh_clothing_assets")[0]
    return sim.get_clothing_interactor(asset.get_name())

def script():
    for _ in range(3000):
        w = ues.get_game_world()
        pc = unreal.GameplayStatics.get_player_controller(w, 0) if w else None
        pawn = pc.get_controlled_pawn() if pc else None
        if pawn and pawn.get_component_by_class(unreal.ScalebornRiderAnimationComponent):
            break
        yield
    G.update(world=w, rider=pawn, cam=unreal.GameplayStatics.get_all_actors_with_tag(w, "ReviewCam")[0])
    cap = G["cam"].capture_component2d
    rt = unreal.RenderingLibrary.create_render_target2d(w, 960, 720, unreal.TextureRenderTargetFormat.RTF_RGBA8_SRGB)
    cap.set_editor_property("texture_target", rt)
    cap.set_editor_property("capture_source", unreal.SceneCaptureSource.SCS_FINAL_COLOR_LDR)
    cap.set_editor_property("capture_every_frame", False)
    cap.set_editor_property("fov_angle", 40.0)
    G.update(cap=cap, rt=rt)
    yield from frames(200)
    c = cloth()
    unreal.log("CAPEWIND interactor " + str(c))
    back = G["rider"].get_actor_forward_vector() * -1.0
    side = G["rider"].get_actor_right_vector()
    up = unreal.Vector(0, 0, 1)
    d = unreal.Vector2D
    cape = [m for m in G["rider"].get_components_by_class(unreal.SkeletalMeshComponent) if m.get_name() == "ScarlettCape"][0]
    cape.set_cloth_max_distance_scale(30.0)
    c.set_anim_drive(d(0.0, 0.0), d(0.0, 0.0))
    for name, pull in (("v_fall_gravity_kept", unreal.Vector(back.x * 1500, back.y * 1500, -700)),
                       ("w_fall_back_only", unreal.Vector(back.x * 1500, back.y * 1500, 0))):
        c.set_gravity(1.0, True, pull)
        G["rider"].launch_character(unreal.Vector(0, 0, 2600), False, True)
        yield from frames(80)         # well past the apex, falling fast
        yield from shoot(name + "_a")
        yield from frames(12)
        yield from shoot(name + "_b")
        yield from frames(90)
    c.set_gravity(1.0, False, unreal.Vector(0, 0, -981))
    cape.set_cloth_max_distance_scale(1.0)
    yield from frames(30)

def finish():
    unreal.unregister_slate_post_tick_callback(h)
    les.editor_request_end_play()
    unreal.log("CAPEWIND DONE")
    unreal.SystemLibrary.quit_editor()

gen = script()
def tick(dt):
    try:
        next(gen)
    except StopIteration:
        finish()
    except Exception as e:
        import traceback
        unreal.log_error("CAPEWIND error " + traceback.format_exc())
        finish()
h = unreal.register_slate_post_tick_callback(tick)
