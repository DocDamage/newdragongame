"""Exercise streamed camps, scouting, leader loss, accessible caches and road clearance in PIE."""
from pathlib import Path
from time import monotonic
import json
import os
import re
import traceback
import unreal

project = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_dir()))
save_file = Path(unreal.Paths.convert_relative_path_to_full(unreal.Paths.project_saved_dir())) / "SaveGames/ScalebornInventoryPIE.sav"
original_save = save_file.read_bytes() if save_file.exists() else None
report = {"regions": {}, "passed": False}
regions = ("PirateBeach", "NativeAmericanVillage", "NorthwestIsland", "SouthwestIsland", "PostApocalypticDesert",
           "NortheastReach", "SoutheastCoast", "DragonCave", "VolcanoLand", "MedievalKingdom")
selected = os.environ.get("SCALEBORN_CAMP_TEST_REGIONS", "").split(",")
if selected != [""]:
    assert set(selected) <= set(regions)
    regions = selected
filename = os.environ.get("SCALEBORN_CAMP_REPORT", "war_camp_playtest")
def save():
    (project / "Saved" / (filename + ".json")).write_text(json.dumps(report, indent=2))

def wait_for(condition, seconds, min_frames=0):
    until = monotonic() + seconds
    frames = 0
    result = condition()
    while not result and (monotonic() < until or frames < min_frames):
        yield
        frames += 1
        result = condition()
    return result

