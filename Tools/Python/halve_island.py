"""
Shrinks the whole island to S (0.5) of its width, around the map centre (0, 0) and sea level, while every object
(houses, cabin, ruins, rocks, trees, NPCs) keeps its real size.

  terrain      the landscape actor is scaled by S in X, Y and Z about (0, 0, SEA): same shapes, same slopes,
               half as wide and half as high above the sea.
  objects      actors are clustered (pieces whose bounds touch = one object, e.g. the cabin's 60 parts). Each
               cluster moves rigidly: its centre goes to centre * S and it keeps its height above the ground
               (or above the sea, for docks and boats).
  town         every Sicka_* actor and anything standing inside the old town box moves as ONE block.
  volumes      region, blocking and nav volumes are areas: their position and X/Y size scale by S.
  foliage      trees move like objects; only S*S of them are kept so the forests keep the same density.
               None are kept on the town or around the cabin.
Roads are deleted here; run lay_roads.py, fit_town_ground.py and add_landscape_grass.py afterwards.

Run inside the open editor:  MODE = "plan" (report only) or "apply".  Writes Saved/HalveIsland.log.
"""
import unreal, math, re, os, random

MODE = globals().get("MODE", "plan")
S = 0.5
SEA = -500.0
SAVED = unreal.Paths.project_saved_dir()
TOWN_BOX = (-36208 - 300, -15466 + 300, 20523 - 300, 39021 + 300)
TOWN_C = (-26000.0, 29500.0)
CABIN_CLEAR = 4500.0
lines = []
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
IEL = unreal.IslandEditorLibrary
acts = eas.get_all_level_actors()
land = [a for a in acts if a.get_class().get_name() == "Landscape"][0]


def g_old(x, y):
    return IEL.sample_landscape_height(land, x, y, SEA - 3000.0)


def dz_at(x, y):
    ref = max(g_old(x, y), SEA)
    return (ref - SEA) * (S - 1.0)


def in_town(x, y, pad=0.0):
    return TOWN_BOX[0] - pad <= x <= TOWN_BOX[1] + pad and TOWN_BOX[2] - pad <= y <= TOWN_BOX[3] + pad


SKIP = {"Landscape", "SkyAtmosphere", "SkyLight", "DirectionalLight", "ExponentialHeightFog", "VolumetricCloud",
        "PostProcessVolume", "WaterZone", "WaterBodyOcean", "WaterBrushManager", "PCGWorldActor", "RecastNavMesh",
        "InstancedFoliageActor", "IslandAtmosphere", "IslandMapCapture", "WorldSettings", "IslandRoad"}
VOLUMES = {"BlockingVolume", "NavMeshBoundsVolume"}

town_dx, town_dy = TOWN_C[0] * (S - 1), TOWN_C[1] * (S - 1)
town_dz = dz_at(*TOWN_C)
town, volumes, regions, roads, rest = [], [], [], [], []
for a in acts:
    cls = a.get_class().get_name()
    lab = a.get_actor_label()
    if cls == "IslandRoad":
        roads.append(a); continue
    if cls in SKIP or lab == "SM_SkySphere" or a.get_attach_parent_actor():
        continue
    l = a.get_actor_location()
    if lab.startswith("Sicka_") or (cls not in VOLUMES and cls != "RegionVolume" and in_town(l.x, l.y)) or lab == "Region_SickaDynasty":
        town.append(a)
    elif cls in VOLUMES:
        volumes.append(a)
    elif cls == "RegionVolume":
        regions.append(a)
    else:
        rest.append(a)

# ---------------------------------------------------------------- clusters of touching pieces
info = []
for a in rest:
    o, e = a.get_actor_bounds(False)
    solid = a.get_class().get_name() in ("StaticMeshActor", "BoatDock", "CabinDoor") and math.hypot(e.x, e.y) < 15000 and e.x + e.y > 1
    info.append({"a": a, "o": o, "e": e, "solid": solid})
solid = [d for d in info if d["solid"]]
par = list(range(len(solid)))


def find(i):
    while par[i] != i:
        par[i] = par[par[i]]; i = par[i]
    return i


