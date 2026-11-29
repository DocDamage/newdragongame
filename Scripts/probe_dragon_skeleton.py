"""Dump the dragon's bones (name, parent, ref-pose component-space position) + the swim clips' names, for the swim layer."""
import unreal, json
out = {}
abp = unreal.load_asset("/Game/Dragon/Animations/ABP_Dragon_Locomotion")
skel = abp.get_editor_property("target_skeleton")
out["skeleton"] = skel.get_path_name()
bp = unreal.load_class(None, "/Game/Dragon/Blueprints/BP_DragonCharacter.BP_DragonCharacter_C") if unreal.EditorAssetLibrary.does_asset_exist("/Game/Dragon/Blueprints/BP_DragonCharacter") else None
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
cands = unreal.EditorAssetLibrary.list_assets("/Game/Dragon", True, False)
out["dragon_bps"] = [c for c in cands if "BP_Dragon" in c][:10]
meshes = [c for c in cands if unreal.EditorAssetLibrary.find_asset_data(c).asset_class_path.asset_name == "SkeletalMesh"]
out["meshes"] = meshes
m = unreal.load_asset(meshes[0].split(".")[0])
a = eas.spawn_actor_from_class(unreal.SkeletalMeshActor, unreal.Vector(0, 0, 0))
c = a.skeletal_mesh_component
c.set_skeletal_mesh_asset(m)
names = c.get_all_socket_names() if False else None
bones = []
n = c.get_num_bones()
for i in range(n):
    b = c.get_bone_name(i)
    p = c.get_parent_bone(b)
    loc = c.get_socket_location(b)
    bones.append([i, str(b), str(p), [round(v, 1) for v in loc.to_tuple()]])
out["bones"] = bones
fl = unreal.get_default_object(unreal.ScalebornFlightAnimComponent)
out["swim_clips"] = [str(fl.get_editor_property(p)) for p in ("swim_stroke_anim", "swim_glide_anim", "swim_surface_anim")]
open(r"F:/dev/Scaleborn - Dragon Rider Game/ScalebornUnreal/Saved/Review/dragonswim/skeleton.json", "w").write(json.dumps(out, indent=1))
unreal.SystemLibrary.quit_editor()
