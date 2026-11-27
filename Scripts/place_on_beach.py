"""Put Scarlett and the dragon on the pirate beach (LV_PirateBeach), idling, and move the PlayerStart next to them.
Render the review afterwards with render_beach.py in a fresh editor run.

Run with the full editor:  UnrealEditor.exe Scaleborn.uproject -ExecCmds="py <path-without-spaces>/place_on_beach.py"
Env SCALEBORN_BEACH (json, optional): scarlett_mesh, scarlett_anim, dragon_mesh, dragon_anim,
  dragon_at / scarlett_at / player_start_at ([x, y] world cm), out, render
Re-running moves the existing "Scarlett"/"Dragon" actors instead of adding more.

The default spots were picked by eye from a top-down render (Saved/Review/pirate_probe/topdown.png):
open sand on the west beach of the bay, clear of piers, fences and shacks, just above the waterline.
"""
import unreal, json, math, os

cfg = json.loads(os.environ.get("SCALEBORN_BEACH", "{}"))
LEVEL = "/Game/Maps/PirateBeach/LV_PirateBeach"
# Scarlett is rigged the way Codex's mount review level does it (LV_ScarlettWarriorBMountReview):
#  - a hidden driver mesh (/Game/Characters/Scarlett/Scarlett) plays the animation,
#  - the FAB Warrior B blueprint is attached to it and every part copies its pose (leader pose),
#  - the crimson cape is its own skeletal mesh, attached at spine_05 with Codex's transform, then centred.
SCARLETT_DRIVER = cfg.get("scarlett_driver", "/Game/Characters/Scarlett/Scarlett")
SCARLETT_BP = cfg.get("scarlett_bp", "/Game/XANDRA/Characters/F3/Fantasy/Warriors/BP_Scarlett_Warrior_B")
SCARLETT_ANIM = cfg.get("scarlett_anim", "/Game/Characters/Mannequins/Anims/Unarmed/MM_Idle")
CAPE_MESH = cfg.get("cape_mesh", "/Game/ScalebornPhysicsReview/SK_ScarlettCapeWarriorB")
CAPE_SOCKET = "spine_05"
CAPE_LOC, CAPE_ROT = [-52.17, 20.27, -0.14], [55.6, -88.9, -110.5]   # relative (roll, pitch, yaw), from Codex's level
CHARS = {
    "Dragon": (cfg.get("dragon_mesh", "/Game/Dragon/Meshes/SK_Dragon"),
               cfg.get("dragon_anim", "/Game/Dragon/Animations/AS_Dragon_Idle_Breathe")),
}
DRAGON_AT = cfg.get("dragon_at", [-8900, -9300])   # first try at -9700 stood in the surf
SCARLETT_AT = cfg.get("scarlett_at", [-9600, -8500])
PS_AT = cfg.get("player_start_at", [-8500, -7600])
OUT = cfg.get("out", r"F:/dev/Scaleborn - Dragon Rider Game/ScalebornUnreal/Saved/Review/beach_scarlett_dragon")
os.makedirs(OUT, exist_ok=True)

les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
if not les.load_level(LEVEL):
    raise RuntimeError("could not load " + LEVEL)
world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
actors = eas.get_all_level_actors()
ps = [a for a in actors if isinstance(a, unreal.PlayerStart)][0]
unreal.log("BEACH STEP level loaded")

def ground(x, y, ignore=()):
    hit = unreal.SystemLibrary.line_trace_single(world, unreal.Vector(x, y, 20000), unreal.Vector(x, y, -20000),
        unreal.TraceTypeQuery.TRACE_TYPE_QUERY1, False, list(ignore), unreal.DrawDebugTrace.NONE, True)
    if not hit:
        raise RuntimeError(f"no ground at {x},{y}")
    t = hit.to_tuple()
    return t[4].z, (t[9].get_class().get_name() if t[9] else None)

def get_or_spawn(label):
    for a in actors:
        if a.get_actor_label() == label and isinstance(a, unreal.SkeletalMeshActor):
            return a
    a = eas.spawn_actor_from_class(unreal.SkeletalMeshActor, ps.get_actor_location())
    a.set_actor_label(label)
    return a

