"""Generates the story poses from the mannequin idles (headless):

    UnrealEditor-Cmd.exe PCGCabin.uproject -run=pythonscript -script=<this file>

- A_Aurelia_Sleep: lying on her back (the whole body tipped 90 degrees about the pelvis), head rolled a little
  towards the open side of the bed, idle breathing kept. Used as PrincessCharacter.SleepingAnimation.
- A_Elias_Kiss: he bends over the bed from the hips, face down to hers, hands braced beside her.
  The bend and hip shift are searched so his head bone ends at KISS_Z above his feet and KISS_REACH in front
  of them at full lean; the result goes to PrincessCharacter.KissHeadMeshSpace (DefaultGame.ini).
- A_Ride / A_Pillion: seated on the motorbike (rider hands on the bars, pillion hands at his waist).
All measurements are written to Saved/KissAnim.log.
"""
import math
import os
import unreal

DIR = "/Game/Hollowmere/Cinematics/"
LOG = os.path.join(unreal.Paths.project_saved_dir(), "KissAnim.log")
X = unreal.Vector(1, 0, 0)  # lateral axis (the mannequin faces +Y; +X is its left)
Y = unreal.Vector(0, 1, 0)  # forward axis
T = unreal.CabinToolsLibrary
lines = []

# Her head bone rests ~89 cm above the loft floor (pillow); his head bone should end ~22 cm above hers, and he
# stands with his feet just clear of the bed edge, ~69 cm from her head horizontally.
KISS_Z = 111.0
KISS_REACH = 69.0
HAND_Z = 84.0       # palms on the pillow / mattress beside her


def bend(bone, deg, axis=X):
    b = unreal.LeanBone()
    b.bone = bone
    b.axis = axis
    b.degrees = deg
    return b


def at(seq, bone, t):
    return T.get_bone_location_at(seq, bone, t)


def fmt(v):
    return "(%.1f, %.1f, %.1f)" % (v.x, v.y, v.z)


manny_idle = unreal.load_asset("/Game/Characters/Mannequins/Animations/Manny/MM_Idle")
quinn_idle = unreal.load_asset("/Game/Characters/Mannequins/Animations/Quinn/MF_Idle")

# ---------------------------------------------------------------- Aurelia asleep
sleep = T.make_lean_animation(quinn_idle, DIR + "A_Aurelia_Sleep",
                              [bend("pelvis", 90),
                               # upper back curled up a little onto the pillow, chin level
                               bend("spine_03", -8), bend("spine_04", -8), bend("spine_05", -6), bend("neck_01", 12),
                               bend("head", 14, Y), bend("neck_01", 6, Y),
                               bend("upperarm_l", -6, Y), bend("upperarm_r", 6, Y),
                               bend("hand_l", 10), bend("hand_r", 10)],
                              unreal.Vector(0, 0, 0), 0.0, 6.0, 0.0)
lines.append("SLEEP head=%s pelvis=%s" % (fmt(at(sleep, "head", 0.0)), fmt(at(sleep, "pelvis", 0.0))))


# ---------------------------------------------------------------- Elias's kiss
def kiss_bends(s, hip, arm):
    hinge = 55.0 * s                 # bend at the hips (pelvis forward, legs kept upright)
    spine = [5.0 * s, 5.0 * s, 4.0 * s, 3.0 * s, 3.0 * s]
    rem = 85.0 - hinge - sum(spine)  # neck + head make up the rest so his face points down at hers
    knee = math.degrees(math.asin(min(0.5, hip / 88.0)))   # hips pushed forward against the bed, feet stay planted
    b = [bend("pelvis", -hinge), bend("thigh_l", hinge - knee), bend("thigh_r", hinge - knee),
         bend("foot_l", knee), bend("foot_r", knee)]
    b += [bend("spine_0%d" % (i + 1), -spine[i]) for i in range(5)]
    b += [bend("neck_01", -0.4 * rem), bend("neck_02", -0.3 * rem), bend("head", -0.3 * rem), bend("head", -12, Y)]
    b += [bend("upperarm_l", arm), bend("upperarm_r", arm), bend("lowerarm_l", 25), bend("lowerarm_r", 25),
          bend("hand_l", -20), bend("hand_r", -20)]
    return b


def kiss_try(s, hip, arm):
    seq = T.make_lean_animation(manny_idle, DIR + "Tmp/A_KissTry", kiss_bends(s, hip, arm), unreal.Vector(0, hip, 0), 1.6, 2.6, 1.4)
    head = at(seq, "head", 2.0)
    feet = (at(seq, "ball_l", 2.0) + at(seq, "ball_r", 2.0)) * 0.5
    hand = (at(seq, "hand_l", 2.0) + at(seq, "hand_r", 2.0)) * 0.5
    return head, feet, hand


best = None
for hip in (0.0, 4.0, 8.0, 12.0, 16.0):
    s = 0.6
    while s <= 1.31:
        head, feet, hand = kiss_try(s, hip, 90.0)
        reach = head.y - feet.y
        err = abs(head.z - KISS_Z) + 0.7 * abs(reach - KISS_REACH)
        lines.append("try s=%.2f hip=%.0f head=%s feet=%s reach=%.1f err=%.1f" % (s, hip, fmt(head), fmt(feet), reach, err))
        if best is None or err < best[0]:
            best = (err, s, hip)
        s += 0.05
_, S, HIP = best
arm_best = None
for arm in range(50, 151, 10):
    head, feet, hand = kiss_try(S, HIP, float(arm))
    err = abs(hand.z - HAND_Z) + (0 if hand.y - feet.y > 40 else 40)
    lines.append("arm %d hand=%s err=%.1f" % (arm, fmt(hand), err))
    if arm_best is None or err < arm_best[0]:
        arm_best = (err, arm)
