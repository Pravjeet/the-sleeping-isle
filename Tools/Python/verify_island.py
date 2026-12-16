"""Prints a summary of Island_Main: landscape, key actors and their ground clearance."""
import os
import unreal

les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
les.load_level("/Game/Maps/Island_Main")
out = []
land = None
counts = {}
for a in eas.get_all_level_actors():
    c = a.get_class().get_name()
    counts[c] = counts.get(c, 0) + 1
    if c == "Landscape":
        land = a
out.append("Classes: " + ", ".join("%s=%d" % kv for kv in sorted(counts.items())))
if land:
    o, e = land.get_actor_bounds(False)
    out.append("Landscape %s origin=(%.0f,%.0f,%.0f) extent=(%.0f,%.0f,%.0f)" % (land.get_actor_label(), o.x, o.y, o.z, e.x, e.y, e.z))
    for name, x, y in [("centre", 0, 0), ("cabin", 500, -447), ("pier", -50300, 0), ("lighthouse", -43000, 52000), ("woods", 30000, 38000), ("highlands", 12000, -44000), ("grotto", 64000, -8000), ("sea far", -90000, 0)]:
        h = unreal.IslandEditorLibrary.sample_landscape_height(land, x, y, -99999)
        out.append("  height %-10s (%7.0f,%7.0f) = %8.0f cm" % (name, x, y, h))
for a in eas.get_all_level_actors():
    c = a.get_class().get_name()
    if c in ("QuestTarget", "BoatDock", "TravellerBoat", "PrincessCharacter", "StoryNPC", "WaterBodyOcean", "WaterZone", "PlayerStart", "RegionGate", "PCGVolume"):
        l = a.get_actor_location()
        g = unreal.IslandEditorLibrary.sample_landscape_height(land, l.x, l.y, -99999) if land else 0
        extra = ""
        if c == "QuestTarget":
            extra = "id=%s seq=%d" % (a.get_editor_property("quest_id"), a.get_editor_property("sequence_index"))
        out.append("%-18s %-32s (%8.0f,%8.0f,%7.0f) ground=%7.0f %s" % (c, a.get_actor_label(), l.x, l.y, l.z, g, extra))
with open(os.path.join(unreal.Paths.project_saved_dir(), "VerifyIsland.txt"), "w", encoding="utf-8") as f:
    f.write("\n".join(out))
