"""Samples the island landscape on a 10 m grid (201 x 201, -1 km .. +1 km) into Saved/Heights.json."""
import unreal, os, json
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
les.load_level("/Game/Maps/Island_Main")
land = [a for a in eas.get_all_level_actors() if a.get_class().get_name() == "Landscape"][0]
IEL = unreal.IslandEditorLibrary
H = []
for i in range(201):
    X = -100000 + i * 1000
    H.append([round(IEL.sample_landscape_height(land, X, -100000 + j * 1000, -3000.0)) for j in range(201)])
json.dump({"cell": 1000, "origin": -100000, "n": 201, "h": H}, open(os.path.join(unreal.Paths.project_saved_dir(), "Heights.json"), "w"))
