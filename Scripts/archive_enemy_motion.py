"""Enemy poses specific to the archive's weapons, wing rig, and quadrupeds."""

from math import pi, sin

HOUNDS = {"Crimson_Eyed_Hellhound", "Cinder_Hellhound"}
QUICK = HOUNDS | {"Orc_Raider", "Orc_Wieh"}
MYSTIC = {"Monkey_King", "Fire_Demon_Hellhound"}

# The population controller expects locomotion, attack phases, reactions, and recoveries.
COMBAT_CLIPS = ("Idle", "Walk", "Run", "Alert", "Strike", "AltStrike", "FollowUp", "Recover", "React",
                "ReactSide", "Fall", "Guard", "Threaten", "PowerStrike", "EvadeLeft", "EvadeRight",
                "ReactLeft", "FallBack")
POSE_REFINEMENTS = {"Black_Orc", "Orc_Brute", "Orc_Jil"}


def sequence(duration, anticipate, strike, recover):
    return duration, [{}, anticipate, anticipate, strike, recover]


def refine_grip_poses(name, clips):
    """Keep Black Orc's support hand on the shaft and lower the T-pose shoulders."""
    if name not in POSE_REFINEMENTS:
        return set()
    phases = [2 * pi * i / 16 for i in range(17)]
    clips['Idle'] = (3.1, [{'spine': (1.6 * sin(t), 1.2 * sin(t), 0),
                          'head': (1.2 * sin(t), 3 * sin(t), 0)} for t in phases])
    if name == 'Black_Orc':
        clips['Walk'] = (1.07, [
            {'leftupleg': (-22 * sin(t), 0, 0), 'rightupleg': (22 * sin(t), 0, 0),
             'leftleg': (26 * max(0, sin(t - .5)), 0, 0), 'rightleg': (26 * max(0, -sin(t - .5)), 0, 0),
             'leftfoot': (-9 * sin(t), 0, 0), 'rightfoot': (9 * sin(t), 0, 0),
             'spine': (3, 5 * sin(t), 2 * sin(t))} for t in phases])
        clips['React'] = (.42, [{}, {'spine': (-13, 10, -5), 'head': (7, -7, 0)}, {}])
        # The weapon and both wrists share the chest's motion. Independent arm swing breaks the support grip.
        relaxed = {f'{side}{bone}': (0, 0, 0) for side in ('left', 'right') for bone in ('arm', 'forearm', 'hand')}
        for label, (duration, poses) in clips.items():
            clips[label] = duration, [frame | relaxed for frame in poses]
        return set(clips)

    ready = {'spine': (-8, -21, 2), 'rightarm': (-52, -11, -15), 'rightforearm': (-35, 0, 0)}
    hit = {'spine': (15, 23, -5), 'rightarm': (-13, 26, 15), 'rightforearm': (-8, 8, 0)}
    clips['Strike'] = sequence(1.04, ready, hit, {})
    lower = 49 if name == 'Orc_Brute' else 55
    for label, (duration, poses) in clips.items():
        adjusted = []
        for frame in poses:
            pose = frame.copy()
            for arm, sign in (('leftarm', -1), ('rightarm', 1)):
                pitch, yaw, roll = pose.get(arm, (0, 0, 0))
                pose[arm] = pitch, yaw, roll + sign * lower
            adjusted.append(pose)
        clips[label] = duration, adjusted
    return {'Idle', 'Strike'}


