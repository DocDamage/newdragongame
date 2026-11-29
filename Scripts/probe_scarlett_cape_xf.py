"""Cape transform in the driver mesh's component space (ref pose), as in UScalebornOutfitComponent; plus check bones."""
import unreal, json
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
out = {}
a = eas.spawn_actor_from_class(unreal.SkeletalMeshActor, unreal.Vector(0, 0, 0))
drv = a.skeletal_mesh_component
drv.set_skeletal_mesh_asset(unreal.load_asset("/Game/Characters/Scarlett/Scarlett"))
b = eas.spawn_actor_from_class(unreal.SkeletalMeshActor, unreal.Vector(0, 0, 0))
cc = b.skeletal_mesh_component
cc.set_skeletal_mesh_asset(unreal.load_asset("/Game/ScalebornPhysicsReview/SK_ScarlettCapeWarriorB"))
b.attach_to_component(drv, "spine_05", unreal.AttachmentRule.SNAP_TO_TARGET, unreal.AttachmentRule.SNAP_TO_TARGET, unreal.AttachmentRule.KEEP_WORLD, False)
cc.set_relative_transform(unreal.Transform(unreal.Vector(-52.12, 22.21, 4.47), unreal.Rotator(55.6, -88.9, -110.5)), False, False)  # Rotator(roll, pitch, yaw)
t = cc.get_world_transform()
r = t.rotation.rotator()
out["cape"] = {"loc": t.translation.to_tuple(), "quat": [t.rotation.x, t.rotation.y, t.rotation.z, t.rotation.w], "rpy": [r.roll, r.pitch, r.yaw], "scale": t.scale3d.to_tuple()}
out["bones"] = {n: drv.get_socket_location(n).to_tuple() for n in ("spine_05", "head", "foot_l", "hand_r", "clavicle_l", "clavicle_r")}
out["cape_anchor"] = cc.get_socket_location("cape_anchor").to_tuple()
h = eas.spawn_actor_from_class(unreal.SkeletalMeshActor, unreal.Vector(0, 0, 0))
h.skeletal_mesh_component.set_skeletal_mesh_asset(unreal.load_asset("/Game/XANDRA/Characters/F3/Base/Models/SK_F3_Head_Quinn"))
out["xandra_bones"] = {n: h.skeletal_mesh_component.get_socket_location(n).to_tuple() for n in ("spine_05", "head", "foot_l")}
open(r"F:/dev/Scaleborn - Dragon Rider Game/ScalebornUnreal/Saved/Export/Scarlett/parts/cape_xf.json", "w").write(json.dumps(out, indent=1))
unreal.SystemLibrary.quit_editor()
