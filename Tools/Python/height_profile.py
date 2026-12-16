"""Prints landscape height profiles through the Hollow Glade (for spotting cliffs)."""
import os
import unreal

les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
les.load_level("/Game/Maps/Island_Main")
land = [a for a in eas.get_all_level_actors() if a.get_class().get_name() == "Landscape"][0]
IEL = unreal.IslandEditorLibrary
out = []
for axis in ("x", "y"):
    row = []
    for d in range(-20000, 20001, 1000):
        x, y = (500 + d, -500) if axis == "x" else (500, -500 + d)
        row.append("%d:%d/%d" % (d // 100, IEL.sample_landscape_height(land, x, y, -99999), IEL.get_procedural_height(x, y, -500)))
    out.append(axis + "  " + "  ".join(row))
with open(os.path.join(unreal.Paths.project_saved_dir(), "HeightProfile.txt"), "w") as f:
    f.write("\n".join(out))
