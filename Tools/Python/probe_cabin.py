"""Ray-probe the cabin's real (complex) geometry and write height maps to Saved/CabinProbe.txt.

Each map traces straight down from a start height; the character shows the first surface hit:
'.' nothing, digits = (hit z - base) / 50, '#' when the hit is above the start - 60 (a ceiling/wall top).
"""
import os
import unreal

MAP = "/Game/Maps/Island_Main"
out = os.path.join(unreal.Paths.project_saved_dir(), "CabinProbe.txt")
world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
if world.get_name() != "Island_Main":
    unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).load_level(MAP)
    world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem).get_all_level_actors()

lines = []
for a in actors:
    lab = a.get_actor_label()
    if lab.startswith("SM_SimpleCabin") or lab.startswith("Bed_") or lab.startswith("Princess"):
        o, e = a.get_actor_bounds(False)
        lines.append("%-40s min=(%.0f,%.0f,%.0f) max=(%.0f,%.0f,%.0f)" % (
            lab, o.x - e.x, o.y - e.y, o.z - e.z, o.x + e.x, o.y + e.y, o.z + e.z))

X0, X1, Y0, Y1, STEP = -700, 1700, -1400, 500, 40
ignore = [a for a in actors if a.get_class().get_name() in ("BlockingVolume", "PrincessCharacter")]


def first_hit(x, y, z_from, z_to):
    hit = unreal.SystemLibrary.line_trace_single(
        world, unreal.Vector(x, y, z_from), unreal.Vector(x, y, z_to),
        unreal.TraceTypeQuery.TRACE_TYPE_QUERY1, True, ignore, unreal.DrawDebugTrace.NONE, True)
    if hit is None:
        return None, None
    t = hit.to_tuple()
    # HitResult tuple: (blocking, initial_overlap, time, distance, location, impact_point, normal, ...)
    actor = t[9].get_actor_label() if t[9] else "?"
    return t[4].z, actor


for start in (1500, 900, 560, 420):
    lines.append("")
    lines.append("=== down from z=%d (rows y %d..%d, cols x %d..%d, step %d); digit = (z-100)/50" % (
        start, Y0, Y1, X0, X1, STEP))
    y = Y0
    while y <= Y1:
        row = ""
        x = X0
        while x <= X1:
            z, _ = first_hit(x, y, start, -200)
            if z is None:
                row += "."
            elif z > start - 60:
                row += "#"
            else:
                d = int((z - 100) / 50)
                row += str(d) if 0 <= d <= 9 else ("^" if d > 9 else "_")
            x += STEP
        lines.append("%6d %s" % (y, row))
        y += STEP

# Exact floor heights along a few lines.
lines.append("")
for (x, y) in ((500, -447), (700, -447), (300, -447), (-110, -450), (900, -447), (1100, -447), (500, -1000), (500, 100)):
    zs = []
    z_from = 1500
    for _ in range(6):
        z, who = first_hit(x, y, z_from, -200)
        if z is None:
            break
        zs.append("%d:%s" % (round(z), who.replace("SM_SimpleCabin_SM_", "")))
        z_from = z - 5
    lines.append("column (%d,%d): %s" % (x, y, zs))

with open(out, "w", encoding="utf-8") as f:
    f.write("\n".join(lines))
unreal.log("CabinProbe written: " + out)
unreal.SystemLibrary.quit_editor()