def signature_clips(name):
    if name in HOUNDS:
        crouch = {"hips": (7, 0, 0, -.034), "chest": (15, 0, 0), "neck": (-12, 0, 0),
                  "leftfrontshin": (24, 0, 0), "rightfrontshin": (22, 0, 0), "tail": (10, 9, 0)}
        bite = {"chest": (-12, 0, 0), "neck": (23, 0, 0), "head": (13, 0, 0),
                "rightfrontleg": (-33, 0, 0), "leftfrontleg": (-16, 0, 0), "tail": (-12, -10, 0)}
        pounce = {"hips": (-6, 0, 0, .06), "chest": (-14, 0, 0), "head": (17, 0, 0),
                  "leftfrontleg": (-42, 0, -8), "rightfrontleg": (-39, 0, 6), "tail": (-15, 0, 0)}
        rake = {"chest": (-3, -20, 9), "head": (10, 12, 0), "leftfrontleg": (-37, 16, -12),
                "rightfrontshin": (22, 0, 0), "tail": (0, 29, 0)}
        return {
            "Strike": sequence(.82, crouch, bite, {}),
            "AltStrike": sequence(.93, crouch, rake, {}),
            "PowerStrike": sequence(1.25, crouch, pounce if name == "Cinder_Hellhound" else bite | pounce, {}),
        }
    if name == "Fire_Demon_Hellhound":
        spread = {"spine": (-8, 0, 0), "head": (-10, 0, 0), "rightarm": (-29, 18, 10),
                  "leftarm": (-29, -18, -10), "leftwing": (4, -32, 14), "rightwing": (-4, 32, -14),
                  "leftwingtip": (0, -19, 6), "rightwingtip": (0, 19, -6)}
        rake = {"spine": (21, -19, 4), "head": (9, 0, 0), "rightarm": (-51, -17, -11),
                "rightforearm": (-9, 0, 7), "leftwing": (-6, 34, -17), "rightwing": (6, -34, 17)}
        blast = rake | {"leftarm": (-64, 0, -15), "rightarm": (-64, 0, 15), "hips": (0, 0, 0, .065),
                        "leftwingtip": (0, 32, -9), "rightwingtip": (0, -32, 9)}
        return {"Alert": (.85, [{}, spread, {}]), "Threaten": (1.3, [{}, spread, spread, {}]),
                "Strike": sequence(1.05, spread, rake, {}), "PowerStrike": sequence(1.46, spread, blast, {})}
    if name == "Monkey_King":
        chamber = {"hips": (0, 11, 5, -.034), "spine": (-8, 24, 4), "leftarm": (-25, -33, 19),
                   "leftforearm": (-38, 0, 0), "rightarm": (-14, 24, -20), "mantlehem": (8, 11, 5)}
        sweep = {"hips": (4, -21, -8, -.027), "spine": (14, -36, -3), "leftarm": (-56, 29, -11),
                 "leftforearm": (-10, 0, 0), "leftleg": (18, 0, 0), "mantlehem": (-8, -22, 2)}
        slam = {"hips": (13, 0, 0, -.056), "spine": (28, -4, 0), "leftarm": (-53, 8, -20),
                "leftforearm": (-12, 0, 0), "rightarm": (-25, -10, 12), "mantle": (14, 0, 0)}
        return {"Strike": sequence(.94, chamber, sweep, {}), "AltStrike": sequence(1.05, sweep, slam, {}),
                "PowerStrike": sequence(1.42, chamber | {"leftarm": (-79, -4, 9)}, slam, {})}
    if name == "Black_Orc":
        lift = {"spine": (-14, 18, -5), "rightarm": (-41, 11, -6), "rightforearm": (-17, 0, 0),
                "leftarm": (-41, 7, -6), "leftforearm": (-17, 0, 0), "head": (-3, 0, 0)}
        chop = {"hips": (7, -4, 0, -.049), "spine": (21, -19, 0), "rightarm": (13, -8, 9),
                "leftarm": (13, -8, 9), "head": (8, 2, 0), "leftleg": (19, 0, 0)}
        return {"Strike": sequence(1.1, lift, chop, {}), "PowerStrike": sequence(1.5, lift, chop | {"spine": (32, -23, 3)}, {})}
    if name == "Orc_Monster":
        cock = {"spine": (-7, -28, -8), "rightarm": (-56, -26, -13), "rightforearm": (-34, 0, 0),
                "leftarm": (-17, 15, 6), "head": (-7, 19, 0)}
        slash = {"hips": (3, 18, 0, -.023), "spine": (13, 34, 8), "rightarm": (-28, 29, 12),
                 "rightforearm": (-11, 0, 0), "head": (9, -16, 0)}
        return {"Strike": sequence(1.03, cock, slash, {}), "AltStrike": sequence(1.1, slash, cock, {}),
                "PowerStrike": sequence(1.48, cock | {"rightarm": (-82, -29, -14)}, slash, {})}
    return {}
