"""What vegetation sits inside the pond basin below the water line? (foliage instances, landscape grass, actors)"""
import unreal, json
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
les.load_level("/Game/Maps/PirateBeach/LV_PirateBeach")
B = json.load(open(r"F:/dev/Scaleborn - Dragon Rider Game/ScalebornUnreal/Saved/Review/fish/pond_basin.json"))
xs = [p[0] for p in B["outline"]]; ys = [p[1] for p in B["outline"]]; SURF = B["level"] - 25
box = (min(xs), max(xs), min(ys), max(ys))
out = {"ism": {}, "actors": [], "grass": None}
for a in eas.get_all_level_actors():
    l = a.get_actor_location()
    for c in a.get_components_by_class(unreal.InstancedStaticMeshComponent):
        n = c.get_instance_count()
        if n == 0:
            continue
        cnt = 0
        for i in range(n):
            t = c.get_instance_transform(i, True)
            p = t.translation
            if box[0] < p.x < box[1] and box[2] < p.y < box[3] and p.z < SURF:
                cnt += 1
        if cnt:
            k = f"{a.get_class().get_name()}|{a.get_name()}|{c.get_name()}|{c.static_mesh.get_name() if c.static_mesh else None}"
            out["ism"][k] = [cnt, n]
    if isinstance(a, unreal.StaticMeshActor) and box[0] < l.x < box[1] and box[2] < l.y < box[3] and l.z < SURF + 50:
        out["actors"].append([a.get_actor_label(), a.static_mesh_component.static_mesh.get_name() if a.static_mesh_component.static_mesh else None, [round(l.x), round(l.y), round(l.z)]])
open(r"F:/dev/Scaleborn - Dragon Rider Game/ScalebornUnreal/Saved/Review/koiprobe/pond_foliage.json", "w").write(json.dumps(out, indent=1))
unreal.SystemLibrary.quit_editor()