def run():
    levels = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
    editor = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
    assert levels.load_level("/Game/Maps/PirateBeach/LV_PirateBeach")
    levels.editor_request_begin_play()
    assert (yield from wait_for(editor.get_game_world, 150))
    world = editor.get_game_world()
    pc = unreal.GameplayStatics.get_player_controller(world, 0)
    assert (yield from wait_for(lambda: pc and pc.get_controlled_pawn(), 80))
    rider = pc.get_controlled_pawn()
    rider.set_editor_property("can_be_damaged", False)
    move = rider.get_component_by_class(unreal.CharacterMovementComponent)
    actions = rider.get_component_by_class(unreal.ScalebornRiderActionComponent)
    actors = lambda cls: unreal.GameplayStatics.get_all_actors_of_class(world, cls)
    command = lambda s: unreal.SystemLibrary.execute_console_command(world, s, pc)
    def place(point):
        move.stop_movement_immediately()
        move.set_movement_mode(unreal.MovementMode.MOVE_NONE)
        rider.set_actor_location(point, False, True)
    command("s.LevelStreamingActorsUpdateTimeLimit 125")
    command("s.UnregisterComponentsTimeLimit 100")
    def verify_equipment(region, row):
        roster=(project/"Source/Scaleborn/ScalebornCampGear.inl").read_text()
        gear=[re.findall(r'TEXT\("(.*?)"\)',line) for line in roster.splitlines() if 'TEXT("'+region+'")' in line]
        row["equipped"]=[]
        outfit=rider.get_component_by_class(unreal.ScalebornOutfitComponent)
        def wearing(package):
            parts=list(outfit.get_outfit_actor().get_components_by_class(unreal.SkeletalMeshComponent))
            parts.extend(rider.get_components_by_class(unreal.SkeletalMeshComponent))
            return any(p.get_skeletal_mesh_asset() and p.get_skeletal_mesh_asset().get_path_name().split('.')[0]==package for p in parts)
        errors = {}
        for _,ident,label,path,kind in gear:
            try:
                assert pc.equip_recovered_gear(ident), "Selection failed"
                if kind in ("Outfit","Headwear"):
                    package=path.rsplit("/",1)[0]+"/SK_Fitted" if "/World/CampArmory/" in path else path
                    assert (yield from wait_for(lambda: wearing(package),18)), "Missing fitted mesh"
                row["equipped"].append(ident)
            except Exception as exc:
                errors[ident] = str(exc)
            save()
        assert not errors, errors
    if os.environ.get("SCALEBORN_CAMP_GEAR_ONLY"):
        assert (yield from wait_for(lambda: rider.get_component_by_class(unreal.ScalebornOutfitComponent).get_outfit_actor(), 90))
        assert (yield from wait_for(pc.scaleborn_save, 90)), "Rider inventory is unavailable"
        slot = "ScalebornInventoryPIE"
        recovered = unreal.GameplayStatics.load_game_from_slot(slot, 0)
        recovered.set_editor_property("expedition_steps", {"Camp."+region+".Rack"+str(i): 1 for region in regions for i in range(3)})
        assert unreal.GameplayStatics.save_game_to_slot(recovered, slot, 0)
        assert (yield from wait_for(pc.scaleborn_load, 45)), "Could not load recovered-equipment fixture"
        for region in regions:
            row = report["regions"][region] = {}
            try:
                yield from verify_equipment(region, row)
            except Exception:
                row["error"] = traceback.format_exc()
            save()
        report["passed"] = all("error" not in r for r in report["regions"].values())
        return
    for region in regions:
        row = report["regions"][region] = {}
        try:
            key = "Camp." + region
            camps = lambda: [a for a in actors(unreal.ScalebornWarCamp) if a.actor_has_tag(region)]
            center = unreal.ScalebornFabRegions.get_region_center(region)
            approach = center + unreal.Vector(0, 45000 if region == "SoutheastCoast" else 0, 22000)
            streamer = actors(unreal.ScalebornFabRegions)[0]
            def streamed():
                if camps():
                    return True
                if (rider.get_actor_location()-approach).length() > 1500:
                    place(approach)
                return streamer.is_region_visible(region)
            assert (yield from wait_for(streamed, 660, min_frames=800)), str(streamer.get_streaming_status(region))
            assert (yield from wait_for(camps, 60)), "Visible region is missing its camp: "+str(streamer.get_streaming_status(region))
            camp, = camps()
            base = camp.get_actor_location()
            row["location"] = base.to_tuple()
            row["architecture"] = [p.static_mesh.get_name() for site in actors(unreal.ScalebornExpeditionSite)
                                   if site.actor_has_tag(key) for p in site.get_components_by_class(unreal.StaticMeshComponent)
                                   if p.static_mesh and "/ArchiveArchitecture/" in p.static_mesh.get_path_name()]
            assert row["architecture"], "Camp structure is missing"
            forward = camp.get_actor_forward_vector()
            scout = base + forward*1900 + unreal.Vector(0,0,390)
            place(scout)
            pc.set_control_rotation(unreal.MathLibrary.find_look_at_rotation(scout, base))
            members = lambda: [a for a in actors(unreal.ScalebornPopulationCharacter)
                               if a.actor_has_tag(key) and a.get_population_health() > 0]
            def garrison_ready():
                if (rider.get_actor_location()-scout).length() > 1000:
                    place(scout)
                return len(members()) == 3
            assert (yield from wait_for(garrison_ready, 240, min_frames=120)), ("Missing camp members", [str(a.get_population_name()) for a in members()], rider.get_actor_location(), base, streamer.get_streaming_status(region))
            row["garrison"] = [str(a.get_population_name()) for a in members()]
            def discovered():
                return any(m.kind.name=="CAMP" and (m.location-base).length()<25 for m in
                           unreal.ScalebornWorldMapLibrary.collect_live_markers(world))
            for direction in (forward, camp.get_actor_right_vector(), -forward, -camp.get_actor_right_vector()):
                if discovered():
                    break
                scout = base + direction*1750 + unreal.Vector(0,0,850)
                place(scout)
                pc.set_control_rotation(unreal.MathLibrary.find_look_at_rotation(scout,base))
                yield from wait_for(discovered, 4)
            if not discovered():
                camera=pc.player_camera_manager
                row["scout_view"] = {"eye":camera.get_camera_location().to_tuple(),"rotation":str(camera.get_camera_rotation()),
                                     "rider":rider.get_actor_location().to_tuple(),"camp":base.to_tuple()}
            assert discovered(), "Camp not scouted from any approach"
            if region in ("PirateBeach","VolcanoLand"):
                command("scaleborn.WorldHour " + ("23" if region=="VolcanoLand" else "12"))
                start = {a.get_name():a.get_actor_location() for a in members()}
                assert (yield from wait_for(lambda: sum((a.get_actor_location()-start[a.get_name()]).length()>75
                                            for a in members())>=2, 24)), "Pack did not travel"
                command("scaleborn.WorldHour " + ("12" if region=="VolcanoLand" else "23"))
                row["patrol_moved"] = True
            if region == 'PirateBeach':
                assert pc.scaleborn_save(), 'Could not save intact camp in isolated PIE profile'
            racks = {str(tag): a for a in actors(unreal.ScalebornExpeditionSite) if a.get_owner()==camp for tag in a.tags}
            def raid(slot):
                ident = key + ".Rack" + str(slot)
                rack = racks[ident]
                at = rack.get_actor_location()
                eye = at + forward*144 + unreal.Vector(0,0,rider.capsule_component.get_scaled_capsule_half_height()+4)
                place(eye)
                move.set_movement_mode(unreal.MovementMode.MOVE_WALKING)
                pc.set_control_rotation(unreal.MathLibrary.find_look_at_rotation(eye,at))
                assert (yield from wait_for(lambda: actions.try_world_interaction() and pc.get_expedition_steps(ident),7)), ident
                assert "Searched" in rack.get_use_prompt()
            assert pc.get_expedition_steps(key) == 0 and len(members()) == 3, "Scouting changed the garrison"
            if region == "PirateBeach":
                yield from raid(0)
                assert pc.get_expedition_steps(key) == 0, "A theft cleared the road"
                row["raid_before_combat"] = True
            leader, = [a for a in members() if a.actor_has_tag("CampLeader")]
            unreal.GameplayStatics.apply_damage(leader, 5000, pc, rider, unreal.DamageType)
            assert (yield from wait_for(lambda: pc.get_expedition_steps(key)&1,5)), "Leader loss not recorded"
            for member in members():
                unreal.GameplayStatics.apply_damage(member, 5000, pc, rider, unreal.DamageType)
            assert pc.get_expedition_steps(key) == 7 and not members(), "Road still hostile"
            for slot in range(1 if region == "PirateBeach" else 0, 3):
                yield from raid(slot)
            if os.environ.get("SCALEBORN_CAMP_TEST_GEAR"):
                yield from verify_equipment(region, row)
            row["caches_looted"] = 3
            row["cleared"] = True
            if os.environ.get("SCALEBORN_CAMP_WAIT_SCENERY"):
                save()
                assert (yield from wait_for(lambda: streamer.is_region_visible(region), 720, min_frames=800)), str(streamer.get_streaming_status(region))
                settled = unreal.GameplayStatics.get_time_seconds(world) + 1.0
                yield from wait_for(lambda: unreal.GameplayStatics.get_time_seconds(world) >= settled, 60)
                assert len(camps()) == 1 and not members(), "Streaming restored the defeated patrol"
                row["scenery_streamed"] = True
            if region == "PirateBeach":
                assert pc.scaleborn_load(), "Could not restore intact camp"
                assert (yield from wait_for(lambda: len(members())==3 and not pc.get_expedition_steps(key+".Rack0"),15)), "Garrison or loot failed to restore"
                for member in members():
                    unreal.GameplayStatics.apply_damage(member,5000,pc,rider,unreal.DamageType)
                assert pc.scaleborn_save() and pc.scaleborn_load() and pc.get_expedition_steps(key)==7, "Clear state failed to survive save/load"
                row["save_load"] = True
        except Exception:
            row["error"] = traceback.format_exc()
        save()
        unreal.log("WAR_CAMP " + region + " " + json.dumps(row))
    command("scaleborn.WorldHour -1")
    report["passed"] = all("error" not in r for r in report["regions"].values())

sequence = run()
def tick(_):
    try:
        next(sequence)
        return
    except StopIteration:
        pass
    except Exception:
        report["error"] = traceback.format_exc()
    save()
    unreal.unregister_slate_post_tick_callback(handle)
    unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).editor_request_end_play()
    if "PirateBeach" in regions or os.environ.get("SCALEBORN_CAMP_GEAR_ONLY"):
        if original_save is None:
            save_file.unlink(missing_ok=True)
        else:
            save_file.write_bytes(original_save)
    unreal.SystemLibrary.quit_editor()
unreal.EditorPythonScripting.set_keep_python_script_alive(True)
handle = unreal.register_slate_post_tick_callback(tick)
