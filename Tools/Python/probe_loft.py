"""GUI editor: occupancy map of the loft and ladder top at standing height -> Saved/LoftProbe.txt, then quits.

Each cell traces down from z=800 to z=560. '.' floor (640..655), '_' lower floor/landing (600..639),
'#' something at 656..800 (railing, bed, wall), ' ' nothing (stairwell hole), 'v' below 600.
"""
import os
import unreal

OUT = os.path.join(unreal.Paths.project_saved_dir(), "LoftProbe.txt")
world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
ignore = [a for a in eas.get_all_level_actors() if a.get_class().get_name() in ("BlockingVolume", "PrincessCharacter")
          or a.get_actor_label() in ("Cabin_Fix_LadderRamp", "Cabin_Fix_LadderLanding")]


def first(x, y, z0, z1):
    h = unreal.SystemLibrary.line_trace_single(world, unreal.Vector(x, y, z0), unreal.Vector(x, y, z1),
                                               unreal.TraceTypeQuery.TRACE_TYPE_QUERY1, True, ignore,
                                               unreal.DrawDebugTrace.NONE, True)
    if h is None:
        return None, None
    t = h.to_tuple()
    return t[4].z, (t[9].get_actor_label().replace("SM_SimpleCabin_SM_", "") if t[9] else "?")


L = ["cols x from -320 step 15 ; rows y"]
names = {}
for y in range(-740, -120, 15):
    row = ""
    for x in range(-320, 650, 15):
        z, who = first(x, y, 800, 560)
        if z is None:
            c = " "
        elif z > 655:
            c = "#"
            names[who] = names.get(who, 0) + 1
        elif z >= 640:
            c = "."
        elif z >= 600:
            c = "_"
        else:
            c = "v"
        row += c
    L.append("%5d %s" % (y, row))
L.append("blockers: %s" % names)
# Horizontal clearance at chest height from the ladder top.
for yaw in range(0, 360, 30):
    import math
    d = unreal.Vector(math.cos(math.radians(yaw)), math.sin(math.radians(yaw)), 0)
    s = unreal.Vector(548, -380, 720)
    h = unreal.SystemLibrary.line_trace_single(world, s, s + d * 400, unreal.TraceTypeQuery.TRACE_TYPE_QUERY1, True,
                                               ignore, unreal.DrawDebugTrace.NONE, True)
    if h:
        t = h.to_tuple()
        L.append("from ladder top yaw %3d: hit %.0f cm %s" % (yaw, t[3], t[9].get_actor_label() if t[9] else "?"))
    else:
        L.append("from ladder top yaw %3d: clear 400" % yaw)
with open(OUT, "w", encoding="utf-8") as f:
    f.write("\n".join(L))
unreal.SystemLibrary.quit_editor()
