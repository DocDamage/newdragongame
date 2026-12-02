"""Put the Fab fish where their real counterparts live, on LV_PirateBeach and in Castle Town.

Run with the full editor:  UnrealEditor.exe Scaleborn.uproject -ExecCmds="py <path-without-spaces>/setup_fab_fish.py"
Needs: the Scaleborn module (AScalebornFishGroup, AScalebornFishSchool), the fish from import_fab_fish.py, the pond
surface from blender_pond_surface.py (SourceArt/Fish/pond_surface.fbx) and Saved/Review/fish/pond_basin.json.

Pirate Beach
- Freshwater pond in the island's natural inland basin (filled to just under its spill height; the Water plugin's
  lake can't build its surface from a script, so the pond is a mesh cut to the basin with a single-layer-water
  material, a water PhysicsVolume to swim in and an underwater tint volume). In it:
    Arapaima x1   solitary, slow, surfaces to gulp air (obligate air breather), now and then leaps; eats fish.
    Koi x7        slow loose group near the top; come to anyone standing at the bank (they're fed by people).
    Goldfish x6   stay low and root nose-down in the bottom.
    Guppies x24   a darting shoal right under the surface.
    Java barbs x16 a tight mid-water school.
- Sea: a reef-shark patrol (x2) in the bay mouth (curious about swimmers, shy of the dragon, other fish flee it),
  reef fish (Colorful Fish x10) close to the rocks in the inner bay, seahorses (x8) hanging near the bottom by the
  pier (instanced, they barely swim).
Castle Town (temperate coast): its shallow lagoon gets a water PhysicsVolume (so characters swim), one shark and a
group of seahorses (both live on European coasts).
Labels FabFish_* / Pond_*; re-running replaces them.
"""
import unreal, json, math, os

OUT = r"F:/dev/Scaleborn - Dragon Rider Game/ScalebornUnreal/Saved/Review/fish"
SRC = r"F:/dev/Scaleborn - Dragon Rider Game/ScalebornUnreal/SourceArt/Fish"
BASIN = json.load(open(os.path.join(OUT, "pond_basin.json")))
FAB = "/Game/Fish/Fab"
POND = "/Game/Scaleborn/Pond"
eal = unreal.EditorAssetLibrary
at = unreal.AssetToolsHelpers.get_asset_tools()
MEL = unreal.MaterialEditingLibrary
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
rep = {"errors": [], "pirate": [], "castle": []}
SPLASH = unreal.load_asset("/Game/Scaleborn/FX/M_SB_WaterSpray")


def mesh(nice, name):
    return unreal.load_asset(f"{FAB}/{nice}/{name}")


