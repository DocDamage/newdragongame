"""Fit and skin the unrigged population meshes in their original glTF coordinate space."""

from math import pi, sin

import numpy as np


# Landmarks are measured in units of mesh height, with Y up and +Z forward.
# Each arm/leg tuple gives its joint, bend, and end from root to tip.
STANDARD_ARM = ((.12, .75, .02), (.16, .59, .03), (.18, .44, .08))
STANDARD_LEG = ((.075, .47, 0), (.084, .24, .025), (.092, .065, .005))
HUMANOID = {
    "Armored_Footman": dict(arm=((.125,.78,.01),(.255,.73,.018),(.395,.65,.032))),
    "Aurelion_Winged_Saint": dict(arm=((.115,.73,.03),(.16,.60,.035),(.19,.45,.045)), head=(0,.84,.075), wings=True),
    "Dark_Knight": dict(arm=((.115,.76,0),(.232,.69,.028),(.35,.59,.075))),
    "Dragon_Shield_Knight": dict(arm=((.125,.77,0),(.165,.61,.028),(.20,.50,.10)),
                                off_arm=((.12,.76,0),(.19,.62,.02),(.267,.49,.062))),
    "Hooded_Wanderer": dict(arm=((.103,.76,0),(.142,.62,.01),(.145,.45,.03)), drape=True),
    "Ice_Sorceress": dict(arm=((.11,.71,.015),(.17,.60,.025),(.21,.49,.02)),
                          off_arm=((.11,.72,.01),(.15,.59,.07),(.19,.65,.16)), drape=True),
    "Shadow_Rogue": dict(arm=((.115,.76,.015),(.22,.66,.020),(.308,.57,.058)), drape=True),
    "Sophion_Dark_Winged_Saint": dict(arm=((.115,.73,.04),(.156,.58,.056),(.184,.44,.068)), head=(0,.84,.08), wings=True),
    "Abyss_Lord_Demon": dict(arm=((.13, .72, .04), (.16, .575, .07), (.15, .45, .13)), head=(0, .82, .045)),
    "Black_Orc": dict(arm=((.175, .77, .005), (.25, .60, .12), (.25, .55, .245)),
                      off_arm=((.175, .77, .01), (.24, .66, .13), (.13, .66, .26)),
                      leg=((.13, .45, -.04), (.18, .27, .025), (.17, .07, .02)),
                      chest=(0, .70, .015), head=(0, .83, .11)),
    "Fire_Demon_Hellhound": dict(arm=((.145, .70, .015), (.182, .51, .043), (.162, .30, .058)),
                               leg=((.094, .44, -.035), (.15, .25, .075), (.116, .069, -.04)),
                               hips=(0, .45, -.055), chest=(0, .665, -.025), head=(0, .81, .07),
                               wings=((.13, .73, -.09), (.39, .81, -.11), (.65, .60, -.08))),
    "Monkey_King": dict(arm=((.145, .64, .025), (.22, .52, .075), (.285, .51, .13)),
                        off_arm=((.14, .64, .025), (.21, .49, .064), (.235, .37, .10)),
                        leg=((.089, .395, -.025), (.116, .19, .035), (.126, .065, .035)),
                        hips=(0, .40, -.03), chest=(0, .58, .015), head=(0, .76, .073), drape=True),
    "Orc_Monster": dict(arm=((.165, .70, .01), (.24, .515, .024), (.267, .33, .10)),
                         leg=((.11, .445, -.045), (.17, .23, .025), (.175, .065, .005)),
                         hips=(0, .44, -.05), chest=(0, .66, .01), head=(0, .79, .10)),
    "Azure_Deathlord": dict(arm=((.11, .70, .025), (.16, .58, .05), (.19, .48, .065)), head=(.025, .81, .075), drape=True),
    "Azure_Iceblade_Guardian": dict(arm=((.15, .70, 0), (.19, .58, .03), (.20, .45, .075)), head=(0, .82, .065), drape=True),
    "Bloodbound_Skeleton_Berserker": dict(
        arm=((.13, .69, .015), (.19, .58, .05), (.20, .54, .13)),
        off_arm=((.13, .69, .015), (.23, .71, .07), (.23, .86, .09)),
        leg=((.10, .46, 0), (.16, .23, 0), (.21, .06, .02)), head=(0, .81, .055), drape=True),
    "Crimson_Dark_Knight": dict(arm=((.11, .76, .01), (.135, .58, .03), (.15, .43, .06)), drape=True),
    "Crouching_Goblin": dict(
        arm=((.40, .76, .06), (.64, .53, .08), (.72, .27, .20)),
        leg=((.22, .42, -.10), (.49, .35, .035), (.57, .065, -.015)),
        hips=(0, .42, -.10), chest=(0, .68, .025), head=(0, .84, .195)),
    "Goraktul_Four_Armed_Warlord": dict(
        arm=((.15, .73, .01), (.26, .69, .04), (.31, .58, .07)),
        leg=((.085, .47, 0), (.14, .25, .025), (.17, .066, .025)), head=(0, .86, .04),
        extra_arms=((.125, .60, .055), (.22, .46, .095), (.26, .32, .115))),
    "Halloween_Butcher": dict(
        arm=((.14, .73, .03), (.20, .56, .07), (.22, .48, .11)),
        off_arm=((.14, .74, .03), (.21, .56, .125), (.27, .68, .19)),
        leg=((.092, .44, -.035), (.125, .24, 0), (.14, .06, .045)), head=(0, .83, .08)),
    "Hollow_Bone_Horror": dict(
        arm=((.13, .68, .035), (.20, .48, .10), (.25, .22, .065)),
        leg=((.09, .44, -.045), (.17, .26, .055), (.18, .065, -.015)),
        hips=(0, .45, -.04), chest=(0, .65, .02), head=(0, .84, .11)),
    "Molten_Forge_Guardian": dict(
        arm=((.13, .76, .005), (.19, .61, .005), (.245, .44, .06)),
        leg=((.075, .51, 0), (.14, .26, .02), (.18, .063, -.025))),
    "Mutated_Humanoid": dict(
        arm=((.15, .73, .11), (.25, .47, .23), (.42, .09, .31)),
        leg=((.085, .49, -.15), (.17, .29, -.06), (.245, .07, -.22)),
        hips=(0, .49, -.17), chest=(0, .70, .08), head=(0, .86, .31)),
    "Shadowbane_Archon": dict(
        arm=((.12, .72, .04), (.17, .54, .07), (.16, .42, .10)), head=(0, .82, .09), wings=True, drape=True),
    "Shardbound_Wraith": dict(
        arm=((.12, .72, .04), (.17, .55, .05), (.195, .41, .06)), head=(0, .84, .06), spectral=True),
    "Skeleton_Knight": dict(
        arm=((.13, .73, .015), (.16, .57, .075), (.17, .49, .105)), head=(-.015, .86, .05)),
    "Skull_Lich_Villain": dict(
        arm=((.13, .72, .06), (.23, .72, .10), (.34, .70, .12)), head=(0, .82, .08), spectral=True, drape=True),
    "The_Wailing_Horror": dict(
        arm=((.13, .75, .025), (.22, .51, .035), (.34, .28, .08)),
        leg=((.085, .47, -.03), (.14, .23, .02), (.16, .063, 0))),
}


