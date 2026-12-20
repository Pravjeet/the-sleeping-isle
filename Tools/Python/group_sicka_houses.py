"""
Groups the parts of each Sicka Dynasty building (pagoda storeys and roofs, pavilion columns and roofs, stalls,
lanterns hanging from them...) into one editor group per building, so a building moves as one piece.

A building is a set of structural pieces whose footprints overlap (pieces stacked on each other or standing inside
another's footprint). Ground pieces (floor tiles, plaza slabs, stairs), city walls and trees are not buildings and stay
loose; small props (lanterns, statues, benches) join the building whose footprint they stand in.

Run inside the open editor:  MODE = "plan" (report only) or "apply" (make the groups), then exec this file.
Writes Saved/SickaHouses.json (plan) and Saved/SickaHouses.log.
"""
import unreal, os, re, json, math

MODE = globals().get("MODE", "plan")
SAVED = unreal.Paths.project_saved_dir()
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)

GROUND = re.compile(r"FloorTile|FloorSet|StairSet|Platform")
WALL = re.compile(r"Wallset")
TREE = re.compile(r"Tree")
CORE = re.compile(r"Stories|Pavilion|Roof|Column|Stall|BellSet|WoodStall|ShopStand|Fountain|Carriage|Dragon|Buddha|FirePlace|Bench|StoneChairs|CookHeater")

pieces = []
for a in eas.get_all_level_actors():
    if not a.get_actor_label().startswith("Sicka_") or a.get_class().get_name() != "StaticMeshActor":
        continue
    if a.get_parent_actor():
        continue
    sm = a.static_mesh_component.static_mesh
    name = sm.get_name() if sm else ""
    o, e = a.get_actor_bounds(False)
    pieces.append({"a": a, "name": name, "x0": o.x - e.x, "x1": o.x + e.x, "y0": o.y - e.y, "y1": o.y + e.y,
                   "cx": o.x, "cy": o.y, "z0": o.z - e.z, "z1": o.z + e.z, "area": max(1.0, 4 * e.x * e.y)})

core = [p for p in pieces if CORE.search(p["name"]) and not GROUND.search(p["name"])]
light = [p for p in pieces if re.search(r"LightSet", p["name"])]
loose = [p for p in pieces if p not in core and p not in light]

# union-find over the structural pieces: join when their footprints overlap by 30% of the smaller one
parent = list(range(len(core)))


def find(i):
    while parent[i] != i:
        parent[i] = parent[parent[i]]
        i = parent[i]
    return i


def overlap(p, q):
    w = min(p["x1"], q["x1"]) - max(p["x0"], q["x0"])
    h = min(p["y1"], q["y1"]) - max(p["y0"], q["y0"])
    return 0.0 if w <= 0 or h <= 0 else w * h / min(p["area"], q["area"])


cell = {}
for i, p in enumerate(core):
    for gx in range(int(p["x0"] // 2000), int(p["x1"] // 2000) + 1):
        for gy in range(int(p["y0"] // 2000), int(p["y1"] // 2000) + 1):
            cell.setdefault((gx, gy), []).append(i)
for lst in cell.values():
    for a_i in range(len(lst)):
        for b_i in range(a_i + 1, len(lst)):
            i, j = lst[a_i], lst[b_i]
            if find(i) != find(j) and overlap(core[i], core[j]) > 0.3:
                parent[find(i)] = find(j)

houses = {}
for i, p in enumerate(core):
    houses.setdefault(find(i), []).append(p)


def box(ps):
    return (min(p["x0"] for p in ps), max(p["x1"] for p in ps), min(p["y0"] for p in ps), max(p["y1"] for p in ps))


boxes = {k: box(v) for k, v in houses.items()}
# hanging lanterns and other lights join the building whose footprint holds their centre (the smallest such)
joined = 0
for p in light:
    best = None
    for k, (x0, x1, y0, y1) in boxes.items():
        if x0 <= p["cx"] <= x1 and y0 <= p["cy"] <= y1:
            area = (x1 - x0) * (y1 - y0)
            if best is None or area < best[0]:
                best = (area, k)
    if best:
        houses[best[1]].append(p); joined += 1

# the stone plinth or platform a building stands on goes with it (the one it overlaps most, if over half)
PLINTH = re.compile(r"FloorSet_V\d|MiniPavilionPlatform")
bases = 0
for p in [q for q in loose if PLINTH.search(q["name"])]:
    best = None
    for k, v in houses.items():
        if len(v) < 2:
            continue
        x0, x1, y0, y1 = box(v)
        hb = {"x0": x0, "x1": x1, "y0": y0, "y1": y1, "area": max(1.0, (x1 - x0) * (y1 - y0))}
        f = overlap(p, hb)
        if f > 0.5 and (best is None or f > best[0]):
            best = (f, k)
    if best:
        houses[best[1]].append(p); loose.remove(p); bases += 1

real = [v for v in houses.values() if len(v) >= 2]
singles = sum(1 for v in houses.values() if len(v) == 1)
real.sort(key=lambda v: -len(v))
lines = ["%d buildings of 2+ parts, %d single props, %d lanterns and %d plinths joined, %d ground/wall/tree pieces left loose"
         % (len(real), singles, joined, bases, len(loose))]
for n, v in enumerate(real):
    kinds = {}
    for p in v:
        k = re.sub(r"^SM_|_\d+$", "", p["name"])
        kinds[k] = kinds.get(k, 0) + 1
    x0, x1, y0, y1 = box(v)
    lines.append("House_%02d: %3d parts, %4.0f x %4.0f m at (%d,%d): %s" % (n + 1, len(v), (x1 - x0) / 100, (y1 - y0) / 100, (x0 + x1) / 2, (y0 + y1) / 2,
                 ", ".join("%s x%d" % kv for kv in sorted(kinds.items(), key=lambda kv: -kv[1])[:5])))
json.dump([{"n": n + 1, "labels": [p["a"].get_actor_label() for p in v]} for n, v in enumerate(real)],
          open(os.path.join(SAVED, "SickaHouses.json"), "w"))

if MODE == "apply":
    gu = unreal.ActorGroupingUtils.get()
    made = 0
    for n, v in enumerate(real):
        actors = [p["a"] for p in v]
        g = gu.group_actors(actors)
        if g:
            g.set_actor_label("SickaHouse_%02d" % (n + 1))
            g.set_folder_path("Hollowmere/SickaDynasty/Houses")
            for a in actors:
                a.set_folder_path("Hollowmere/SickaDynasty/Houses/SickaHouse_%02d" % (n + 1))
            made += 1
    lines.append("made %d groups" % made)
open(os.path.join(SAVED, "SickaHouses.log"), "w").write("\n".join(lines))
print("\n".join(lines[:60]))
