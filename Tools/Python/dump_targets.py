import unreal, os
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
les.load_level("/Game/Maps/Island_Main")
out = []
for a in eas.get_all_level_actors():
    cls = a.get_class().get_name()
    if cls in ("QuestTarget", "StoryNPC", "RegionGate", "BoatDock", "RegionVolume", "PlayerStart", "PrincessCharacter", "TravellerBike", "PickupItem", "Landmark") or "Quest" in cls or "Gate" in cls or "Pickup" in cls or "Note" in cls:
        l = a.get_actor_location()
        extra = ""
        for p in ("quest_id", "region_id", "npc_id", "item_id", "display_name", "required_region", "unlock_step"):
            try:
                extra += " %s=%s" % (p, a.get_editor_property(p))
            except Exception:
                pass
        if cls == "RegionVolume":
            o, e = a.get_actor_bounds(False)
            extra += " bounds o=(%.0f,%.0f) e=(%.0f,%.0f)" % (o.x, o.y, e.x, e.y)
        out.append("%s %s (%.0f, %.0f, %.0f)%s" % (cls, a.get_actor_label(), l.x, l.y, l.z, extra))
with open(os.path.join(unreal.Paths.project_saved_dir(), "Targets.txt"), "w") as f:
    f.write("\n".join(sorted(out)))