def humanoid(add, *, arm=STANDARD_ARM, off_arm=None, leg=STANDARD_LEG, hips=(0, .49, 0),
             chest=(0, .72, 0), head=(0, .88, .035), extra_arms=None, wings=False, drape=False, spectral=False):
    add("Hips", None, hips)
    add("Spine", "Hips", (hips[0], (hips[1] + chest[1]) * .5, (hips[2] + chest[2]) * .5))
    add("Chest", "Spine", chest)
    add("Neck", "Chest", (head[0], (head[1] + chest[1]) * .5, (head[2] + chest[2]) * .5))
    add("Head", "Neck", head, (head[0], head[1] + .065, head[2]))
    if drape:
        add("Mantle", "Chest", (0, .68, -.115), (0, .44, -.19))
        add("MantleHem", "Mantle", (0, .42, -.19), (0, .07, -.255))
    for side, sign in (("Left", 1), ("Right", -1)):
        def chain(labels, parent, points, tip):
            for label, point in zip(labels, points):
                name = f"{side}{label}"
                end = (tip[0] * sign, tip[1], tip[2]) if label == labels[-1] else None
                add(name, parent, (point[0] * sign, point[1], point[2]), end)
                parent = name

        arm_points = off_arm if off_arm and side == "Right" else arm
        x, y, z = arm_points[-1]
        end = (x + .02, y + .17, z + .025) if off_arm and side == "Right" else (x + .025, y - .105, z + .02)
        chain(("Arm", "ForeArm", "Hand"), "Chest", arm_points, end)
        if extra_arms:
            x, y, z = extra_arms[-1]
            chain(("LowerArm", "LowerForeArm", "LowerHand"), "Spine", extra_arms, (x + .04, y - .14, z + .025))
        if wings:
            root, joint, tip = wings if isinstance(wings, tuple) else ((.10, .75, -.13), (.23, .79, -.20), (.34, .69, -.30))
            chain(("Wing", "WingTip"), "Chest", (root, joint), tip)
        if spectral:
            chain(("Tendril", "TendrilTip"), "Hips", ((.06, .46, -.02), (.095, .24, -.055)), (.16, .03, -.09))
        else:
            x, y, z = leg[-1]
            chain(("UpLeg", "Leg", "Foot"), "Hips", leg, (x, max(.026, y - .037), z + .085))
    return "spectral" if spectral else "humanoid"