# ------------------------------------------------------------------ pond assets
def pond_assets():
    if not eal.does_asset_exist(POND + "/pond_surface"):
        src = unreal.InterchangeManager.create_source_data(os.path.join(SRC, "pond_surface.fbx"))
        params = unreal.ImportAssetParameters(); params.is_automated = True
        unreal.InterchangeManager.get_interchange_manager_scripted().import_asset(POND, src, params)
        eal.save_directory(POND)
    sm = eal.load_asset(POND + "/pond_surface")
    assert isinstance(sm, unreal.StaticMesh), "Could not load the pond surface mesh"
    # Single-layer water needs the regular mesh pass on UE 5.9.
    nanite = sm.get_editor_property("nanite_settings")
    nanite.set_editor_property("enabled", False)
    sm.set_editor_property("nanite_settings", nanite)
    path = POND + "/M_SB_PondWater"
    if eal.does_asset_exist(path):
        eal.delete_asset(path)
    m = at.create_asset("M_SB_PondWater", POND, unreal.Material, unreal.MaterialFactoryNew())
    m.set_editor_property("shading_model", unreal.MaterialShadingModel.MSM_SINGLE_LAYER_WATER)
    m.set_editor_property("two_sided", False)        # from below, see the sky through it (two-sided rendered a black lid)
    P = unreal.MaterialProperty
    def node(c, x, y): return MEL.create_material_expression(m, c, x, y)
    def const3(r, g, b, x, y):
        n = node(unreal.MaterialExpressionConstant3Vector, x, y); n.set_editor_property("constant", unreal.LinearColor(r, g, b, 1)); return n
    def const(v, x, y):
        n = node(unreal.MaterialExpressionConstant, x, y); n.set_editor_property("r", v); return n
    # two panning normal samples (slow ripples), blended
    tex = unreal.load_asset("/Water/Textures/Normals/T_Water_TilingNormal_Waves_02")
    tc = node(unreal.MaterialExpressionTextureCoordinate, -1200, 0)
    outs = []
    for i, (sx, sy) in enumerate(((0.02, 0.013), (-0.017, 0.009))):
        pan = node(unreal.MaterialExpressionPanner, -1000, i * 200)
        pan.set_editor_property("speed_x", sx); pan.set_editor_property("speed_y", sy)
        MEL.connect_material_expressions(tc, "", pan, "Coordinate")
        s = node(unreal.MaterialExpressionTextureSample, -800, i * 200)
        s.set_editor_property("texture", tex); s.set_editor_property("sampler_type", unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL)
        MEL.connect_material_expressions(pan, "", s, "UVs")
        outs.append(s)
    add = node(unreal.MaterialExpressionAdd, -600, 100)
    MEL.connect_material_expressions(outs[0], "RGB", add, "A"); MEL.connect_material_expressions(outs[1], "RGB", add, "B")
    flat = node(unreal.MaterialExpressionLinearInterpolate, -450, 100)
    MEL.connect_material_expressions(const3(0, 0, 1, -600, 250), "", flat, "A")
    MEL.connect_material_expressions(add, "", flat, "B")
    MEL.connect_material_expressions(const(0.25, -600, 320), "", flat, "Alpha")      # gentle pond ripples
    MEL.connect_material_property(flat, "", P.MP_NORMAL)
    MEL.connect_material_property(const3(0.02, 0.035, 0.03, -300, -200), "", P.MP_BASE_COLOR)
    MEL.connect_material_property(const(0.04, -300, -100), "", P.MP_ROUGHNESS)
    MEL.connect_material_property(const(0.5, -300, -50), "", P.MP_SPECULAR)
    out = node(unreal.MaterialExpressionSingleLayerWaterMaterialOutput, 0, 300)
    # murky green pond water (per cm): you see a couple of metres in; green travels furthest
    MEL.connect_material_expressions(const3(0.0006, 0.0009, 0.0006, -300, 300), "", out, "ScatteringCoefficients")
    MEL.connect_material_expressions(const3(0.0045, 0.0016, 0.0035, -300, 420), "", out, "AbsorptionCoefficients")
    MEL.connect_material_expressions(const(0.2, -300, 520), "", out, "PhaseG")
    MEL.recompile_material(m)
    eal.save_loaded_asset(m, False)
    sm.set_material(0, m)
    eal.save_loaded_asset(sm, False)
    return sm


# ------------------------------------------------------------------ helpers
def clear(prefixes):
    for a in eas.get_all_level_actors():
        if a.get_actor_label().startswith(prefixes):
            eas.destroy_actor(a)


def box_volume(cls, label, lo, hi):
    v = eas.spawn_actor_from_class(cls, unreal.Vector(0, 0, 0))
    v.set_actor_label(label)
    o, e = v.get_actor_bounds(False)
    half = unreal.Vector((hi[0] - lo[0]) / 2, (hi[1] - lo[1]) / 2, (hi[2] - lo[2]) / 2)
    v.set_actor_scale3d(unreal.Vector(half.x / max(e.x, 1), half.y / max(e.y, 1), half.z / max(e.z, 1)))
    v.set_actor_location(unreal.Vector((hi[0] + lo[0]) / 2, (hi[1] + lo[1]) / 2, (hi[2] + lo[2]) / 2), False, False)
    return v


def group(label, sk, behaviour, count, center, extent, surface, **kw):
    a = eas.spawn_actor_from_class(unreal.ScalebornFishGroup, unreal.Vector(*center))
    a.set_actor_label(label)
    a.set_folder_path("Fish/Fab")
    a.home_volume.set_box_extent(unreal.Vector(*extent), False)
    a.set_editor_property("fish_mesh", sk)
    a.set_editor_property("behaviour", behaviour)
    a.set_editor_property("fish_count", count)
    a.set_editor_property("water_surface_z", surface)
    a.set_editor_property("splash_material", SPLASH)
    a.set_editor_property("clip_body_length", 0.0)          # each species' clips are already fitted to its body
    nice = sk.get_path_name().split("/")[-2]                  # /Game/Fish/Fab/<Species>/<mesh>
    a.set_editor_property("clip_prefix", f"{FAB}/{nice}/A_{nice}_")
    for k, v in kw.items():
        a.set_editor_property(k, v)
    return {"label": label, "count": count, "center": center, "extent": extent}


B = unreal.ScalebornFishBehaviour


