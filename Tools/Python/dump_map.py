"""Dump a summary of a level's actors (class, label, location, bounds) to Saved/MapDump.txt."""
import unreal, sys, os

MAP = sys.argv[-1] if sys.argv[-1].startswith("/Game/") else "/Game/Maps/PCGCabin"
out_path = os.path.join(unreal.Paths.project_saved_dir(), "MapDump.txt")
lines = []
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
ok = les.load_level(MAP)
lines.append(f"Loaded {MAP}: {ok}")
world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
lines.append(f"World: {world.get_name()}  WP: {world.get_world_settings().get_editor_property('world_partition') is not None if hasattr(world.get_world_settings(), 'world_partition') else 'n/a'}")
actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem).get_all_level_actors()
counts = {}
for a in actors:
    cls = a.get_class().get_name()
    counts[cls] = counts.get(cls, 0) + 1
lines.append("--- class counts")
for k, v in sorted(counts.items(), key=lambda kv: -kv[1]):
    lines.append(f"{v:6d}  {k}")
lines.append("--- actors")
for a in actors:
    cls = a.get_class().get_name()
    if cls in ("StaticMeshActor",) and counts[cls] > 60:
        continue
    origin, extent = a.get_actor_bounds(False)
    loc = a.get_actor_location()
    lines.append(f"{cls:32s} {a.get_actor_label():40s} loc=({loc.x:.0f},{loc.y:.0f},{loc.z:.0f}) ext=({extent.x:.0f},{extent.y:.0f},{extent.z:.0f})")
    if cls in ("StaticMeshActor",):
        smc = a.static_mesh_component
        if smc and smc.static_mesh:
            lines.append(f"      mesh={smc.static_mesh.get_path_name()}")
# landscape height samples
for a in actors:
    if a.get_class().get_name() in ("Landscape", "LandscapeProxy", "LandscapeStreamingProxy"):
        origin, extent = a.get_actor_bounds(False)
        lines.append(f"LANDSCAPE {a.get_actor_label()} origin={origin} extent={extent} scale={a.get_actor_scale3d()}")
with open(out_path, "w", encoding="utf-8") as f:
    f.write("\n".join(lines))
unreal.log("MapDump written: " + out_path)
