"""Remove land vegetation that ended up under the pond (painted before the pond existed): foliage instances and palm
trees whose base is inside the pond outline (x1.15, as the surface mesh) and below the water line. Rocks stay.
Saves LV_PirateBeach. Report: Saved/Review/koiprobe/clear_pond_foliage.json"""
import unreal, json
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
les.load_level("/Game/Maps/PirateBeach/LV_PirateBeach")
B = json.load(open(r"F:/dev/Scaleborn - Dragon Rider Game/ScalebornUnreal/Saved/Review/fish/pond_basin.json"))
cx, cy = B["centre"]; SURF = B["level"] - 25
poly = [(cx + (x - cx) * 1.15, cy + (y - cy) * 1.15) for x, y in B["outline"]]


def inside(x, y):
    c = False; j = len(poly) - 1
    for i in range(len(poly)):
        xi, yi = poly[i]; xj, yj = poly[j]
        if (yi > y) != (yj > y) and x < (xj - xi) * (y - yi) / (yj - yi) + xi:
            c = not c
        j = i
    return c


rep = {"removed_instances": {}, "removed_actors": [], "kept_rocks": []}
LAND = ("Grass", "Fern", "Palm", "Bush", "Flower", "Plant", "Weed", "Tree")
for a in eas.get_all_level_actors():
    if isinstance(a, unreal.InstancedFoliageActor):
        for c in a.get_components_by_class(unreal.InstancedStaticMeshComponent):
            sm = c.static_mesh
            if not sm or not any(k in sm.get_name() for k in LAND):
                continue
            kill = []
            for i in range(c.get_instance_count()):
                p = c.get_instance_transform(i, True).translation
                if p.z < SURF - 5 and inside(p.x, p.y):
                    kill.append(i)
            if kill:
                a.modify(); c.modify()
                ok = c.remove_instances(kill)
                rep["removed_instances"][sm.get_name()] = [len(kill), bool(ok), c.get_instance_count()]
    elif isinstance(a, unreal.StaticMeshActor):
        sm = a.static_mesh_component.static_mesh
        l = a.get_actor_location()
        if sm and inside(l.x, l.y) and l.z < SURF - 10:
            if any(k in sm.get_name() for k in LAND):
                rep["removed_actors"].append([a.get_actor_label(), sm.get_name(), [round(l.x), round(l.y), round(l.z)]])
                eas.destroy_actor(a)
            else:
                rep["kept_rocks"].append([a.get_actor_label(), sm.get_name()])
rep["saved_level"] = les.save_current_level()
rep["saved_dirty"] = unreal.EditorLoadingAndSavingUtils.save_dirty_packages(True, False)
open(r"F:/dev/Scaleborn - Dragon Rider Game/ScalebornUnreal/Saved/Review/koiprobe/clear_pond_foliage.json", "w").write(json.dumps(rep, indent=1))
unreal.SystemLibrary.quit_editor()