placed = {}
for label, (mesh_path, anim_path) in CHARS.items():
    a = get_or_spawn(label)
    comp = a.skeletal_mesh_component
    comp.set_update_cloth_in_editor(True)   # cloth actors are only created on mesh assignment when this is already set
    mesh = unreal.load_asset(mesh_path)
    comp.set_skeletal_mesh_asset(mesh) if hasattr(comp, "set_skeletal_mesh_asset") else comp.set_skeletal_mesh(mesh)
    comp.set_editor_property("animation_mode", unreal.AnimationMode.ANIMATION_SINGLE_NODE)
    pd = unreal.SingleAnimationPlayData()
    pd.set_editor_property("anim_to_play", unreal.load_asset(anim_path))
    pd.set_editor_property("saved_looping", True)
    pd.set_editor_property("saved_playing", True)
    comp.set_editor_property("animation_data", pd)
    comp.set_update_animation_in_editor(True)
    placed[label] = a

def set_idle(comp, anim_path):
    comp.set_editor_property("animation_mode", unreal.AnimationMode.ANIMATION_SINGLE_NODE)
    pd = unreal.SingleAnimationPlayData()
    pd.set_editor_property("anim_to_play", unreal.load_asset(anim_path))
    pd.set_editor_property("saved_looping", True)
    pd.set_editor_property("saved_playing", True)
    comp.set_editor_property("animation_data", pd)
    comp.set_update_animation_in_editor(True)

# rebuild Scarlett from scratch each run (earlier versions of this script left other actor types under these labels)
for a in eas.get_all_level_actors():
    if a.get_actor_label() in ("Scarlett", "ScarlettWarriorB", "ScarlettCape"):
        eas.destroy_actor(a)
scarlett = eas.spawn_actor_from_class(unreal.SkeletalMeshActor, ps.get_actor_location())
scarlett.set_actor_label("Scarlett")
body = scarlett.skeletal_mesh_component
dm = unreal.load_asset(SCARLETT_DRIVER)
body.set_skeletal_mesh_asset(dm) if hasattr(body, "set_skeletal_mesh_asset") else body.set_skeletal_mesh(dm)
set_idle(body, SCARLETT_ANIM)
body.set_editor_property("visibility_based_anim_tick_option", unreal.VisibilityBasedAnimTickOption.ALWAYS_TICK_POSE_AND_REFRESH_BONES)
body.set_editor_property("visible", False)          # driver only: the outfit below is what renders
body.set_editor_property("cast_shadow", False)
outfit = eas.spawn_actor_from_class(unreal.load_class(None, SCARLETT_BP + "." + SCARLETT_BP.split("/")[-1] + "_C"), ps.get_actor_location())
outfit.set_actor_label("ScarlettWarriorB")
cape = None
if CAPE_MESH:
    cape = eas.spawn_actor_from_class(unreal.SkeletalMeshActor, ps.get_actor_location())
    cape.set_actor_label("ScarlettCape")
    cc = cape.skeletal_mesh_component
    cc.set_update_cloth_in_editor(True)
    cm = unreal.load_asset(CAPE_MESH)
    cc.set_skeletal_mesh_asset(cm) if hasattr(cc, "set_skeletal_mesh_asset") else cc.set_skeletal_mesh(cm)
    # No anim BP: ABP_ScarlettCapeFlight is built for riding/flight and, standing, pulls the cape's anchor ~58 cm
    # down to her hip. In its reference pose the cape hangs from the shoulders and cloth does the rest.
    cc.set_editor_property("animation_mode", unreal.AnimationMode.ANIMATION_SINGLE_NODE)
    cc.set_editor_property("animation_data", unreal.SingleAnimationPlayData())
placed["Scarlett"] = scarlett
others = list(placed.values()) + [ps, outfit] + ([cape] if cape else [])
unreal.log("BEACH STEP characters set")

def center_cape(cape, body):
    """Slide the cape sideways (her left/right only) so its anchor sits midway between her clavicles.
    Her facing is actor yaw + 90 (mannequin meshes face +Y); her right is facing rotated +90 about Z."""
    cc = cape.skeletal_mesh_component
    yaw = math.radians(scarlett.get_actor_rotation().yaw + 90)
    R = unreal.Vector(-math.sin(yaw), math.cos(yaw), 0)
    def side():
        d = cc.get_socket_location("cape_anchor") - (body.get_socket_location("clavicle_l") + body.get_socket_location("clavicle_r")) * 0.5
        return d.x * R.x + d.y * R.y
    before = side()
    l = cape.get_actor_location()
    cape.set_actor_location(unreal.Vector(l.x - R.x * before, l.y - R.y * before, l.z), False, False)
    rl = cape.root_component.get_editor_property("relative_location")
    unreal.log(f"CAPE CENTRED side offset {before:.1f} cm -> {side():.1f} cm, rel_loc=({rl.x:.2f},{rl.y:.2f},{rl.z:.2f})")

