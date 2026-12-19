"""Bounds of every static mesh in SICKA's MAP_Demo, for shaping the island terrain under it (Saved/DemoMeshes.json)."""
import unreal, os, json
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
les.load_level("/Game/SICKA_DYNASTY/Maps/MAP_Demo")
rows = []
for a in eas.get_all_level_actors():
    if a.get_class().get_name() != "StaticMeshActor":
        continue
    sm = a.static_mesh_component.static_mesh
    if not sm:
        continue
    o, e = a.get_actor_bounds(False)
    rows.append([sm.get_name(), round(o.x - e.x), round(o.y - e.y), round(o.z - e.z), round(o.x + e.x), round(o.y + e.y), round(o.z + e.z)])
json.dump(rows, open(os.path.join(unreal.Paths.project_saved_dir(), "DemoMeshes.json"), "w"))