def quadruped(add, style):
    mounted = style == "mounted"
    if mounted:
        hips, chest, neck, head = (0, .48, -.27), (0, .52, .12), (0, .62, .26), (0, .61, .41)
        width, front, back = .078, .18, -.29
    elif style == "ox":
        hips, chest, neck, head = (0, .63, -.40), (0, .65, .20), (0, .72, .35), (0, .71, .53)
        width, front, back = .13, .24, -.42
    else:
        hips, chest, neck, head = (0, .64, -.49), (0, .66, .25), (0, .69, .45), (0, .70, .69)
        width, front, back = .13, .32, -.46
    add("Hips", None, hips)
    add("Spine", "Hips", (0, hips[1], (hips[2] + chest[2]) * .5))
    add("Chest", "Spine", chest)
    add("Neck", "Chest", neck)
    add("Head", "Neck", head, (0, head[1] - .13, head[2] + .12))
    add("Tail", "Hips", (0, hips[1], hips[2] - .13))
    add("TailTip", "Tail", (0, .25, hips[2] - .24), (0, .09, hips[2] - .22))
    for side, x in (("Left", width), ("Right", -width)):
        for prefix, parent, z in (("Front", "Chest", front), ("Rear", "Hips", back)):
            name = f"{side}{prefix}"
            add(name + "Leg", parent, (x, .45, z))
            add(name + "Shin", name + "Leg", (x, .22, z - .06 if prefix == "Front" else z + .09))
            add(name + "Paw", name + "Shin", (x, .075, z), (x, .026, z + .065))
    if mounted:
        add("RiderHips", "Spine", (0, .58, -.02))
        add("RiderSpine", "RiderHips", (0, .72, -.03))
        add("RiderHead", "RiderSpine", (0, .85, -.04), (0, .96, -.04))
        for side, sign in (("Left", 1), ("Right", -1)):
            add(side + "Arm", "RiderSpine", (.081 * sign, .775, -.025))
            add(side + "ForeArm", side + "Arm", (.122 * sign, .675, .020))
            add(side + "Hand", side + "ForeArm", (.10 * sign, .64, .12), (.095 * sign, .635, .19))
            add(side + "RiderLeg", "RiderHips", (.095 * sign, .58, -.005))
            add(side + "RiderFoot", side + "RiderLeg", (.13 * sign, .43, .04), (.13 * sign, .35, .087))
    return style


