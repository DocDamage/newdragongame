"""Bake Scarlett's chain-knife moves with timed casts, sweeps and recoveries."""

import json
import os
from pathlib import Path
import runpy

TOOLS = runpy.run_path(str(Path(__file__).with_name("build_dual_wield.py")))
PACK = "ChainKnives"
IDLE = (17, 22, -25, 30, -28, 20)
RUN = (8, 23, -29, 31, -42, 15)
COIL = (9, 6, -18, -48, 28, 51)
GUARD = (32, -9, 4, -34, 38, 48)
EXTEND = (45, 20, -3, 29, 6, 7)
OUTSIDE = (9, 44, 3, 78, 12, 27)
HIGH = (7, 18, 34, 38, 55, 8)
LOW = (23, 26, -37, 41, -57, -5)
ACROSS = (36, -27, -1, -62, 2, -33)
REEL = (11, 22, 15, 62, 34, 44)
CUTS = {
    "arc": (OUTSIDE, EXTEND, ACROSS, .64),
    "reverse": (ACROSS, EXTEND, OUTSIDE, .66),
    "rise": (LOW, EXTEND, HIGH, .72),
    "cast": (COIL, (53, 5, -1, 3, -4, 0), REEL, .76),
    "overhead": (HIGH, (46, 16, -7, 12, -16, 7), LOW, .96),
    "low": (OUTSIDE, LOW, ACROSS, .82),
    "orbit": ((1, 40, 24, 115, 22, 16), EXTEND, (4, -36, 19, -108, 31, -29), 1.08),
}

CHAINS = {
    "Center": ("R arc 1", "L reverse 2", "R rise 3", "L cast 5", "R overhead 4 arc",
               "L low 6 reverse", "R reverse 2 rise", "L orbit 4 overhead"),
    "Forward": ("R cast 5", "L arc 2", "R rise 1 reverse", "L overhead 4 arc", "R cast 5 cast"),
    "Back": ("L reverse 2", "R low 4", "L cast 5", "R rise 3 arc", "L orbit 6 reverse"),
    "Right": ("R arc 3", "L reverse 2", "R low 4", "L rise 1 arc", "R orbit 6 reverse"),
    "Left": ("L arc 2", "R reverse 3", "L low 4", "R rise 1 arc", "L orbit 6 reverse"),
}

SPECIALS = {
    "HeavyCenter": "R overhead 4 reverse", "HeavyForward": "L cast 5 overhead",
    "HeavyBack": "R low 2 cast", "HeavyRight": "R orbit 3 low", "HeavyLeft": "L orbit 2 low",
    "DashCast": "R cast 5 reverse", "ParryCounter": "L reverse 2 cast",
    "SpiralFinisher": "R orbit 6 orbit", "RisingCross": "R rise 3 arc", "ReapingCircle": "L low 6 reverse",
    "AirSlash": "R arc 1", "AirSweep": "L reverse 2 low", "AirCross": "L orbit 3 arc",
    "AirDive": "R overhead 4 cast",
}


def add_strike(bake, name, description):
    hand, first, donor, *offhand = description.split()
    heavy = name.startswith("Heavy") or name == "SpiralFinisher"
    start, end = (.41, .64) if heavy else (.34, .58)
    windup, contact, follow, duration = CUTS[first]
    primary = TOOLS["swing"](IDLE, windup, contact, follow, impact=start)
    if offhand:
        windup, contact, follow, _ = CUTS[offhand[0]]
        support = TOOLS["swing"](GUARD, windup, contact, follow, impact=end, end=IDLE)
        duration = max(duration + .16, .88)
    else:
        support = ((0, IDLE), (start, GUARD), (.70, COIL), (1, IDLE))
    pose = TOOLS["motion"](primary, support) if hand == "R" else TOOLS["motion"](support, primary)
    if name.startswith("Air"):
        source = TOOLS["SWORDS"] + "Anim_Jump_Loop"
        duration = min(duration, .88)
    else:
        source = TOOLS["SWORDS"] + f"Anim_Attack_{int(donor):02}"
    bake.add(PACK, name, source, pose, duration, clip_range=(.08, .86))


