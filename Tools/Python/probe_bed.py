"""GUI-editor probe of the bed surface (line traces need the editor's physics scene):
    UnrealEditor.exe PCGCabin.uproject /Game/Maps/Island_Main -ExecCmds="py <this file>"
Writes Saved/BedProbe.txt and quits."""
import os
import unreal

OUT = os.path.join(unreal.Paths.project_saved_dir(), "BedProbe.txt")
lines = []
world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
ignore = [a for a in eas.get_all_level_actors() if a.get_class().get_name() in ("BlockingVolume", "PrincessCharacter")]


def down(x, y, z0=900.0, z1=600.0):
    hit = unreal.SystemLibrary.line_trace_single(world, unreal.Vector(x, y, z0), unreal.Vector(x, y, z1),
                                                 unreal.TraceTypeQuery.TRACE_TYPE_QUERY1, True, ignore, unreal.DrawDebugTrace.NONE, True)
    if hit is None:
        return None
    t = hit.to_tuple()
    blocking, loc, actor = t[0], t[4], t[9]
    if not blocking:
        return None
    return loc.z, (actor.get_actor_label() if actor else "?")


try:
    for x in (60, 45, 35, 25, 15, 0, -20, -50, -100):
        row = []
        for y in range(-610, -290, 10):
            r = down(x, y)
            row.append("%4d" % r[0] if r else "   -")
        lines.append("x=%4d " % x + " ".join(row))
    lines.append("y:     " + " ".join("%4d" % y for y in range(-610, -290, 10)))
    lines.append("")
    for (x, y) in ((15, -540), (15, -520), (15, -500), (15, -470), (15, -450), (50, -540), (65, -540), (80, -540), (50, -480), (70, -480)):
        lines.append("(%d,%d): %s" % (x, y, down(x, y)))
finally:
    with open(OUT, "w", encoding="utf-8") as f:
        f.write("\n".join(lines))
    unreal.SystemLibrary.quit_editor()