def bind_character(document, binary, name):
    """Add joint indices, four normalized skin weights, and inverse bind transforms."""
    mesh_node, = (i for i, node in enumerate(document["nodes"]) if "mesh" in node)
    node = document["nodes"][mesh_node]
    primitive, = document["meshes"][node["mesh"]]["primitives"]
    position = document["accessors"][primitive["attributes"]["POSITION"]]
    view = document["bufferViews"][position["bufferView"]]
    if position["type"] != "VEC3" or position["componentType"] != 5126 or view["buffer"] != 0:
        raise ValueError(f"Unsupported position buffer in {name}")
    points = np.ndarray((position["count"], 3), dtype="<f4", buffer=binary,
                        offset=view.get("byteOffset", 0) + position.get("byteOffset", 0),
                        strides=(view.get("byteStride", 12), 4)).copy()
    bottom = float(points[:, 1].min())
    height = float(np.ptp(points[:, 1]))
    centre = np.array([0, bottom, 0], dtype=np.float32)
    points = (points - centre) / height
    bones = {}

    def add(joint, parent, coordinates, tip=None):
        bones[joint] = parent, np.array(coordinates, dtype=np.float32), tip

    animal_styles = {"Neon_Ironfang_Tiger": "beast", "Crimson_Eyed_Hellhound": "beast", "Cinder_Hellhound": "beast",
                     "Headless_Horseman": "mounted", "Ox_With_Bells": "ox"}
    if name in animal_styles:
        style = quadruped(add, animal_styles[name])
    else:
        style = humanoid(add, **HUMANOID[name])

    segments = {}
    for joint, (parent, start, tip) in bones.items():
        if tip is not None:
            segments[joint] = (start, np.array(tip, dtype=np.float32))
            continue
        children = [point for link, point, _ in bones.values() if link == joint]
        if joint in {"Hips", "Chest", "Spine", "RiderHips", "RiderSpine"}:
            children = [point for point in children if point[1] >= start[1] and abs(point[0]) < .05]
        segments[joint] = (start, max(children, key=lambda end: np.linalg.norm(end - start)) if children else start)

    indices = np.empty((len(points), 4), dtype="<u2")
    weights = np.empty((len(points), 4), dtype="<f4")
    # Work in blocks so the two million-vertex source meshes fit comfortably in memory.
    for offset in range(0, len(points), 32768):
        block = points[offset:offset + 32768]
        distances = np.empty((len(block), len(bones)), dtype=np.float32)
        for index, (start, end) in enumerate(segments.values()):
            direction = end - start
            delta = block - start
            span = max(float(direction @ direction), 1e-8)
            t = np.clip(np.sum(delta * direction, axis=1) / span, 0, 1)
            residual = delta - t[:, None] * direction
            distances[:, index] = np.sum(residual * residual, axis=1)
        closest = np.argpartition(distances, 3, axis=1)[:, :4]
        distance = np.take_along_axis(distances, closest, axis=1)
        ranking = np.argsort(distance, axis=1)
        closest = np.take_along_axis(closest, ranking, axis=1)
        distance = np.take_along_axis(distance, ranking, axis=1)
        influence = 1.0 / np.power(distance + .0011, 2.65)
        influence /= np.sum(influence, axis=1, keepdims=True)
        influence[influence < .015] = 0
        influence /= np.sum(influence, axis=1, keepdims=True)
        indices[offset:offset + len(block)] = closest
        weights[offset:offset + len(block)] = influence
    assert np.allclose(weights.sum(axis=1), 1) and len(np.unique(indices[weights > .08])) >= 10, name

    def accessor(values, kind, component_type, target=None):
        data = values.tobytes()
        chunk = dict(buffer=0, byteOffset=len(binary), byteLength=len(data))
        if target:
            chunk["target"] = target
        binary.extend(data)
        view_index = len(document["bufferViews"])
        document["bufferViews"].append(chunk)
        index = len(document["accessors"])
        document["accessors"].append(dict(bufferView=view_index, componentType=component_type, count=len(values), type=kind))
        return index

    primitive["attributes"]["JOINTS_0"] = accessor(indices, "VEC4", 5123, 34962)
    primitive["attributes"]["WEIGHTS_0"] = accessor(weights, "VEC4", 5126, 34962)
    nodes = document["nodes"]
    joint_nodes = {}
    world_points = {joint: point * height + centre for joint, (_, point, _) in bones.items()}
    inverse_bind = np.tile(np.eye(4, dtype="<f4").flatten(), (len(bones), 1))
    for index, (joint, (parent, _, _)) in enumerate(bones.items()):
        joint_nodes[joint] = len(nodes)
        world = world_points[joint]
        inverse_bind[index, 12:15] = -world
        local = world - world_points[parent] if parent else world
        nodes.append(dict(name=joint, translation=local.tolist()))
        if parent:
            nodes[joint_nodes[parent]].setdefault("children", []).append(joint_nodes[joint])
    hips = joint_nodes["Hips"]
    root = len(nodes)
    nodes.append(dict(name=f"{name}_Root", children=[mesh_node, hips]))
    scene = document["scenes"][document.get("scene", 0)]
    scene["nodes"] = [index for index in scene["nodes"] if index != mesh_node] + [root]
    node.pop("matrix", None)
    node["skin"] = 0
    document["skins"] = [dict(name=f"{name}_Rig", joints=list(joint_nodes.values()),
                              skeleton=hips, inverseBindMatrices=accessor(inverse_bind, "MAT4", 5126))]
    return style, list(bones)


def walk_quadruped(t, mounted):
    phase = sin(t)
    pose = {"spine": (2.4*sin(2*t), 0, 3*phase), "head": (5*sin(2*t), 0, 0),
            "tail": (0, 12*phase, 0), "tailtip": (0, 15*sin(t-.7), 0)}
    for prefix, sign in (("leftfront", 1), ("rightfront", -1), ("leftrear", -1), ("rightrear", 1)):
        pose[prefix + "leg"] = (-23*phase*sign, 0, 0)
        pose[prefix + "shin"] = (30*max(0, phase*sign), 0, 0)
        pose[prefix + "paw"] = (-14*phase*sign, 0, 0)
    if mounted:
        pose["riderspine"] = (-4*sin(2*t), 0, -3*phase)
        pose["rightarm"] = (6*sin(2*t), 0, 0)
    return pose