def place_pirate(pond_sm):
    les.load_level("/Game/Maps/PirateBeach/LV_PirateBeach")
    clear(("FabFish_", "Pond_"))
    cx, cy = BASIN["centre"]
    surf = BASIN["level"] - 25.0
    xs = [p[0] for p in BASIN["outline"]]; ys = [p[1] for p in BASIN["outline"]]
    lo = [min(xs), min(ys), BASIN["floor_min"] - 150]; hi = [max(xs), max(ys), surf]
    s = eas.spawn_actor_from_class(unreal.StaticMeshActor, unreal.Vector(cx, cy, surf))
    s.set_actor_label("Pond_Surface"); s.set_folder_path("Fish/Pond")
    s.static_mesh_component.set_static_mesh(pond_sm)
    s.static_mesh_component.set_collision_profile_name("NoCollision")     # a water surface: fish, people and traces go through it
    s.static_mesh_component.set_collision_enabled(unreal.CollisionEnabled.NO_COLLISION)
    vol = box_volume(unreal.PhysicsVolume, "Pond_WaterVolume", lo, hi)
    vol.set_editor_property("water_volume", True); vol.set_editor_property("priority", 2); vol.set_folder_path("Fish/Pond")
    pp = box_volume(unreal.PostProcessVolume, "Pond_Underwater", lo, [hi[0], hi[1], surf - 5])
    pp.set_folder_path("Fish/Pond")
    st = pp.get_editor_property("settings")
    for k, v in (("color_gain", unreal.Vector4(0.55, 0.8, 0.65, 1.0)), ("color_saturation", unreal.Vector4(0.8, 0.8, 0.8, 1.0)),
                 ("bloom_intensity", 0.4)):
        st.set_editor_property("override_" + k, True); st.set_editor_property(k, v)
    pp.set_editor_property("settings", st)
    rep["pond"] = {"centre": [cx, cy], "surface": surf, "box": [lo, hi]}
    # home box: the basin, a little inside its outline, from just above the deepest floor to the surface
    inset = 0.8
    ext = [(hi[0] - lo[0]) / 2 * inset, (hi[1] - lo[1]) / 2 * inset]
    deep = BASIN["floor_min"]
    zc, zh = (surf + deep) / 2, (surf - deep) / 2
    C = [cx, cy, zc]
    rep["pirate"].append(group("FabFish_Pond_Arapaima", mesh("Arapaima", "arapaima"), B.SOLITARY, 1, C, [ext[0], ext[1], zh], surf,
        cruise_b_lps=0.35, flee_b_lps=2.0, turn_rate_deg=22.0, preferred_depth=0.55, is_predator=True, predator_scare_body_lengths=0.8,
        air_gulp_interval=unreal.Vector2D(35, 70), jump_interval=unreal.Vector2D(70, 150), jump_height_bl=0.45, jump_length_bl=1.3,
        scale_range=unreal.Vector2D(0.95, 1.0), scare_radius=500.0))
    rep["pirate"].append(group("FabFish_Pond_Koi", mesh("Koi", "koi"), B.POND_CRUISER, 7, C, [ext[0], ext[1], zh], surf,
        cruise_b_lps=0.45, flee_b_lps=3.0, turn_rate_deg=45.0, preferred_depth=0.2, beg_radius=3000.0, scale_range=unreal.Vector2D(0.8, 1.15)))
    rep["pirate"].append(group("FabFish_Pond_Goldfish", mesh("Goldfish", "goldfish"), B.BOTTOM_FORAGER, 6, C, [ext[0] * 0.7, ext[1] * 0.7, zh], surf,
        cruise_b_lps=0.8, flee_b_lps=4.0, turn_rate_deg=80.0, preferred_depth=0.85, scale_range=unreal.Vector2D(0.85, 1.15)))
    rep["pirate"].append(group("FabFish_Pond_Guppy", mesh("Guppy", "guppy"), B.SHOAL, 24, C, [ext[0] * 0.5, ext[1] * 0.5, zh], surf,
        cruise_b_lps=2.2, flee_b_lps=9.0, turn_rate_deg=170.0, preferred_depth=0.03, surface_margin=4.0, scale_range=unreal.Vector2D(0.9, 1.1)))
    rep["pirate"].append(group("FabFish_Pond_JavaBarb", mesh("JavaBarb", "javabarb"), B.SCHOOL, 16, C, [ext[0], ext[1], zh], surf,
        cruise_b_lps=1.2, flee_b_lps=5.0, turn_rate_deg=100.0, preferred_depth=0.5, scale_range=unreal.Vector2D(0.85, 1.1)))
    # --- sea
    sea = 178.0
    rep["pirate"].append(group("FabFish_Sea_Shark", mesh("Shark", "shark"), B.SOLITARY, 2, [-13800, -2500, -450], [1700, 1700, 560], sea,
        cruise_b_lps=0.45, flee_b_lps=2.5, turn_rate_deg=25.0, preferred_depth=0.4, is_predator=True, predator_scare_body_lengths=6.0,
        curiosity_radius=4500.0, curiosity_min_distance=700.0, scare_radius=1500.0, surface_margin=60.0, scale_range=unreal.Vector2D(0.85, 1.05)))
    rep["pirate"].append(group("FabFish_Sea_ReefFish", mesh("ColorfulFish", "colorful"), B.SHOAL, 10, [-7700, -2700, -250], [700, 700, 330], sea,
        cruise_b_lps=0.7, flee_b_lps=5.0, turn_rate_deg=120.0, preferred_depth=0.8, surface_margin=60.0, scale_range=unreal.Vector2D(0.85, 1.15)))
    sh = eas.spawn_actor_from_class(unreal.ScalebornFishSchool, unreal.Vector(-7300, -1500, -320))
    sh.set_actor_label("FabFish_Sea_Seahorses"); sh.set_folder_path("Fish/Fab")
    seahorse(sh, [450, 450, 180], sea)
    rep["pirate"].append({"label": "FabFish_Sea_Seahorses", "count": 8})
    les.save_current_level()