ARM = float(arm_best[1])
kiss = T.make_lean_animation(manny_idle, DIR + "A_Elias_Kiss", kiss_bends(S, HIP, ARM), unreal.Vector(0, HIP, 0), 1.6, 2.6, 1.4)
h = at(kiss, "head", 2.0)
lines.append("KISS s=%.2f hip=%.0f arm=%.0f head=%s feet=%s hands=%s" % (
    S, HIP, ARM, fmt(h), fmt((at(kiss, "ball_l", 2.0) + at(kiss, "ball_r", 2.0)) * 0.5), fmt(at(kiss, "hand_r", 2.0))))
lines.append("KissHeadMeshSpace=(X=%.1f,Y=%.1f,Z=%.1f)" % (h.x, h.y, h.z))
unreal.EditorAssetLibrary.delete_directory(DIR + "Tmp")

# ---------------------------------------------------------------- Motorbike
# Targets in mesh space (mannequin faces +Y, +X is its left). The bike is built around them
# (TravellerBike.cpp: DriverSeat (-17,0,52), PassengerSeat (-57.5,0,49.4), grips, pegs).
# Each limb is searched on its own: the idle underneath is not symmetric.
ZERO = unreal.Vector(0, 0, 0)
Z = unreal.Vector(0, 0, 1)
SEATS = {
    # name: (source idle, upper-body bends, foot (ball) target, wrist target, knee swing, arm swing sign)
    "Ride": (manny_idle, [bend("spine_01", -9), bend("spine_02", -8), bend("spine_03", -6), bend("neck_01", 9), bend("head", 9)],
             (22.0, 30.0, 42.0), (28.0, 60.0, 111.0), 10.0),
    "Pillion": (quinn_idle, [bend("spine_01", -6), bend("spine_02", -5), bend("spine_03", -4), bend("neck_01", 5)],
                (20.0, 22.0, 48.0), (18.0, 30.0, 112.0), 8.0),
}


def seat_bends(upper, legs, arms, swing):
    b = list(upper)
    for side, sgn in (("l", 1.0), ("r", -1.0)):
        th, ca = legs[side]
        b += [bend("thigh_" + side, th), bend("thigh_" + side, -swing * sgn, Z), bend("calf_" + side, ca), bend("foot_" + side, 12)]
        ra, el, sw = arms[side]
        b += [bend("upperarm_" + side, ra), bend("upperarm_" + side, -sw * sgn, Z), bend("lowerarm_" + side, el)]
    return b


def side_err(p, target, sgn):
    return abs(p.x - target[0] * sgn) * 0.5 + abs(p.y - target[1]) + abs(p.z - target[2])


for name, (src, upper, foot_t, hand_t, swing) in SEATS.items():
    path = DIR + "A_" + name
    legs = {"l": (80.0, -85.0), "r": (80.0, -85.0)}
    arms = {"l": (60.0, 20.0, 8.0), "r": (60.0, 20.0, 8.0)}
    best = {"l": None, "r": None}
    for th in range(55, 101, 5):
        for ca in range(-120, -49, 10):
            seq = T.make_lean_animation(src, DIR + "Tmp/A_SeatTry", seat_bends(upper, {"l": (th, ca), "r": (th, ca)}, arms, swing), ZERO, 0.0, 1.0, 0.0)
            for side, sgn in (("l", 1.0), ("r", -1.0)):
                e = side_err(at(seq, "ball_" + side, 0.0), foot_t, sgn)
                if best[side] is None or e < best[side][0]:
                    best[side] = (e, th, ca)
    legs = {s: (float(best[s][1]), float(best[s][2])) for s in ("l", "r")}
    lines.append("%s legs %s (err l %.1f r %.1f)" % (name, legs, best["l"][0], best["r"][0]))
    best = {"l": None, "r": None}
    for ra in range(30, 96, 5):
        for el in (0, 15, 30, 45, 60, 75):
            for sw in (0.0, 10.0, 20.0):
                seq = T.make_lean_animation(src, DIR + "Tmp/A_SeatTry", seat_bends(upper, legs, {"l": (ra, el, sw), "r": (ra, el, sw)}, swing), ZERO, 0.0, 1.0, 0.0)
                for side, sgn in (("l", 1.0), ("r", -1.0)):
                    e = side_err(at(seq, "hand_" + side, 0.0), hand_t, sgn)
                    if best[side] is None or e < best[side][0]:
                        best[side] = (e, ra, el, sw)
    arms = {s: (float(best[s][1]), float(best[s][2]), float(best[s][3])) for s in ("l", "r")}
    lines.append("%s arms %s (err l %.1f r %.1f)" % (name, arms, best["l"][0], best["r"][0]))
    seq = T.make_lean_animation(src, path, seat_bends(upper, legs, arms, swing), ZERO, 0.0, 6.0, 0.0)
    lines.append("%s pelvis=%s head=%s hand_l=%s hand_r=%s ball_l=%s ball_r=%s" % (
        name.upper(), fmt(at(seq, "pelvis", 0.0)), fmt(at(seq, "head", 0.0)), fmt(at(seq, "hand_l", 0.0)), fmt(at(seq, "hand_r", 0.0)),
        fmt(at(seq, "ball_l", 0.0)), fmt(at(seq, "ball_r", 0.0))))
unreal.EditorAssetLibrary.delete_directory(DIR + "Tmp")

with open(LOG, "w", encoding="utf-8") as f:
    f.write("\n".join(lines))
for l in lines:
    unreal.log("[KissAnim] " + l)
