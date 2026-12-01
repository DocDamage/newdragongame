"""Identify the props baked into the archive enemy meshes in their bind pose."""

# Coordinates are normalized by the model's height, with Y up and +Z forward.
WEAPON_BONES = {
    "Black_Orc": ("RightHand",),
    "Monkey_King": ("LeftHand",),
    "Orc_Brute": ("RightHand",),
    "Orc_Monster": ("RightHand", "Chest"),
    "Orc_Raider": ("RightHand",),
}

BLACK_BLADE = ((-.491, 1.02), (-.371, .97), (-.274, .874), (-.212, .793), (-.235, .752),
               (-.329, .724), (-.446, .711), (-.495, .804))
RAIDER_BLADE = ((-.355, 1.025), (-.165, 1.008), (-.048, .901), (-.05, .864),
                (-.112, .814), (-.206, .759), (-.266, .705), (-.36, .758))
BRUTE_CLUB = ((-.608, .896), (-.585, 1.024), (-.458, 1.024), (-.38, .94), (-.39, .799),
              (-.409, .768), (-.386, .675), (-.36, .49), (-.45, .465), (-.508, .688), (-.555, .805))


def inside(x, y, outline):
    within = False
    for (a, b), (c, d) in zip(outline, outline[1:] + outline[:1]):
        if (b > y) != (d > y) and x < a + (y - b) * (c - a) / (d - b):
            within = not within
    return within


def weapon_bone(name, x, y, z):
    if name == "Black_Orc":
        blade = -.17 < z < .17 and inside(x, y, BLACK_BLADE)
        shaft = -.45 < x < .444 and abs(y - (.567 - .49 * x)) < .037 and abs(z - (.166 + .28 * x)) < .063
        pommel = .358 < x and .276 < y < .446 and z > .155
        return "RightHand" if blade or shaft or pommel else None
    if name == "Monkey_King":
        finial = x > .169 and y > .7 and .073 < z < .238
        shaft = y < .763 and abs(x - (.156 + .148 * y)) < (.041 if y < .158 else .023) and .092 < z < .176
        return "LeftHand" if finial or shaft else None
    if name == "Orc_Brute":
        return "RightHand" if -.097 < z < .166 and inside(x, y, BRUTE_CLUB) else None
    if name == "Orc_Raider":
        blade = z > -.012 and inside(x, y, RAIDER_BLADE)
        shaft = .10 < y < .897 and abs(x - (-.430 + .392 * y)) < .042 and -.001 < z < .103
        pommel = x < -.303 and y < .185 and -.014 < z < .109
        return "RightHand" if blade or shaft or pommel else None
    if name == "Orc_Monster":
        if .02 < x < .356 and y > .744 and z < -.174:
            return "Chest"
        blade = -.188 < x < -.042 and .183 < y < .461 and z > .185
        shaft = -.424 < x < -.098 and abs(y - (.425 + .31 * x)) < .052 and abs(z - (1.42 * x + .392)) < .073
        return "RightHand" if blade or shaft else None
    return None
