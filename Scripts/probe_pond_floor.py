"""Dump what the fish floor traces hit over the pond home box (editor world, no PIE)."""
import unreal, json
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
les.load_level("/Game/Maps/PirateBeach/LV_PirateBeach")
w = unreal.EditorLevelLibrary.get_editor_world()
g = [a for a in unreal.GameplayStatics.get_all_actors_of_class(w, unreal.ScalebornFishGroup) if a.get_actor_label() == "FabFish_Pond_Koi"][0]
o, e = g.get_actor_bounds(False)
hv = g.home_volume
c = hv.get_world_location(); ex = hv.get_scaled_box_extent()
surf = g.get_editor_property("water_surface_z")
out = {"c": c.to_tuple(), "ex": ex.to_tuple(), "surf": surf, "rows": []}
N = 20
for iy in range(N):
    row = []
    for ix in range(N):
        x = c.x - ex.x + (ix + 0.5) / N * 2 * ex.x; y = c.y - ex.y + (iy + 0.5) / N * 2 * ex.y
        hits = unreal.SystemLibrary.line_trace_multi(w, unreal.Vector(x, y, surf + 3000), unreal.Vector(x, y, c.z - ex.z - 5000),
                                                    unreal.TraceTypeQuery.TRACE_TYPE_QUERY1, True, [], unreal.DrawDebugTrace.NONE, True)
        hits = unreal.SystemLibrary.line_trace_multi_for_objects(w, unreal.Vector(x, y, surf + 3000), unreal.Vector(x, y, c.z - ex.z - 5000),
                                                    [unreal.ObjectTypeQuery.OBJECT_TYPE_QUERY1], True, [g], unreal.DrawDebugTrace.NONE, True)
        cell = []
        for h in hits[:4]:
            t = h.to_tuple(); comp = t[10]
            resp = str(comp.get_collision_response_to_channel(unreal.CollisionChannel.ECC_PAWN)) if comp else "?"
            cell.append([round(t[4].z), (t[9].get_name() if t[9] else "?")[:28], resp[-12:]])
        row.append(cell)
    out["rows"].append(row)
open(r"F:/dev/Scaleborn - Dragon Rider Game/ScalebornUnreal/Saved/Review/koiprobe/floor.json", "w").write(json.dumps(out))
unreal.SystemLibrary.quit_editor()
