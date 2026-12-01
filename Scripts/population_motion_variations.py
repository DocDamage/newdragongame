"""Additional role-aware poses for the population animation bake."""


def resident_variations(name, guard, scholar):
    if name == "Ox_With_Bells":
        return {
            "Notice": (.95, [{}, {"neck": (-17, -4, 0), "head": (6, -16, 3)}, {"head": (1, 8, 0)}, {}]),
            "Signal": (1.63, [{}, {"neck": (-9, 14, 0), "head": (11, -15, 7), "tail": (0, 21, 0)},
                              {"neck": (13, -9, 0), "head": (-13, 13, -5), "leftfrontleg": (-11, 0, 0)}, {}]),
            "Farewell": (1.3, [{}, {"head": (-9, 22, 4), "tail": (-5, -24, 0)},
                               {"neck": (13, -5, 0), "tailtip": (0, -21, 0)}, {}]),
            "Startled": (.78, [{}, {"chest": (6, 0, 5), "neck": (-22, -10, 0), "head": (-9, 8, -6)},
                               {"head": (17, -10, 2), "rightfrontleg": (9, 0, 0)}, {}]),
            "Stretch": (2.6, [{}, {"chest": (7, 2, 0), "neck": (13, 0, 0), "head": (19, -6, 0)},
                              {"chest": (-4, -2, 0), "neck": (-12, 3, 0), "tail": (-8, 25, 0)}, {}]),
        }

    greeting = -10 if guard else 11
    reach = -27 if scholar else -43
    return {
        "Notice": (.96, [{}, {"head": (greeting, 24, -4), "spine": (3, 10, 1)},
                          {"head": (6, 15, 4), "rightforearm": (-13, 0, 0)}, {}]),
        "Signal": (2.1, [{}, {"head": (2, -13, 0), "spine": (4, -11, 0), "rightarm": (reach, -18, -24),
                              "rightforearm": (-32, 0, 6), "leftwing": (0, 10, -7)},
                         {"head": (-6, -23, 2), "rightarm": (reach-13, -24, -14), "rightforearm": (-11, 2, -2),
                          "leftarm": (-12, 2, 5), "rightwing": (0, -12, 6)},
                         {"head": (9, 7, 0), "rightforearm": (-28, 0, 0)}, {}]),
        "Farewell": (1.52, [{}, {"head": (15, 8, 0), "rightarm": (-12 if guard else -34, 4, -15),
                                 "rightforearm": (-69 if not guard else -40, 0, 0)},
                            {"head": (-5, -6, 3), "rightforearm": (-48, -6, 15)},
                            {"head": (7, 0, 0), "rightforearm": (-40, 0, -7)}, {}]),
        "Startled": (.83, [{}, {"hips": (3, 0, -7, -.025), "spine": (-12, -15, 7), "head": (-15, 13, 3),
                                "leftforearm": (-24, 0, -7), "rightforearm": (-25, 0, 8)},
                           {"spine": (9, 2, -3), "head": (8, -6, 0), "leftwing": (0, 12, 10),
                            "rightwing": (0, -12, -10)}, {}]),
        "Stretch": (2.85, [{}, {"hips": (2, 0, 3), "spine": (-7, 9, -6), "head": (-12, 5, 1),
                                "leftarm": (-16 if guard else -43, -6, -16), "leftforearm": (-49, 0, 3),
                                "rightwing": (0, 17, -6)},
                           {"spine": (-11, -12, 8), "head": (-8, -9, 2), "rightarm": (-18 if guard else -51, 8, 17),
                            "rightforearm": (-53, 2, 0), "leftwing": (0, -18, 8)}, {}]),
    }