def add_chain_knives(bake):
    TOOLS["add_movement"](bake, PACK, IDLE, RUN)
    TOOLS["add_equipment"](bake, PACK, IDLE)
    for direction, attacks in CHAINS.items():
        for index, attack in enumerate(attacks, 1):
            add_strike(bake, f"{direction}{index}", attack)
    for name, attack in SPECIALS.items():
        add_strike(bake, name, attack)
    for name, right, left, duration in (
        ("GuardStart", GUARD, GUARD, .34), ("GuardLoop", GUARD, GUARD, 1.12),
        ("GuardHit", REEL, REEL, .46), ("GuardHitLeft", GUARD, OUTSIDE, .49),
        ("GuardHitRight", OUTSIDE, GUARD, .49), ("Parry", HIGH, ACROSS, .51),
    ):
        ready = TOOLS["motion"](
            TOOLS["pulse"](IDLE if name == "GuardStart" else GUARD, GUARD, right, .34, .77),
            TOOLS["pulse"](IDLE if name == "GuardStart" else GUARD, GUARD, left, .38, .80))
        bake.add(PACK, name, TOOLS["GASP"] + "Idle", ready, duration)
    add_grapples(bake)


def add_grapples(bake):
    launch = (53, 7, -2, 2, 6, 0)
    haul = (15, 17, 5, 33, 29, 24)
    hooked = (34, 12, 1, 13, 7, 29)

    def pose(*keys):
        return tuple(keys)

    def add(name, duration, right, left, source="Idle", sword=False, segment=(0., 1.)):
        donor = TOOLS["SWORDS"] + source if sword else TOOLS["GASP"] + source
        bake.add(PACK, f"Grapple{name}", donor, TOOLS["motion"](right, left), duration, clip_range=segment)

    add("Cast", .55, pose((0, IDLE), (.24, COIL), (.55, EXTEND), (.80, launch), (1, launch)),
        pose((0, IDLE), (.32, GUARD), (.70, OUTSIDE), (1, GUARD)), "Anim_Attack_05", True, (.05, .36))
    add("Miss", .39, pose((0, launch), (.32, REEL), (.65, COIL), (1, IDLE)),
        pose((0, GUARD), (.48, OUTSIDE), (1, IDLE)))
    add("Pull", .76, pose((0, launch), (.14, launch), (.47, haul), (.72, COIL), (1, hooked)),
        pose((0, GUARD), (.28, OUTSIDE), (.52, REEL), (1, GUARD)), "WalkStartBack", segment=(.02, .53))
    add("Hold", 1.50, pose((0, hooked), (.50, (32, 14, 2, 10, 9, 25)), (1, hooked)),
        pose((0, GUARD), (.55, (30, -10, 7, -29, 33, 45)), (1, GUARD)))
    add("Slam", 1.05, pose((0, hooked), (.26, REEL), (.48, HIGH), (.79, LOW), (1, IDLE)),
        pose((0, GUARD), (.36, HIGH), (.76, LOW), (1, IDLE)), "Anim_Attack_04", True, (.12, .94))
    for name, windup, out, donor in (
        ("Throw", REEL, launch, 5),
        ("ThrowLeft", OUTSIDE, ACROSS, 2),
        ("ThrowRight", ACROSS, OUTSIDE, 3),
    ):
        add(name, 1.12, pose((0, hooked), (.29, windup), (.55, out), (.79, REEL), (1, IDLE)),
            pose((0, GUARD), (.32, COIL), (.58, HIGH if name == "Throw" else OUTSIDE),
                 (.78, LOW), (1, IDLE)), f"Anim_Attack_{donor:02}", True, (.08, .94))
    add("Release", .52, pose((0, hooked), (.29, OUTSIDE), (.6, COIL), (1, IDLE)),
        pose((0, GUARD), (.37, LOW), (1, IDLE)))

    for name, donor, duration, segment in (
        ("Pull", "Hit_Reactions/Big_Body_Blow", .76, (.04, .59)),
        ("Hold", "Paired_Actions/Hostage_Situation_Idle_Hostage", 1.50, (.13, .72)),
        ("Slam", "Hit_Reactions/Sweep_Fall", 1.05, (.04, .85)),
        ("Throw", "Hit_Reactions/Getting_Thrown", 1.12, (.04, .91)),
        ("Release", "Hit_Reactions/Getting_Up", .52, (.76, .99)),
    ):
        bake.add(PACK, f"Victim{name}", f"Mixamo/{donor}", None, duration, clip_range=segment, preserve_arms=True)


