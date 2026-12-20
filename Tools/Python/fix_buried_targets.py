"""Lifts any quest target (pick-ups, landmarks...) that ended up below the landscape back onto the ground. Log: Saved/Buried.log"""
import unreal, os
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
IEL = unreal.IslandEditorLibrary
les.load_level("/Game/Maps/Island_Main")
actors = eas.get_all_level_actors()
land = [a for a in actors if a.get_class().get_name() == "Landscape"][0]
out = []
for a in actors:
    if a.get_class().get_name() != "QuestTarget":
        continue
    l = a.get_actor_location()
    g = IEL.sample_landscape_height(land, l.x, l.y, -1e6)
    if g < -9e5:
        continue
    o, e = a.get_actor_bounds(False)
    top = o.z + e.z
    if l.z < g - 40 or (e.z > 1 and top < g + 10):
        lift = (g + 25) - l.z
        a.set_actor_location(unreal.Vector(l.x, l.y, l.z + lift), False, False)
        # their blocker / prop partners within 4 m move with them
        for b in actors:
            if b is a or b.get_class().get_name() not in ("StaticMeshActor", "BlockingVolume"):
                continue
            bl = b.get_actor_location()
            if abs(bl.x - l.x) < 400 and abs(bl.y - l.y) < 400 and bl.z < g:
                b.set_actor_location(unreal.Vector(bl.x, bl.y, bl.z + lift), False, False)
        out.append("lifted %s by %d cm (was %d, ground %d)" % (a.get_actor_label(), lift, l.z, g))
les.save_current_level()
out.append("checked all quest targets")
open(os.path.join(unreal.Paths.project_saved_dir(), "Buried.log"), "w").write("\n".join(out))