def plant(a, x, y, yaw):
    """Stand the actor at x,y with its lowest point on the ground (bounds-based, so pivot offsets don't matter)."""
    z, what = ground(x, y, others)
    a.set_actor_location_and_rotation(unreal.Vector(x, y, z), unreal.Rotator(0, 0, yaw), False, False)   # Rotator(roll, pitch, yaw)
    loc = a.get_actor_location()
    if isinstance(a, unreal.Character):
        # a Character's origin is its capsule centre; its actor bounds include non-body parts, so don't use them
        a.set_actor_location(unreal.Vector(loc.x, loc.y, z + a.capsule_component.get_scaled_capsule_half_height()), False, False)
    else:
        bo, be = a.get_actor_bounds(False)
        a.set_actor_location(unreal.Vector(loc.x, loc.y, loc.z + (z - (bo.z - be.z))), False, False)
    return z, what

dragon, scarlett = placed["Dragon"], placed["Scarlett"]
yaw_s2d = math.degrees(math.atan2(DRAGON_AT[1] - SCARLETT_AT[1], DRAGON_AT[0] - SCARLETT_AT[0]))
dz, dwhat = plant(dragon, DRAGON_AT[0], DRAGON_AT[1], yaw_s2d + 180 + cfg.get("dragon_yaw_offset", 0))
sz, swhat = plant(scarlett, SCARLETT_AT[0], SCARLETT_AT[1], yaw_s2d - 90 + cfg.get("scarlett_yaw_offset", 0))   # mannequin mesh faces actor +Y
# outfit: its CharacterMesh0 sits 97 cm below the capsule, yawed 270; line that mesh up with the driver, then follow it
bl = body.get_world_location(); by = scarlett.get_actor_rotation().yaw
outfit.set_actor_location_and_rotation(unreal.Vector(bl.x, bl.y, bl.z + 97.0), unreal.Rotator(0, 0, by + 90.0), False, False)
outfit.attach_to_actor(scarlett, "", unreal.AttachmentRule.KEEP_WORLD, unreal.AttachmentRule.KEEP_WORLD, unreal.AttachmentRule.KEEP_WORLD, False)
for c in outfit.get_components_by_class(unreal.SkeletalMeshComponent):
    c.set_leader_pose_component(body, True, False)
if cape:
    cape.attach_to_component(body, CAPE_SOCKET, unreal.AttachmentRule.SNAP_TO_TARGET, unreal.AttachmentRule.SNAP_TO_TARGET,
                             unreal.AttachmentRule.KEEP_WORLD, False)
    cape.root_component.set_relative_location_and_rotation(unreal.Vector(*CAPE_LOC), unreal.Rotator(*CAPE_ROT), False, False)
    center_cape(cape, body)
pz, pwhat = ground(PS_AT[0], PS_AT[1], others)
ps.set_actor_location(unreal.Vector(PS_AT[0], PS_AT[1], pz + 100), False, False)
ps_loc = ps.get_actor_location()
# face the midpoint of the pair so both are in view on spawn
ps.set_actor_rotation(unreal.MathLibrary.find_look_at_rotation(ps_loc, unreal.Vector((SCARLETT_AT[0] + DRAGON_AT[0]) / 2, (SCARLETT_AT[1] + DRAGON_AT[1]) / 2, ps_loc.z)), False)
unreal.log("BEACH STEP placed")
les.save_current_level()
unreal.log("BEACH STEP saved")

do, de = dragon.get_actor_bounds(False)
so, se = scarlett.get_actor_bounds(False)
report = {"dragon": [DRAGON_AT[0], DRAGON_AT[1], dz], "dragon_ground": dwhat, "dragon_extent": [de.x, de.y, de.z],
          "scarlett": [SCARLETT_AT[0], SCARLETT_AT[1], sz], "scarlett_ground": swhat, "scarlett_height": se.z * 2,
          "player_start": [ps_loc.x, ps_loc.y, ps_loc.z], "player_start_ground": pwhat}
open(os.path.join(OUT, "placement.json"), "w").write(json.dumps(report, indent=1))
unreal.log("BEACH PLACED " + json.dumps(report))

unreal.SystemLibrary.quit_editor()
