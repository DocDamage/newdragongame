"""Play-test the dragon's action clips in PIE on LV_PirateBeach.

Run with the full editor:  UnrealEditor.exe Scaleborn.uproject -ExecCmds="py <path-without-spaces>/test_dragon_actions.py"

1. Walk Scarlett to the dragon and mount it (checks the dragon crouches for her).
2. Every clip id the action component knows: play it, check it holds the anim blueprint's slot.
3. The keys on the ground (bite, claws, tail, stomp, buffet, fire, fireball, roar, taunt, shield, dodge, pounce, leap,
   stalk, back up, bow, nuzzle, happy, eat, lie down) through the real input pipeline (SimulateKey).
4. Hits from each side, a stagger, a knockdown (and getting up), death and the revive.
5. Take off and the keys in the air (roar, fireball, claw, evade), boost and air brake.
Writes Saved/Review/actions/action_playtest.json (+ a few screenshots) and quits.
"""
import unreal, json, math, os

OUT = r"F:/dev/Scaleborn - Dragon Rider Game/ScalebornUnreal/Saved/Review/actions"
os.makedirs(OUT, exist_ok=True)
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
ues = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem)
les.load_level("/Game/Maps/PirateBeach/LV_PirateBeach")
les.editor_request_begin_play()
log = {"steps": [], "clips": {}, "keys": {}, "health": {}, "air": {}, "errors": []}
st = {"n": 0, "phase": "spawn", "t": 0, "queue": [], "item": None, "seen": set()}

def game():
    w = ues.get_game_world()
    if not w:
        return None, None, None
    pc = unreal.GameplayStatics.get_player_controller(w, 0)
    return w, pc, (pc.get_controlled_pawn() if pc else None)

def dragon(w):
    for a in unreal.GameplayStatics.get_all_actors_with_tag(w, "ScalebornDragon"):
        return a

def actions(w):
    d = dragon(w)
    return d.get_component_by_class(unreal.ScalebornDragonActionComponent) if d else None

def note(tag, **extra):
    w, pc, pawn = game()
    d = dragon(w)
    a = actions(w)
    rec = {"step": tag, "controlling_dragon": bool(pc and pc.is_controlling_dragon())}
    if a:
        rec["action"] = str(a.get_current_action()); rec["health"] = round(a.get_health())
    if d:
        mv = d.get_component_by_class(unreal.CharacterMovementComponent)
        rec["dragon_mode"] = str(mv.movement_mode)
        mesh = d.get_component_by_class(unreal.SkeletalMeshComponent)
        ai = mesh.get_anim_instance() if mesh else None
        rec["anim_class"] = ai.get_class().get_name() if ai else None
        if ai and isinstance(ai, unreal.ScalebornDragonAnimInstance):
            rec["layers"] = {k: round(ai.get_editor_property(k), 2) for k in ("breathe_alpha", "wing_fold_alpha", "look_alpha", "look_yaw")}
    rec.update(extra)
    log["steps"].append(rec)
    unreal.log("DRAGONTEST " + json.dumps(rec))

def shot(name):
    w, pc, pawn = game()
    unreal.SystemLibrary.execute_console_command(w, f'HighResShot 960x540 filename="{OUT}/shot_{name}.png"')

def key(pc, name, down):
    for k in (["LeftControl", "S"] if name == "CtrlS" else [name]):
        pc.simulate_key(k, down)

def finish():
    open(os.path.join(OUT, "action_playtest.json"), "w").write(json.dumps(log, indent=1, default=str))
    unreal.unregister_slate_post_tick_callback(h)
    les.editor_request_end_play()
    unreal.SystemLibrary.quit_editor()