def seahorse(sh, extent, surface):
    sh.home_volume.set_box_extent(unreal.Vector(*extent), False)
    for k, v in (("fish_mesh", unreal.load_asset(FAB + "/Seahorse/seahorse")), ("fish_material", unreal.load_asset(FAB + "/MI_SB_FishSkin_Seahorse")),
                 ("fish_count", 8), ("scale_range", unreal.Vector2D(0.85, 1.1)), ("mesh_yaw_offset", 90.0), ("tail_beat_hz", 0.01),
                 ("water_surface_z", surface), ("surface_margin", 120.0), ("floor_margin", 8.0), ("cruise_speed", 3.0), ("max_speed", 6.0),
                 ("min_speed", 0.5), ("panic_speed", 25.0), ("max_accel", 12.0), ("panic_accel", 80.0), ("neighbour_radius", 80.0),
                 ("separation_radius", 30.0), ("cohesion_weight", 0.3), ("alignment_weight", 0.05), ("goal_weight", 0.15),
                 ("scare_radius", 300.0), ("min_water_room", 30.0)):
        try:
            sh.set_editor_property(k, v)
        except Exception as e:
            rep["errors"].append(f"seahorse {k}: {e}")


def place_castle():
    les.load_level("/Game/CastleTown/Levels/Persistant/PL_CastleTown")
    clear(("FabFish_", "CastleSea_"))
    sea = -236.0
    hab = json.load(open(os.path.join(OUT, "habitats.json")))["castle"]["grid4000"]
    # the lagoon: grid cells 2.5-3 m deep (floor about -480..-525) in one stretch on the west side
    cells = [(int(k.split(",")[0]), int(k.split(",")[1])) for k, v in hab.items() if v is not None and -540 < v < -440]
    cells.sort()
    rep["castle_cells"] = len(cells)
    if not cells:
        rep["errors"].append("castle: no lagoon cells"); return
    xs = [c[0] for c in cells]; ys = [c[1] for c in cells]
    vol = box_volume(unreal.PhysicsVolume, "CastleSea_WaterVolume", [-120000, -120000, sea - 20000], [120000, 120000, sea + 22])
    vol.set_editor_property("water_volume", True); vol.set_editor_property("priority", 1)
    # pick the densest 3x3 block of lagoon cells for the shark and the next one for the seahorses
    def density(c):
        return sum(1 for d in cells if abs(d[0] - c[0]) <= 4000 and abs(d[1] - c[1]) <= 4000)
    best = sorted(cells, key=density, reverse=True)
    a = best[0]
    b = next((c for c in best if math.dist(c, a) > 9000), best[-1])
    rep["castle"].append(group("FabFish_Castle_Shark", mesh("Shark", "shark"), B.SOLITARY, 1, [a[0], a[1], -400], [3500, 3500, 140], sea,
        cruise_b_lps=0.45, flee_b_lps=2.5, turn_rate_deg=25.0, preferred_depth=0.5, is_predator=True, curiosity_radius=2600.0,
        curiosity_min_distance=700.0, scare_radius=1500.0, surface_margin=50.0, floor_margin=20.0))
    sh = eas.spawn_actor_from_class(unreal.ScalebornFishSchool, unreal.Vector(b[0], b[1], -420))
    sh.set_actor_label("FabFish_Castle_Seahorses")
    seahorse(sh, [500, 500, 90], sea)
    rep["castle"].append({"label": "FabFish_Castle_Seahorses", "at": b})
    les.save_current_level()


try:
    sm = pond_assets()
    place_pirate(sm)
    place_castle()
except Exception:
    import traceback
    rep["errors"].append(traceback.format_exc())
finally:
    open(os.path.join(OUT, "fab_setup.json"), "w").write(json.dumps(rep, indent=1, default=str))
    unreal.EditorLoadingAndSavingUtils.save_dirty_packages(False, True)
    unreal.SystemLibrary.quit_editor()
