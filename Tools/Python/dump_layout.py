"""Dumps the island layout (story spots, regions, town, roads, forests, water, landscape) to Saved/Layout.json."""
import unreal, os, json
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
les.load_level("/Game/Maps/Island_Main")
out = {"town": [], "targets": [], "regions": [], "pcg": [], "other": [], "ism": []}
for a in eas.get_all_level_actors():
    cls = a.get_class().get_name()
    lab = a.get_actor_label()
    l = a.get_actor_location()
    o, e = a.get_actor_bounds(False)
    rec = dict(cls=cls, label=lab, x=round(l.x), y=round(l.y), z=round(l.z), bo=[round(o.x), round(o.y), round(o.z)], be=[round(e.x), round(e.y), round(e.z)])
    if lab.startswith("Town_"):
        out["town"].append(rec)
    elif cls in ("QuestTarget", "StoryNPC", "BoatDock", "RegionGate", "PlayerStart", "PrincessCharacter", "TravellerBike", "TravellerBoat"):
        out["targets"].append(rec)
    elif cls == "RegionVolume":
        out["regions"].append(rec)
    elif "PCG" in cls or "Pcg" in cls:
        out["pcg"].append(rec)
    else:
        n_ism = 0
        for comp in a.get_components_by_class(unreal.InstancedStaticMeshComponent):
            n_ism += comp.get_instance_count()
        rec["ism"] = n_ism
        if cls != "StaticMeshActor" or not lab.startswith("Dress_"):
            out["other"].append(rec)
json.dump(out, open(os.path.join(unreal.Paths.project_saved_dir(), "Layout.json"), "w"), indent=0)