# key tests: (key, hold frames, clips that count as a pass, label)
GROUND_KEYS = [
    ("Z", 2, ["Bite_Fast"], "bite tap"), ("Z", 20, ["Bite_Heavy"], "bite hold"),
    ("J", 2, ["Claw_Swipe_L", "Claw_Swipe_R"], "claw"), ("J", 2, ["Claw_Swipe_L", "Claw_Swipe_R"], "claw again"),
    ("K", 2, ["Tail_Whip"], "tail whip"), ("LeftBracket", 2, ["Stomp"], "stomp"), ("RightBracket", 2, ["Wing_Buffet"], "wing buffet"),
    ("N", 2, ["Fireball"], "fireball"), ("G", 110, ["Fire_Start", "Fire_Loop", "Fire_End"], "fire breath"),
    ("Y", 2, ["Roar"], "roar"), ("Y", 40, ["Roar_Rage"], "rage roar"), ("U", 2, ["Taunt"], "taunt"),
    ("I", 60, ["Wing_Shield"], "wing shield"), ("O", 2, ["Dodge_L", "Dodge_R"], "dodge"), ("P", 2, ["Pounce_Pin"], "pounce"),
    ("L", 2, ["Leap"], "leap"), ("LeftControl", 60, ["Stalk"], "stalk"), ("CtrlS", 60, ["Walk_Back"], "back up"),
    ("Comma", 2, ["Bow"], "bow"), ("Period", 2, ["Nuzzle"], "nuzzle"), ("Slash", 2, ["Happy"], "happy"),
    ("Apostrophe", 2, ["Eat", "Drink"], "eat / drink"), ("M", 2, ["Lie_Down", "Rest_WithRider"], "lie down"),
    ("M", 2, ["Get_Up"], "wake up"),
]
AIR_KEYS = [
    ("Y", 2, ["Hover_Roar"], "hover roar"), ("N", 2, ["Hover_Fireball"], "air fireball"), ("J", 2, ["Hover_Claw"], "hover claw"),
    ("O", 2, ["Fly_Evade_L", "Fly_Evade_R"], "evade"),
]
HITS = [(60, 0, ["Hit_Front"]), (60, -90, ["Hit_Left"]), (60, 90, ["Hit_Right"]), (20, 0, []), (180, 0, ["Stagger"]),
        (320, 0, ["Knockdown", "Get_Up"]), (2000, 0, ["Death"])]

def run_key_queue(w, pc, items, store, t):
    """One key test at a time: press, hold, release, then watch the action id for up to 4 s."""
    a = actions(w)
    if st["item"] is None:
        if not items:
            return True
        st["item"] = items.pop(0); st["t0"] = t; st["seen"] = set()
        if st["item"][3] != "wake up":
            a.stop_action(0.1)
    k, hold, want, label = st["item"]
    dt = t - st["t0"]
    if dt == 6: key(pc, k, True)
    if dt == 6 + hold: key(pc, k, False)
    if dt > 6:
        st["seen"].add(str(a.get_current_action()))
    if dt == 6 + hold + 4 and label in ("wing shield", "fire breath", "lie down", "bow"):
        shot(label.replace(" ", "_"))
    done = dt > 6 + hold + 120 or (dt > 6 + hold + 10 and str(a.get_current_action()) == "None")
    if done:
        seen = sorted(s for s in st["seen"] if s != "None")
        store[label] = {"key": k, "want": want, "seen": seen, "ok": any(x in seen for x in want)}
        st["item"] = None
    return False

