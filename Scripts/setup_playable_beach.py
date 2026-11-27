"""Make Scarlett and the dragon playable on the pirate beach.

Run with the full editor:  UnrealEditor.exe Scaleborn.uproject -ExecCmds="py <path-without-spaces>/setup_playable_beach.py"
Needs the Scaleborn C++ module (Source/Scaleborn) built.

1. /Game/Characters/Scarlett/BP_ScarlettPlayer: child of the template BP_ThirdPersonCharacter (movement, camera,
   jump, ABP_Unarmed locomotion) plus UScalebornOutfitComponent, which dresses it as Scarlett at BeginPlay
   (hidden driver mesh, Warrior B outfit on leader pose, crimson cape at spine_05).
2. /Game/Scaleborn/BP_ScalebornGameMode: AScalebornGameMode (E switches Scarlett <-> dragon) spawning BP_ScarlettPlayer.
3. LV_PirateBeach: the display-only Scarlett/Dragon actors from place_on_beach.py are replaced by the pack's
   playable BP_DragonCharacter (tagged ScalebornDragon) and a PlayerStart where Scarlett stood, facing the dragon.
"""
import unreal, math, os, json

LEVEL = "/Game/Maps/PirateBeach/LV_PirateBeach"
PLAYER_BP = "/Game/Characters/Scarlett/BP_ScarlettPlayer"
GM_BP = "/Game/Scaleborn/BP_ScalebornGameMode"
DRAGON_BP = "/Game/Dragon/Blueprints/BP_DragonCharacter.BP_DragonCharacter_C"
THIRD_PERSON_BP = "/Game/ThirdPerson/Blueprints/BP_ThirdPersonCharacter.BP_ThirdPersonCharacter_C"
DRAGON_AT, SCARLETT_AT = [-8900, -9300], [-9600, -8500]     # chosen in place_on_beach.py (open west beach)
OUT = r"F:/dev/Scaleborn - Dragon Rider Game/ScalebornUnreal/Saved/Review/playable"
os.makedirs(OUT, exist_ok=True)

eal = unreal.EditorAssetLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()
report = {}

def make_bp(path, parent):
    if eal.does_asset_exist(path):
        return unreal.load_asset(path)
    f = unreal.BlueprintFactory()
    f.set_editor_property("parent_class", parent)
    folder, name = path.rsplit("/", 1)
    bp = tools.create_asset(name, folder, unreal.Blueprint, f)
    if not bp:
        raise RuntimeError("could not create " + path)
    return bp

# --- 1. Scarlett player blueprint
player_bp = make_bp(PLAYER_BP, unreal.load_class(None, THIRD_PERSON_BP))
sds = unreal.get_engine_subsystem(unreal.SubobjectDataSubsystem)
handles = sds.k2_gather_subobject_data_for_blueprint(player_bp)
has_outfit = False
for hnd in handles:
    obj = unreal.SubobjectDataBlueprintFunctionLibrary.get_object(unreal.SubobjectDataBlueprintFunctionLibrary.get_data(hnd))
    if obj and obj.get_class().get_name() == "ScalebornOutfitComponent":
        has_outfit = True
if not has_outfit:
    params = unreal.AddNewSubobjectParams(parent_handle=handles[0], new_class=unreal.ScalebornOutfitComponent, blueprint_context=player_bp)
    new_handle, fail = sds.add_new_subobject(params)
    if not fail.is_empty():
        raise RuntimeError("could not add outfit component: " + str(fail))
    sds.rename_subobject(new_handle, "ScarlettOutfit")
unreal.BlueprintEditorLibrary.compile_blueprint(player_bp)
eal.save_loaded_asset(player_bp, False)
report["player_bp"] = PLAYER_BP

# --- 2. game mode blueprint
gm_bp = make_bp(GM_BP, unreal.ScalebornGameMode)
unreal.BlueprintEditorLibrary.compile_blueprint(gm_bp)
cdo = unreal.get_default_object(unreal.load_class(None, GM_BP + "." + GM_BP.rsplit("/", 1)[1] + "_C"))
cdo.set_editor_property("default_pawn_class", unreal.load_class(None, PLAYER_BP + "." + PLAYER_BP.rsplit("/", 1)[1] + "_C"))
eal.save_loaded_asset(gm_bp, False)
report["game_mode"] = GM_BP

