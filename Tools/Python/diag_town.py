"""Measures the Sicka town against the island ground: terrain spread over the footprint and each piece's gap to the ground. Writes Saved/DiagTown.json"""
import unreal, os, json, math
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
IEL = unreal.IslandEditorLibrary
les.load_level("/Game/Maps/Island_Main")
acts = eas.get_all_level_actors()
land = [a for a in acts if a.get_class().get_name() == "Landscape"][0]
g = lambda x, y: IEL.sample_landscape_height(land, x, y, -1e6)
rows = []
xs = []; ys = []
for a in acts:
    if not a.get_actor_label().startswith("Sicka_") or a.get_class().get_name() != "StaticMeshActor":
        continue
    o, e = a.get_actor_bounds(False)
    sm = a.static_mesh_component.static_mesh
    gr = g(o.x, o.y)
    rows.append([sm.get_name() if sm else "", round(o.x), round(o.y), round(o.z - e.z), round(o.z + e.z), round(max(e.x, e.y)), round(gr)])
    xs.append(o.x); ys.append(o.y)
reg = [a for a in acts if a.get_actor_label() == "Region_SickaDynasty"][0]
l = reg.get_actor_location(); ex = reg.get_editor_property("bounds").get_editor_property("box_extent")
grid = []
for i in range(-20, 21):
    row = []
    for j in range(-20, 21):
        row.append(round(g(l.x + i * ex.x / 20.0, l.y + j * ex.y / 20.0)))
    grid.append(row)
json.dump({"center": [l.x, l.y], "ext": [ex.x, ex.y], "pieces": rows, "grid": grid}, open(os.path.join(unreal.Paths.project_saved_dir(), "DiagTown.json"), "w"))