def enemy_clips(style, bones):
    """Give the new rigs stance, locomotion, strikes, and reactions."""
    phases = [2*pi*i/16 for i in range(17)]
    if style in {"beast", "mounted"}:
        return [
            ("GatherIdle", 3.2, [{"spine": (1.5*sin(t), 0, 0), "head": (3*sin(t), 4*sin(t), 0),
                                  "tail": (0, 7*sin(t), 0), "tailtip": (0, 11*sin(t-.5), 0)} for t in phases]),
            ("GatherWalk", .84 if style == "beast" else .98, [walk_quadruped(t, style == "mounted") for t in phases]),
            ("GatherStrike", .97, [
                {}, {"chest": (12, 0, 0), "head": (-13, 0, 0), "rightfrontleg": (22, 0, 0), "rightarm": (-28, 0, 0)},
                {"chest": (17, 0, 0), "head": (-20, 0, 0), "rightfrontleg": (29, 0, 0), "rightarm": (-52, -9, 0)},
                {"chest": (-10, 0, 0), "head": (12, 0, 0), "rightfrontleg": (-28, 0, 0), "rightarm": (7, 20, 0)}, {}]),
            ("GatherReact", .32, [{}, {"spine": (10, 4, -5), "head": (12, 0, 0)}, {}]),
        ]
    idle = [{"spine": (2*sin(t), 0, 0), "head": (2*sin(t), 5*sin(t), 0),
             "leftwing": (0, 8*sin(t), 0), "rightwing": (0, -8*sin(t), 0),
             "lefttendril": (8*sin(t), 4*sin(t), 0), "righttendril": (-8*sin(t), -4*sin(t), 0),
             "mantlehem": (5*sin(t), 0, 0)} for t in phases]
    walk = [{
        "leftupleg": (-21*sin(t), 0, 0), "rightupleg": (21*sin(t), 0, 0),
        "leftleg": (27*max(0, sin(t-.5)), 0, 0), "rightleg": (27*max(0, -sin(t-.5)), 0, 0),
        "leftfoot": (-8*sin(t), 0, 0), "rightfoot": (8*sin(t), 0, 0),
        "leftarm": (11*sin(t), 0, 0), "rightarm": (-11*sin(t), 0, 0),
        "lefttendril": (19*sin(t), 6*sin(t), 0), "righttendril": (-19*sin(t), -6*sin(t), 0),
        "spine": (4, 4*sin(t), 0), "mantlehem": (7*sin(t), 0, 4*sin(t))}
        for t in phases]
    strike = [
        {}, {"spine": (-8, -17, 0), "rightarm": (-45, -13, -16), "rightforearm": (-35, 0, 0), "rightlowerarm": (-34, 12, 0)},
        {"spine": (-9, -20, 0), "rightarm": (-64, -20, -22), "rightforearm": (-41, 0, 0), "rightlowerarm": (-50, 17, 0)},
        {"spine": (11, 24, 0), "rightarm": (-15, 27, 15), "rightforearm": (-8, 0, 0), "rightlowerarm": (-10, -22, 0)}, {}]
    if style == "spectral":
        strike = [
            {}, {"spine": (-9, 0, 0), "leftarm": (-24, 12, 14), "rightarm": (-24, -12, -14)},
            {"spine": (-11, 0, 0), "leftarm": (-40, 14, 18), "rightarm": (-40, -14, -18)},
            {"spine": (13, 0, 0), "leftarm": (-18, -19, 8), "rightarm": (-18, 19, -8),
             "lefttendril": (-17, 0, 0), "righttendril": (-17, 0, 0)}, {}]
    if "RightLowerArm" in bones:
        strike[2].update({"leftarm": (-38, 18, 18), "leftlowerarm": (-37, -10, 0)})
        strike[3].update({"leftarm": (-18, -21, -12), "leftlowerarm": (-10, 19, 0)})
    return [
        ("GatherIdle", 3.1, idle),
        ("GatherWalk", 1.04, walk),
        ("GatherStrike", 1.0, strike),
        ("GatherReact", .32, [{}, {"spine": (-12, 9, 4), "head": (7, -6, 0), "leftarm": (-11, 0, 0)}, {}]),
    ]