# --- 3. the level
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
if not les.load_level(LEVEL):
    raise RuntimeError("could not load " + LEVEL)
world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
for a in eas.get_all_level_actors():
    if a.get_actor_label() in ("Scarlett", "ScarlettWarriorB", "ScarlettCape", "Dragon"):
        eas.destroy_actor(a)
actors = eas.get_all_level_actors()
ps = [a for a in actors if isinstance(a, unreal.PlayerStart)][0]

def ground(x, y, ignore=()):
    hit = unreal.SystemLibrary.line_trace_single(world, unreal.Vector(x, y, 20000), unreal.Vector(x, y, -20000),
        unreal.TraceTypeQuery.TRACE_TYPE_QUERY1, False, list(ignore), unreal.DrawDebugTrace.NONE, True)
    if not hit:
        raise RuntimeError(f"no ground at {x},{y}")
    t = hit.to_tuple()
    return t[4].z, (t[9].get_class().get_name() if t[9] else None)

yaw_d2s = math.degrees(math.atan2(SCARLETT_AT[1] - DRAGON_AT[1], SCARLETT_AT[0] - DRAGON_AT[0]))
dragon = eas.spawn_actor_from_class(unreal.load_class(None, DRAGON_BP), unreal.Vector(DRAGON_AT[0], DRAGON_AT[1], 2000),
                                    unreal.Rotator(0, 0, yaw_d2s))      # Rotator(roll, pitch, yaw)
dragon.set_actor_label("Dragon")
dragon.tags = list(dragon.tags) + ["ScalebornDragon"]
dz, dwhat = ground(DRAGON_AT[0], DRAGON_AT[1], [dragon, ps])
dragon.set_actor_location(unreal.Vector(DRAGON_AT[0], DRAGON_AT[1], dz + dragon.capsule_component.get_scaled_capsule_half_height() + 2), False, False)

sz, swhat = ground(SCARLETT_AT[0], SCARLETT_AT[1], [dragon, ps])
ps.set_actor_location_and_rotation(unreal.Vector(SCARLETT_AT[0], SCARLETT_AT[1], sz + 100),
                                   unreal.Rotator(0, 0, yaw_d2s + 180), False, False)       # face the dragon

# --- the Water plugin only draws the ocean; characters need a water physics volume to swim instead of walking
# along the sea floor. One big box whose top sits just under the ocean surface (z ~178) covers all visible water.
SEA_TOP = 200.0   # swimmers float to ~65 cm under this; the ocean surface is ~178, so their head clears it
for a in eas.get_all_level_actors():
    if a.get_actor_label() == "OceanWaterVolume":
        eas.destroy_actor(a)
vol = eas.spawn_actor_from_class(unreal.PhysicsVolume, unreal.Vector(0, 0, 0))
vol.set_actor_label("OceanWaterVolume")
vol.set_editor_property("water_volume", True)
vol.set_editor_property("priority", 1)
bo, be = vol.get_actor_bounds(False)            # default cube brush; scale it to the ocean's footprint
half_xy, half_z = 320000.0, 15000.0
vol.set_actor_scale3d(unreal.Vector(half_xy / max(be.x, 1), half_xy / max(be.y, 1), half_z / max(be.z, 1)))
vol.set_actor_location(unreal.Vector(0, 0, SEA_TOP - half_z), False, False)
vo, ve = vol.get_actor_bounds(False)
report["water_volume"] = {"brush_extent_before_scale": [be.x, be.y, be.z], "top_z": vo.z + ve.z, "bottom_z": vo.z - ve.z, "half_xy": ve.x}

ws = world.get_world_settings()
ws.set_editor_property("default_game_mode", unreal.load_class(None, GM_BP + ".BP_ScalebornGameMode_C"))
les.save_current_level()
report.update({"dragon": [DRAGON_AT[0], DRAGON_AT[1], dz], "dragon_ground": dwhat,
               "dragon_capsule": [dragon.capsule_component.get_scaled_capsule_radius(), dragon.capsule_component.get_scaled_capsule_half_height()],
               "player_start": [SCARLETT_AT[0], SCARLETT_AT[1], sz], "player_start_ground": swhat})
open(os.path.join(OUT, "setup.json"), "w").write(json.dumps(report, indent=1))
unreal.log("PLAYABLE SETUP " + json.dumps(report))
unreal.SystemLibrary.quit_editor()
