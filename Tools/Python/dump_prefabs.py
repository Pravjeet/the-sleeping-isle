"""Reads the 18 grouped buildings of SICKA's MAP_BuildingsPrefabs into Saved/Prefabs.json
(each piece relative to the group's footprint centre and lowest point). Pieces belong to the nearest group centre."""
import unreal, os, json, math
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
les.load_level("/Game/SICKA_DYNASTY/Maps/MAP_BuildingsPrefabs")
acts = eas.get_all_level_actors()
groups = [g for g in acts if g.get_class().get_name() == "GroupActor"]
members = {g.get_actor_label(): [] for g in groups}
loose = 0
for m in acts:
    if m.get_class().get_name() != "StaticMeshActor" or not m.static_mesh_component.static_mesh:
        continue
    l = m.get_actor_location()
    best = min(groups, key=lambda g: math.hypot(g.get_actor_location().x - l.x, g.get_actor_location().y - l.y))
    if math.hypot(best.get_actor_location().x - l.x, best.get_actor_location().y - l.y) > 2200:
        loose += 1
        continue
    members[best.get_actor_label()].append(m)
out = []
for name, ms in members.items():
    if not ms:
        continue
    mins = [1e9] * 3; maxs = [-1e9] * 3
    for m in ms:
        o, e = m.get_actor_bounds(False)
        for i, (c, x) in enumerate(((o.x, e.x), (o.y, e.y), (o.z, e.z))):
            mins[i] = min(mins[i], c - x); maxs[i] = max(maxs[i], c + x)
    cx, cy, cz = (mins[0] + maxs[0]) / 2, (mins[1] + maxs[1]) / 2, mins[2]
    pieces = []
    for m in ms:
        l = m.get_actor_location(); r = m.get_actor_rotation(); s = m.get_actor_scale3d()
        comp = m.static_mesh_component
        mats = [(mt.get_path_name() if mt else "") for mt in comp.get_materials()]
        pieces.append(dict(mesh=comp.static_mesh.get_path_name(), loc=[l.x - cx, l.y - cy, l.z - cz], rot=[r.roll, r.pitch, r.yaw], scale=[s.x, s.y, s.z], mats=mats))
    out.append(dict(name=name, size=[maxs[0] - mins[0], maxs[1] - mins[1], maxs[2] - mins[2]], pieces=pieces))
json.dump(dict(loose=loose, buildings=out), open(os.path.join(unreal.Paths.project_saved_dir(), "Prefabs.json"), "w"), indent=0)