def bake_regional_reactions():
    population = runpy.run_path(str(Path(__file__).with_name("build_population_animations.py")))
    project = population["PROJECT"]
    assets = population["ASSETS"]
    enemy_root = f"{population['ROOT']}/Enemies"
    unbalance = {"hips": (10, 0, -8, -.04), "spine": (32, 5, 0), "head": (-16, 5, 1),
                 "leftarm": (-45, 14, -18), "rightarm": (-62, -5, 14), "rightforearm": (-37, 4, 0),
                 "leftupleg": (-30, 4, 1), "rightupleg": (28, 0, 0), "leftleg": (35, 0, 0)}
    bound = {"hips": (8, 0, 4, -.07), "spine": (23, 8, 4), "head": (-8, -11, 5),
             "leftarm": (-28, -7, -19), "rightarm": (-39, 9, 16), "leftforearm": (-42, 0, 0),
             "rightforearm": (-48, 0, 0), "leftupleg": (-19, 0, 5), "rightupleg": (-12, 0, -9)}
    lifted = {"hips": (-17, 16, -13), "spine": (-24, 17, 5), "head": (11, -18, 5),
              "leftarm": (-78, 22, -24), "rightarm": (-96, -17, 25),
              "leftupleg": (-28, 0, 14), "rightupleg": (-61, 1, -12), "leftleg": (44, 0, 2), "rightleg": (60, 0, 2)}
    crumple = {"hips": (19, -3, 82, -.37), "spine": (25, 9, 11), "head": (-22, 10, 2),
               "leftarm": (-64, 7, -16), "rightarm": (-25, 10, 28), "rightupleg": (-40, 0, 5),
               "leftleg": (50, 0, 8), "rightleg": (67, 0, 6)}
    tumble = {"hips": (-19, 44, 71, -.21), "spine": (-18, 26, -19), "head": (33, -13, -5),
              "leftarm": (-103, 29, 25), "rightarm": (-88, -27, 29),
              "leftupleg": (-55, 14, 5), "rightupleg": (45, -12, -11), "leftleg": (73, 0, 6)}
    reactions = {
        "Pull": (.76, [{}, unbalance, bound, unbalance, bound]),
        "Hold": (1.50, [bound, unbalance, bound, unbalance, bound]),
        "Slam": (1.05, [bound, unbalance, lifted, lifted, crumple, crumple]),
        "Throw": (1.12, [bound, unbalance, lifted, tumble, crumple, crumple]),
        "Release": (.52, [bound, unbalance, {}, {}]),
    }
    aliases = {
        "hips": ("pelvis",), "spine": ("spine01", "spine1"),
        "leftarm": ("upperarml", "arml"), "rightarm": ("upperarmr", "armr"),
        "leftforearm": ("leftlowerarm", "lowerarml"), "rightforearm": ("rightlowerarm", "lowerarmr"),
        "leftupleg": ("leftthigh", "thighl"), "rightupleg": ("rightthigh", "thighr"),
        "leftleg": ("leftshin", "calfl"), "rightleg": ("rightshin", "calfr"),
    }
    finished = {}
    for path in sorted(assets.list_assets(enemy_root, recursive=True)):
        if not path.endswith("/SK_Model.SK_Model"):
            continue
        folder = path.rsplit("/", 1)[0]
        name = folder.rsplit("/", 1)[-1]
        if "Giant" in name or name in {
            "Neon_Ironfang_Tiger", "Headless_Horseman", "Minotaur_Rigged", "Goraktul_Four_Armed_Warlord"
        }:
            continue
        mesh = assets.load_asset(path)
        idle = assets.load_asset(f"{folder}/A_GatherIdle")
        if not mesh or not idle:
            continue
        rig = population["Rig"](mesh, idle)
        for name_key, equivalents in aliases.items():
            if name_key not in rig.bones:
                bone = next((rig.bones[key] for key in equivalents if key in rig.bones), None)
                if bone:
                    rig.bones[name_key] = bone
        if not {"hips", "leftarm", "rightarm", "leftupleg", "rightupleg"} <= rig.bones.keys():
            continue
        finished[name] = {reaction: population["bake"](folder, rig, "Chain" + reaction, *data)
                          for reaction, data in reactions.items()}
    if not finished:
        raise RuntimeError("No compatible regional enemy rigs for chain reactions")
    (project / "Saved/chain_grapple_enemy_animations.json").write_text(json.dumps(finished, indent=2), encoding="utf-8")


if __name__ == "__main__":
    baker = TOOLS["Bake"]()
    if os.environ.get("SCALEBORN_CHAIN_GRAPPLES_ONLY") == "1":
        add_grapples(baker)
    else:
        add_chain_knives(baker)
    baker.register(merge=True)
    bake_regional_reactions()