PAD = 150.0
grid = {}
for i, d in enumerate(solid):
    o, e = d["o"], d["e"]
    for gx in range(int((o.x - e.x - PAD) // 3000), int((o.x + e.x + PAD) // 3000) + 1):
        for gy in range(int((o.y - e.y - PAD) // 3000), int((o.y + e.y + PAD) // 3000) + 1):
            grid.setdefault((gx, gy), []).append(i)
for lst in grid.values():
    for p in range(len(lst)):
        for q in range(p + 1, len(lst)):
            i, j = lst[p], lst[q]
            a, b = solid[i], solid[j]
            if abs(a["o"].x - b["o"].x) <= a["e"].x + b["e"].x + PAD and abs(a["o"].y - b["o"].y) <= a["e"].y + b["e"].y + PAD \
                    and abs(a["o"].z - b["o"].z) <= a["e"].z + b["e"].z + PAD:
                par[find(i)] = find(j)
clusters = {}
for i, d in enumerate(solid):
    clusters.setdefault(find(i), []).append(d)


def cbox(ms):
    return (min(m["o"].x - m["e"].x for m in ms), max(m["o"].x + m["e"].x for m in ms),
            min(m["o"].y - m["e"].y for m in ms), max(m["o"].y + m["e"].y for m in ms))


boxes = {k: cbox(v) for k, v in clusters.items()}
attached = 0
for d in info:
    if d["solid"]:
        continue
    l = d["a"].get_actor_location()
    best = None
    for k, (x0, x1, y0, y1) in boxes.items():
        if x0 - 600 <= l.x <= x1 + 600 and y0 - 600 <= l.y <= y1 + 600:
            area = (x1 - x0) * (y1 - y0)
            if best is None or area < best[0]:
                best = (area, k)
    if best:
        clusters[best[1]].append(d); attached += 1
    else:
        clusters[("p", id(d))] = [d]

moves = []   # (actor, dx, dy, dz)
named = []
for k, ms in clusters.items():
    x0, x1, y0, y1 = cbox(ms) if k in boxes else (ms[0]["o"].x,) * 2 + (ms[0]["o"].y,) * 2
    cx, cy = (x0 + x1) / 2, (y0 + y1) / 2
    dx, dy, dz = cx * (S - 1), cy * (S - 1), dz_at(cx, cy)
    for m in ms:
        moves.append((m["a"], dx, dy, dz))
    if len(ms) > 3:
        named.append("%3d pieces at (%6d,%6d) e.g. %s" % (len(ms), cx, cy, ms[0]["a"].get_actor_label()))
for a in town:
    moves.append((a, town_dx, town_dy, town_dz))
lines.append("town block: %d actors, moves (%d, %d, %d)" % (len(town), town_dx, town_dy, town_dz))
lines.append("other actors: %d in %d objects (%d small things joined the object they stand in)" % (len(rest), len(clusters), attached))
lines += sorted(named, key=lambda s: -int(s.split()[0]))[:25]
lines.append("volumes %d, regions %d, roads to delete %d" % (len(volumes), len(regions), len(roads)))

# ---------------------------------------------------------------- foliage (read now, while the old terrain is there)
ifa = [a for a in acts if a.get_class().get_name() == "InstancedFoliageActor"]
fol = []   # (mesh, cull0, cull1, collision, [transforms])
rng = random.Random(20261220)
kept = dropped = 0
if ifa:
    for comp in ifa[0].get_components_by_class(unreal.InstancedStaticMeshComponent):
        sm = comp.static_mesh
        n = comp.get_instance_count()
        if not sm or n == 0:
            continue
        out = []
        for i in range(n):
            t = comp.get_instance_transform(i, True)
            p = t.translation
            if in_town(p.x, p.y):
                q = unreal.Vector(p.x + town_dx, p.y + town_dy, p.z + town_dz); tag = "town"
            elif rng.random() < S * S:
                q = unreal.Vector(p.x * S, p.y * S, p.z + dz_at(p.x, p.y)); tag = "wild"
            else:
                dropped += 1; continue
            out.append((tag, unreal.Transform(q, t.rotation.rotator(), t.scale3d)))
        coll = comp.get_collision_enabled() != unreal.CollisionEnabled.NO_COLLISION
        fol.append((sm, comp.get_editor_property("instance_start_cull_distance"), comp.get_editor_property("instance_end_cull_distance"), coll, out))
        kept += len(out)
lines.append("foliage: %d instances kept, %d thinned out" % (kept, dropped))

if MODE == "apply":
    with unreal.ScopedEditorTransaction("Halve the island"):
        for a, dx, dy, dz in moves:
            l = a.get_actor_location()
            a.set_actor_location(unreal.Vector(l.x + dx, l.y + dy, l.z + dz), False, True)
        for a in volumes:
            l = a.get_actor_location(); s = a.get_actor_scale3d()
            a.set_actor_location(unreal.Vector(l.x * S, l.y * S, l.z), False, True)
            a.set_actor_scale3d(unreal.Vector(s.x * S, s.y * S, s.z))
        for a in regions:
            l = a.get_actor_location()
            a.set_actor_location(unreal.Vector(l.x * S, l.y * S, l.z), False, True)
            b = a.get_editor_property("bounds"); e = b.get_editor_property("box_extent")
            b.set_box_extent(unreal.Vector(e.x * S, e.y * S, e.z))
        for a in roads:
            eas.destroy_actor(a)
        # terrain
        l = land.get_actor_location(); s = land.get_actor_scale3d()
        land.set_actor_location(unreal.Vector(l.x * S, l.y * S, SEA + (l.z - SEA) * S), False, True)
        land.set_actor_scale3d(unreal.Vector(s.x * S, s.y * S, s.z * S))
        # map frame
        for a in acts:
            if a.get_class().get_name() == "IslandMapCapture":
                a.set_editor_property("map_world_size", a.get_editor_property("map_world_size") * S)
        # foliage: no wild trees on the town or by the cabin
        cabin = [a for a in acts if a.get_actor_label().startswith("SM_SimpleCabin")]
        cc = None
        if cabin:
            cs = [a.get_actor_location() for a in cabin]
            cc = (sum(v.x for v in cs) / len(cs), sum(v.y for v in cs) / len(cs))
        IEL.remove_foliage([], unreal.Vector2D(-400000, -400000), unreal.Vector2D(400000, 400000))
        added = 0
        nx0, nx1 = TOWN_BOX[0] + town_dx, TOWN_BOX[1] + town_dx
        ny0, ny1 = TOWN_BOX[2] + town_dy, TOWN_BOX[3] + town_dy
        for sm, c0, c1, coll, out in fol:
            ts = []
            for tag, t in out:
                p = t.translation
                if tag == "wild":
                    if nx0 - 1500 <= p.x <= nx1 + 1500 and ny0 - 1500 <= p.y <= ny1 + 1500:
                        continue
                    if cc and math.hypot(p.x - cc[0], p.y - cc[1]) < CABIN_CLEAR:
                        continue
                ts.append(t)
            if ts:
                added += IEL.add_foliage(sm, ts, float(c0), float(c1), coll)
        lines.append("applied: %d actors moved, terrain scaled, %d foliage instances replanted" % (len(moves), added))

open(os.path.join(SAVED, "HalveIsland.log"), "w").write("\n".join(lines))
print("\n".join(lines))
