"""
Merges each grouped building of SICKA's MAP_BuildingsPrefabs (minus the grey template floor tile) into one
Nanite static mesh with collision: /Game/Hollowmere/Town/SM_Sicka_<n>. Pivot = footprint centre, at the lowest point.
Also writes Saved/TownMeshes.json for build_town.py. The prefab level is not saved.
"""
import json
import math
import os

import unreal

OUT = "/Game/Hollowmere/Town"
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
sme = unreal.get_editor_subsystem(unreal.StaticMeshEditorSubsystem) or unreal.EditorLevelLibrary
les.load_level("/Game/SICKA_DYNASTY/Maps/MAP_BuildingsPrefabs")
acts = eas.get_all_level_actors()
groups = [g for g in acts if g.get_class().get_name() == "GroupActor"]
members = {g.get_actor_label(): [] for g in groups}
for m in acts:
    if m.get_class().get_name() != "StaticMeshActor":
        continue
    sm = m.static_mesh_component.static_mesh
    if not sm or "Template" in sm.get_name():
        if sm:
            eas.destroy_actor(m)
        continue
    l = m.get_actor_location()
    best = min(groups, key=lambda g: math.hypot(g.get_actor_location().x - l.x, g.get_actor_location().y - l.y))
    members[best.get_actor_label()].append(m)

if unreal.EditorAssetLibrary.does_directory_exist(OUT):
    for p in unreal.EditorAssetLibrary.list_assets(OUT, recursive=False):
        if "SM_Sicka_" in p:
            unreal.EditorAssetLibrary.delete_asset(p)

results = []
for idx, (name, ms) in enumerate(sorted(members.items())):
    if not ms:
        continue
    mins = [1e9] * 3
    maxs = [-1e9] * 3
    for m in ms:
        o, e = m.get_actor_bounds(False)
        for i, (c, x) in enumerate(((o.x, e.x), (o.y, e.y), (o.z, e.z))):
            mins[i] = min(mins[i], c - x)
            maxs[i] = max(maxs[i], c + x)
    shift = unreal.Vector(-(mins[0] + maxs[0]) / 2, -(mins[1] + maxs[1]) / 2, -mins[2])
    for m in ms:
        m.set_actor_location(m.get_actor_location() + shift, False, False)

    pkg = "%s/Sicka_%02d" % (OUT, idx)
    mesh = unreal.IslandEditorLibrary.merge_actors_to_mesh(ms, pkg, True)
    if not mesh:
        unreal.log_warning("[Merge] %s failed" % name)
        continue
    ns = mesh.get_editor_property("nanite_settings")
    ns.enabled = True
    mesh.set_editor_property("nanite_settings", ns)
    body = mesh.get_editor_property("body_setup")
    n_simple = 0
    if body:
        agg = body.get_editor_property("agg_geom")
        n_simple = sum(len(agg.get_editor_property(k)) for k in ("box_elems", "convex_elems", "sphere_elems", "sphyl_elems"))
        if n_simple == 0:  # no simple shapes came through: collide with the real geometry
            body.set_editor_property("collision_trace_flag", unreal.CollisionTraceFlag.CTF_USE_COMPLEX_AS_SIMPLE)
    unreal.EditorAssetLibrary.save_loaded_asset(mesh)
    size = [maxs[i] - mins[i] for i in range(3)]
    kind = "big" if size[2] > 1450 else ("house" if size[2] > 1100 else "shrine")
    pkg = pkg.replace("/Sicka_", "/SM_Sicka_")
    results.append(dict(path=pkg, group=name, size=size, kind=kind, simple=n_simple, pieces=len(ms)))
    unreal.log("[Merge] %s -> %s  %s  %d pieces, %d simple shapes" % (name, pkg, [round(s) for s in size], len(ms), n_simple))

kinds = {}
for r in results:
    kinds.setdefault(r["kind"], []).append(r["path"])
SAVED = unreal.Paths.project_saved_dir()
with open(os.path.join(SAVED, "TownMeshes.json"), "w", encoding="utf-8") as f:
    json.dump(kinds, f, indent=1)
with open(os.path.join(SAVED, "MergePrefabs.json"), "w", encoding="utf-8") as f:
    json.dump(results, f, indent=1)
