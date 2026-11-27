"""Play-test LV_PirateBeach in PIE: spawn as Scarlett, walk to the dragon, switch to it (ToggleDragon, the
function E is bound to), fly, switch back. Screenshots + a JSON log of each step go to Saved/Review/playable.

Run with the full editor:  UnrealEditor.exe Scaleborn.uproject -ExecCmds="py <path-without-spaces>/test_playable_beach.py"
Movement is driven with AddMovementInput / Jump, not key presses.
"""
import unreal, json, math, os

OUT = r"F:/dev/Scaleborn - Dragon Rider Game/ScalebornUnreal/Saved/Review/playable"
os.makedirs(OUT, exist_ok=True)
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
ues = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
les.load_level("/Game/Maps/PirateBeach/LV_PirateBeach")
les.editor_request_begin_play()
log = []
st = {"n": 0, "step": 0, "t": 0}

def game():
    w = ues.get_game_world()
    if not w:
        return None, None, None
    pc = unreal.GameplayStatics.get_player_controller(w, 0)
    return w, pc, (pc.get_controlled_pawn() if pc else None)

def note(tag, extra=None):
    w, pc, pawn = game()
    rec = {"step": tag, "pawn": pawn.get_class().get_name() if pawn else None}
    if pawn:
        l = pawn.get_actor_location(); rec["loc"] = [round(l.x), round(l.y), round(l.z)]
        rec["components"] = sorted({c.get_name() for c in pawn.get_components_by_class(unreal.SkeletalMeshComponent)})
        if hasattr(pc, "is_controlling_dragon"):
            rec["controlling_dragon"] = pc.is_controlling_dragon()
        mv = pawn.get_component_by_class(unreal.CharacterMovementComponent)
        if mv:
            rec["movement_mode"] = str(mv.movement_mode)
    attached = []
    if pawn:
        for a in unreal.GameplayStatics.get_all_actors_of_class(w, unreal.Actor):
            if a.get_attach_parent_actor() == pawn:
                attached.append(a.get_class().get_name())
    rec["attached_actors"] = attached
    if extra:
        rec.update(extra)
    log.append(rec)
    unreal.log("PLAYTEST " + json.dumps(rec))

def shot(name):
    w, pc, pawn = game()
    unreal.SystemLibrary.execute_console_command(w, f'HighResShot 1280x720 filename="{OUT}/{name}.png"')

def dragon_actor(w):
    for a in unreal.GameplayStatics.get_all_actors_with_tag(w, "ScalebornDragon"):
        return a

def tick(dt):
    st["n"] += 1
    w, pc, pawn = game()
    if not w or not pawn:
        if st["n"] > 2000:
            note("no game world / pawn"); finish()
        return
    st["t"] += 1
    t, s = st["t"], st["step"]
    if s == 0:                                   # spawn: let shaders/streaming settle
        if t == 240: note("spawned"); shot("1_spawn_scarlett")
        if t == 250: st["step"], st["t"] = 1, 0
    elif s == 1:                                 # walk toward the dragon until in range
        d = dragon_actor(w)
        v = d.get_actor_location() - pawn.get_actor_location()
        dist = math.hypot(v.x, v.y)
        if dist > 700 and t < 300:
            pawn.add_movement_input(unreal.Vector(v.x / dist, v.y / dist, 0), 1.0, False)
        elif t > 20:
            note("walked to dragon", {"distance_to_dragon": round(dist)}); shot("2_scarlett_at_dragon")
            st["step"], st["t"] = 2, 0
    elif s == 2:
        if t == 5: pc.toggle_dragon()
        if t == 90: note("toggled to dragon"); shot("3_controlling_dragon")
        if t == 95: st["step"], st["t"] = 3, 0
    elif s == 3:                                 # take off: jump, then jump again in the air
        if t in (1, 25, 26): pawn.jump()
        if t in (2, 27): pass
        if t == 3 or t == 28: pawn.stop_jumping()
        if 30 < t < 200:
            pawn.add_movement_input(pawn.get_actor_forward_vector(), 1.0, False)
        if t == 200: note("dragon after takeoff + forward"); shot("4_dragon_moving")
        if t == 205: st["step"], st["t"] = 4, 0
    elif s == 4:
        if t == 5: pc.toggle_dragon()
        if t == 150: note("toggled back to scarlett"); shot("5_back_to_scarlett")
        if t == 160: finish()

def finish():
    open(os.path.join(OUT, "playtest.json"), "w").write(json.dumps(log, indent=1))
    unreal.unregister_slate_post_tick_callback(h)
    les.editor_request_end_play()
    unreal.SystemLibrary.quit_editor()

h = unreal.register_slate_post_tick_callback(tick)