def tick(dt):
    st["n"] += 1
    w, pc, pawn = game()
    if not w or not pawn:
        if st["n"] > 3000:
            log["errors"].append("no game world"); finish()
        return
    st["t"] += 1
    t, ph = st["t"], st["phase"]
    try:
        if ph == "spawn":
            if t == 240:
                note("spawned"); st["phase"], st["t"] = "walk", 0
        elif ph == "walk":
            d = dragon(w)
            v = d.get_actor_location() - pawn.get_actor_location()
            dist = math.hypot(v.x, v.y)
            if dist > 700 and t < 400:
                pawn.add_movement_input(unreal.Vector(v.x / dist, v.y / dist, 0), 1.0, False)
            elif t > 20:
                st["phase"], st["t"] = "mount", 0
        elif ph == "mount":
            if t == 5: pc.toggle_dragon()
            if 6 <= t <= 30:
                a = actions(w)
                if a and str(a.get_current_action()) == "MountCrouch":
                    log["mount_crouch"] = True
            if pc.is_controlling_dragon() and t > 30:
                note("mounted", mount_crouch=log.get("mount_crouch", False))
                a = actions(w)
                st["queue"] = sorted(str(c) for c in a.get_clip_ids())
                st["phase"], st["t"] = "clips", 0
            if t > 900:
                log["errors"].append("mount did not finish"); st["phase"], st["t"] = "clips", 0
                st["queue"] = sorted(str(c) for c in actions(w).get_clip_ids())
        elif ph == "clips":
            a = actions(w)
            if st["item"] is None:
                if not st["queue"]:
                    a.stop_action(0.1); note("all clips played"); st["phase"], st["t"] = "keys", 0
                    return
                st["item"] = st["queue"].pop(0); st["t0"] = t
                a.stop_action(0.05)
            dtc = t - st["t0"]
            if dtc == 2:
                pc.dragon_action(st["item"])
            if dtc == 6:
                cur = str(a.get_current_action())
                log["clips"][st["item"]] = {"playing": cur, "owns_slot": a.owns_slot(), "ok": cur == st["item"] and a.owns_slot()}
                if st["item"] in ("Wing_Shield", "Bow", "Perch", "Pounce_Pin", "Climb_Up", "Fly_HardTurn_L", "Swim_Surface", "Scratch"):
                    pass
            if dtc == 30 and st["item"] in ("Wing_Shield", "Bow", "Scratch", "Fly_Tumble", "Shake_Off", "Nuzzle"):
                shot("clip_" + st["item"])
            if dtc == 34:
                st["item"] = None
                a.stop_action(0.05)
                # a death clip downs nothing (it's a test play), but make sure nothing is left holding
        elif ph == "keys":
            if t < 30:
                return
            if not st["queue"] and st["item"] is None and t == 30:
                st["queue"] = list(GROUND_KEYS)
            if run_key_queue(w, pc, st["queue"], log["keys"], t):
                note("ground keys done"); st["phase"], st["t"] = "hits", 0
        elif ph == "hits":
            a = actions(w)
            if st["item"] is None:
                if not HITS:
                    st["phase"], st["t"] = "revive", 0
                    return
                st["item"] = HITS.pop(0); st["t0"] = t; st["seen"] = set()
                a.stop_action(0.1)
            amt, ang, want = st["item"]
            dth = t - st["t0"]
            if dth == 10:
                st["hp0"] = a.get_health(); pc.dragon_hit(amt, ang)
            if dth > 10:
                st["seen"].add(str(a.get_current_action()))
            limit = 300 if amt >= 300 else 90
            if dth > limit:
                seen = sorted(s for s in st["seen"] if s != "None")
                log["health"]["%d@%d" % (amt, ang)] = {"want": want, "seen": seen, "health_before": round(st["hp0"]),
                                                       "health_after": round(a.get_health()), "downed": a.is_downed(),
                                                       "ok": (not want and not seen) or all(x in seen for x in want)}
                st["item"] = None
        elif ph == "revive":
            a = actions(w)
            if t == 1: st["seen"] = set()
            st["seen"].add(str(a.get_current_action()))
            if not a.is_downed() and t > 30:
                log["health"]["revive"] = {"after_frames": t, "health": round(a.get_health()), "seen": sorted(st["seen"]), "ok": "Get_Up" in st["seen"]}
                st["phase"], st["t"] = "air", 0
            if t > 900:
                log["health"]["revive"] = {"ok": False, "seen": sorted(st["seen"])}
                st["phase"], st["t"] = "air", 0
        elif ph == "air":
            d = dragon(w)
            mv = d.get_component_by_class(unreal.CharacterMovementComponent)
            if t == 60:
                actions(w).stop_action(0.1); log["air"]["takeoff"] = pc.take_off()
            if 60 < t < 260:
                d.add_movement_input(unreal.Vector(0, 0, 1), 1.0, False)
            if t == 260:
                note("airborne")
                log["air"]["flying"] = str(mv.movement_mode)
                st["queue"] = list(AIR_KEYS)
            if t > 260:
                d.add_movement_input(unreal.Vector(0, 0, 0.3), 1.0, False)
                if run_key_queue(w, pc, st["queue"], log["air"], t):
                    st["phase"], st["t"] = "boost", 0
        elif ph == "boost":
            d = dragon(w)
            mv = d.get_component_by_class(unreal.CharacterMovementComponent)
            d.add_movement_input(d.get_actor_forward_vector(), 1.0, False)
            fl = d.get_component_by_class(unreal.ScalebornFlightAnimComponent)
            if t == 5: key(pc, "LeftShift", True)
            if t == 150:
                log["air"]["boost"] = {"speed": round(mv.velocity.length()), "max_fly": round(mv.max_fly_speed), "clip": fl.get_active_clip()}
                key(pc, "LeftShift", False); shot("boost")
            if t == 160: key(pc, "Tab", True)
            if t == 260:
                log["air"]["brake"] = {"speed": round(mv.velocity.length()), "max_fly": round(mv.max_fly_speed), "clip": fl.get_active_clip()}
                key(pc, "Tab", False)
            if t == 300:
                note("done"); finish()
    except Exception as e:
        log["errors"].append("%s: %r" % (ph, e))
        unreal.log_error("DRAGONTEST error in %s: %r" % (ph, e))
        if len(log["errors"]) > 20:
            finish()

h = unreal.register_slate_post_tick_callback(tick)