def enemy_variations(name, quick, mystic):
    mount = name == "Headless_Horseman"
    beast = mount or name in {"Neon_Ironfang_Tiger", "Crimson_Eyed_Hellhound", "Cinder_Hellhound"}
    spectral = name in {"Skull_Lich_Villain", "Shardbound_Wraith"}
    if beast:
        brace = {"chest": (8, 0, 2), "neck": (-11, 0, 0), "hips": (2, 0, 0, -.027),
                 "riderspine": (-7, -6, 0), "leftfrontshin": (12, 0, 0), "rightfrontshin": (15, 0, 0)}
        threat = {"chest": (14, 0, 2), "neck": (-22, 14, 0), "head": (-13, -11, -6),
                  "rightfrontleg": (26, 0, 7), "riderspine": (6, -12, 2), "rightarm": (-34, 8, 0)}
        power = {"chest": (-18, 10, 0), "head": (17, 7, 4), "leftfrontleg": (-36, 0, 6),
                 "rightfrontleg": (-32, 0, -5), "neck": (12, 0, -4), "riderspine": (19, 15, 0), "rightarm": (-15, -24, 10)}
        backward = {"hips": (6, 16, -82, -.48), "chest": (-12, 8, 0), "neck": (14, 7, 0), "head": (11, -3, 0),
                    "leftfrontleg": (27, 0, 0), "rightfrontleg": (24, 0, 6), "leftrearshin": (37, 0, 0),
                    "rightrearshin": (25, 0, 0), "riderspine": (18, 7, 6)}
    else:
        brace = {"hips": (4, 0, -3, -.031), "spine": (10, -8, 7), "head": (2, 5, -3),
                 "leftarm": (-22, -8, -5), "leftforearm": (-53, 0, -11), "rightforearm": (-44, 0, 0),
                 "leftleg": (12, 0, 0), "rightleg": (13, 0, 0)}
        threat = {"hips": (-4, -7, 3), "spine": (-16, -16, 6), "head": (-18, 8, 0),
                  "leftarm": (-40, -15, -17), "rightarm": (-45, 17, 19),
                  "leftlowerarm": (-36, 11, 9), "rightlowerarm": (-38, -11, -9),
                  "leftwing": (0, 23, 8), "rightwing": (0, -23, -8)}
        power = {"hips": (6, 12, -8, -.041), "spine": (29 if not mystic else 13, 6 if mystic else 27, -10),
                 "head": (7, 5, -3), "leftarm": (-42 if mystic else -22, 25, -16),
                 "rightarm": (-48 if mystic else -15, -22, 18), "leftforearm": (-16, 8, 10),
                 "rightforearm": (-21, -8, -11), "rightlowerarm": (-12, 24, 13), "leftlowerarm": (-16, -27, -9),
                 "lefttendril": (-26, 11, 5), "righttendril": (-24, -16, 5)}
        backward = {"hips": (-19, -11, -84, -.42), "spine": (-23, -7, -3), "head": (24, -12, 1),
                    "leftarm": (-43, 0, 12), "rightarm": (-22, 3, -15), "leftupleg": (-35, 0, -8),
                    "rightupleg": (-21, 0, -13), "leftleg": (29, 0, 0), "rightleg": (38, 0, 0),
                    "lefttendril": (13, -19, 5), "righttendril": (22, 21, 5),
                    "leftwing": (0, -31, 18), "rightwing": (0, 34, -22)}

    def side_pose(sign):
        result = {"hips": (3, 0, sign*9, -.032), "spine": (4, -3*sign, sign*12),
                  "head": (-3, 7*sign, -sign*5), "riderspine": (0, -4*sign, -sign*7)}
        if beast:
            result.update({"leftfrontleg": (-12, 0, sign*17), "rightfrontleg": (11, 0, sign*13),
                           "leftrearleg": (9, 0, sign*10), "rightrearleg": (-12, 0, sign*12),
                           "leftfrontshin": (19, 0, 0), "rightrearshin": (17, 0, 0)})
        elif spectral:
            result.update({"lefttendril": (18, 12*sign, 4*sign), "righttendril": (-19, -12*sign, 7*sign)})
        else:
            result.update({"leftupleg": (-16, 0, -19*sign), "rightupleg": (14, 0, -17*sign),
                           "leftleg": (25, 0, 0), "rightleg": (12, 0, 0),
                           "leftarm": (-11, -7*sign, 6*sign), "rightarm": (-12, -5*sign, -12*sign)})
        return result

    ready = .62 if quick else (.85 if mystic else .76)
    return {
        "Guard": (ready, [{}, brace, brace, {}]),
        "Threaten": (1.24, [{}, threat, threat, {"head": (11, 0, 0), "spine": (11, -4, 2), "chest": (-6, 0, 0)}, {}]),
        "PowerStrike": (1.38, [{}, brace, threat, power, {}]),
        "EvadeLeft": (.59, [{}, side_pose(-1), side_pose(-1), {}]),
        "EvadeRight": (.59, [{}, side_pose(1), side_pose(1), {}]),
        "ReactLeft": (.42, [{}, {"spine": (-8, 20, -15), "head": (5, 15, 11), "chest": (-9, 11, -11),
                                 "leftarm": (-19, 3, -9), "leftwing": (0, -16, 9), "riderspine": (0, 14, -9)},
                            {"head": (-8, -4, 2), "spine": (4, -7, 6)}, {}]),
        "FallBack": (1.23, [{}, {"hips": (-13, 6, -21, -.12), "head": (-17, 0, 4), "spine": (-17, 0, 7)},
                            {"hips": (-5, 13, -59, -.31), "leftleg": (27, 0, -5), "rightarm": (-29, 0, -8)},
                            backward, backward]),
    }
