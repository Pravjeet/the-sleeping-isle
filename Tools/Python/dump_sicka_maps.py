import unreal, os, json
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
res = {}
for m in ("MAP_Demo", "MAP_Showcase"):
    les.load_level("/Game/SICKA_DYNASTY/Maps/" + m)
    cls = {}
    mins = [1e9] * 3; maxs = [-1e9] * 3
    meshes = {}
    for a in eas.get_all_level_actors():
        c = a.get_class().get_name()
        cls[c] = cls.get(c, 0) + 1
        if c == "StaticMeshActor":
            sm = a.static_mesh_component.static_mesh
            if sm:
                meshes[sm.get_path_name()] = meshes.get(sm.get_path_name(), 0) + 1
            o, e = a.get_actor_bounds(False)
            if max(e.x, e.y) < 20000:
                for i, (cc, x) in enumerate(((o.x, e.x), (o.y, e.y), (o.z, e.z))):
                    mins[i] = min(mins[i], cc - x); maxs[i] = max(maxs[i], cc + x)
        if c in ("Landscape", "LandscapeProxy", "InstancedFoliageActor"):
            o, e = a.get_actor_bounds(False)
            n = sum(comp.get_instance_count() for comp in a.get_components_by_class(unreal.InstancedStaticMeshComponent))
            cls[c + "_info"] = "o=(%d,%d,%d) e=(%d,%d,%d) inst=%d" % (o.x, o.y, o.z, e.x, e.y, e.z, n)
    res[m] = dict(classes=cls, mesh_bounds=[mins, maxs], top_meshes=sorted(meshes.items(), key=lambda kv: -kv[1])[:25], n_meshes=len(meshes))
json.dump(res, open(os.path.join(unreal.Paths.project_saved_dir(), "SickaMaps.json"), "w"), indent=1)
