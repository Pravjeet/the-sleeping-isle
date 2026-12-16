"""
Lists every static mesh under PACK with its size, triangle count and collision, to Saved/PackMeshes.txt,
then sorts the whole buildings into kinds for build_town.py (Saved/TownMeshes.json).
Set PACK and the name rules below after looking at the list.
"""
import json
import os
import re

import unreal

PACK = os.environ.get("TOWN_PACK", "/Game/SICKA")
SAVED = unreal.Paths.project_saved_dir()

reg = unreal.AssetRegistryHelpers.get_asset_registry()
flt = unreal.ARFilter(package_paths=[PACK], recursive_paths=True, class_paths=[unreal.TopLevelAssetPath("/Script/Engine", "StaticMesh")])
assets = reg.get_assets(flt)
rows = []
for ad in assets:
    path = str(ad.package_name)
    mesh = unreal.load_asset(path)
    if not mesh:
        continue
    bb = mesh.get_bounding_box()
    w, d, h = bb.max.x - bb.min.x, bb.max.y - bb.min.y, bb.max.z - bb.min.z
    tris = 0
    try:
        tris = mesh.get_num_triangles(0)
    except Exception:
        pass
    body = mesh.get_editor_property("body_setup")
    coll = "none"
    if body:
        agg = body.get_editor_property("agg_geom")
        n_simple = len(agg.box_elems) + len(agg.convex_elems) + len(agg.sphere_elems) + len(agg.sphyl_elems)
        flag = str(body.get_editor_property("collision_trace_flag"))
        coll = "simple%d/%s" % (n_simple, flag.split(".")[-1])
    nanite = mesh.get_editor_property("nanite_settings").enabled
    rows.append((path, w, d, h, tris, coll, nanite))

rows.sort()
with open(os.path.join(SAVED, "PackMeshes.txt"), "w", encoding="utf-8") as f:
    for p, w, d, h, t, c, n in rows:
        f.write("%-90s %6.0f x %6.0f x %6.0f  tris %7d  %s  nanite=%s\n" % (p, w, d, h, t, c, n))

# ---------------------------------------------------------------- sorting rules (edit after reading PackMeshes.txt)
RULES = json.loads(os.environ.get("TOWN_RULES", "{}"))
kinds = {}
for p, w, d, h, t, c, n in rows:
    name = p.rsplit("/", 1)[-1]
    for kind, pattern in RULES.items():
        if kind.startswith("_"):
            continue
        if re.search(pattern, name, re.I):
            kinds.setdefault(kind, []).append(p)
            break
for k, v in RULES.items():
    if k.startswith("_"):
        kinds[k] = v
with open(os.path.join(SAVED, "TownMeshes.json"), "w", encoding="utf-8") as f:
    json.dump(kinds, f, indent=1)
unreal.log("[Sort] %d meshes listed; kinds: %s" % (len(rows), {k: len(v) for k, v in kinds.items() if not k.startswith("_")}))
