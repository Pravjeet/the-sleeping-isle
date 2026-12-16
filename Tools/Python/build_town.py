"""
Fills the open land of Hollowmere with old East-Asian style buildings from the SICKA DYNASTY pack:
houses and shrines line the roads laid by lay_roads.py, and hamlets fill the empty fields between them.
The roads themselves, a margin either side of them, the mission spots and the glade stay clear.

Headless:  UnrealEditor-Cmd <uproject> -run=pythonscript -script=Tools/Python/build_town.py ...
Rerunnable: deletes every actor labelled Town_* first.  Needs Saved/Roads.json (run lay_roads.py first)
and Saved/TownMeshes.json (the pack's meshes sorted into kinds, written by sort_pack.py).
"""
import json
import math
import os
import random

import unreal

MAP = "/Game/Maps/Island_Main"
SEA = -500.0
SAVED = unreal.Paths.project_saved_dir()
LOG = os.path.join(SAVED, "BuildTown.log")
IEL = unreal.IslandEditorLibrary
FOLDER = "Hollowmere/Town"
ROAD_CLEAR = 450.0          # building edge to road edge, at least
lines = []


def log(msg):
    lines.append(msg)
    unreal.log("[Town] " + msg)


les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
les.load_level(MAP)
removed = 0
for a in eas.get_all_level_actors():
    if a.get_actor_label().startswith("Town_") or a.get_actor_label().startswith("Dress_Village_House"):
        eas.destroy_actor(a)
        removed += 1
log("removed %d old town actors" % removed)
actors = eas.get_all_level_actors()
land = [a for a in actors if a.get_class().get_name() == "Landscape"][0]


def ground(x, y):
    return IEL.sample_landscape_height(land, x, y, IEL.get_procedural_height(x, y, SEA))


with open(os.path.join(SAVED, "Roads.json"), encoding="utf-8") as f:
    roads = json.load(f)
ROAD_HALF = roads["width"] * 0.5
road_pts = [(x, y) for r in roads["roads"] for x, y in r["points"]]
road_grid = {}
for x, y in road_pts:
    road_grid.setdefault((int(x // 2000), int(y // 2000)), []).append((x, y))


def road_dist(x, y):
    best = 1e9
    cx, cy = int(x // 2000), int(y // 2000)
    for dx in (-2, -1, 0, 1, 2):
        for dy in (-2, -1, 0, 1, 2):
            for px, py in road_grid.get((cx + dx, cy + dy), ()):
                d = (px - x) ** 2 + (py - y) ** 2
                if d < best:
                    best = d
    return math.sqrt(best)


with open(os.path.join(os.path.dirname(os.path.abspath(__file__)), "TownMeshes.json"), encoding="utf-8") as f:
    kinds = json.load(f)
MESHES = {}
for kind, paths in kinds.items():
    if kind.startswith("_"):
        continue
    MESHES[kind] = [m for m in (unreal.load_asset(p) for p in paths) if m]
    log("%s: %d meshes" % (kind, len(MESHES[kind])))


def footprint(mesh):
    bb = mesh.get_bounding_box()
    return (bb.max.x - bb.min.x, bb.max.y - bb.min.y, bb.max.z - bb.min.z)


# ------------------------------------------------------------------ keep-out: story spots, docks, the glade, the old dressing
keep = []
for a in actors:
    cls = a.get_class().get_name()
    l = a.get_actor_location()
    r = {"QuestTarget": 2200, "StoryNPC": 3000, "BoatDock": 3000, "RegionGate": 3500, "PlayerStart": 2500,
         "TravellerBike": 1500}.get(cls)
    if r:
        keep.append((l.x, l.y, r))
    elif cls == "StaticMeshActor" and a.get_actor_label().startswith("Dress_"):
        o, e = a.get_actor_bounds(False)
        keep.append((o.x, o.y, math.hypot(e.x, e.y) + 300))
keep.append((500, -500, 9500))                          # Hollow Glade + cabin
for i in range(9):                                      # Driftwood pier walkway
    keep.append((-49100 - i * 800, 0, 1200))
trees = []
for a in actors:
    for comp in a.get_components_by_class(unreal.InstancedStaticMeshComponent):
        sm = comp.static_mesh
        if not sm:
            continue
        bb = sm.get_bounding_box()
        if bb.max.z - bb.min.z < 400:
            continue
        for k in range(comp.get_instance_count()):
            t = comp.get_instance_transform(k, True)
            trees.append((t.translation.x, t.translation.y))
tree_grid = {}
for x, y in trees:
    tree_grid.setdefault((int(x // 2000), int(y // 2000)), []).append((x, y))
placed = []                                             # (x, y, r)


def clear_of_everything(x, y, r):
    for kx, ky, kr in keep:
        if (x - kx) ** 2 + (y - ky) ** 2 < (r + kr) ** 2:
            return False
    for px, py, pr in placed:
        if (x - px) ** 2 + (y - py) ** 2 < (r + pr) ** 2:
            return False
    if road_dist(x, y) < r + ROAD_HALF + ROAD_CLEAR:
        return False
    cx, cy = int(x // 2000), int(y // 2000)
    for dx in (-1, 0, 1):
        for dy in (-1, 0, 1):
            for tx, ty in tree_grid.get((cx + dx, cy + dy), ()):
                if (tx - x) ** 2 + (ty - y) ** 2 < (r * 0.8) ** 2:
                    return False
    return True


def site_ok(x, y, w, d, yaw):
    """Ground under the four corners and the middle: dry and flat enough. Returns base z or None."""
    c, s = math.cos(math.radians(yaw)), math.sin(math.radians(yaw))
    zs = []
    for u, v in ((0, 0), (0.5, 0.5), (0.5, -0.5), (-0.5, 0.5), (-0.5, -0.5), (0.5, 0), (-0.5, 0), (0, 0.5), (0, -0.5)):
        px = x + (u * w) * c - (v * d) * s
        py = y + (u * w) * s + (v * d) * c
        zs.append(ground(px, py))
    if min(zs) < SEA + 160:
        return None
    if max(zs) - min(zs) > 330.0:
        return None
    return min(zs)


def spawn(mesh, x, y, z_bottom, yaw, scale, label, group, cull):
    bb = mesh.get_bounding_box()
    rot = unreal.Rotator(roll=0.0, pitch=0.0, yaw=yaw)
    mid = unreal.Vector((bb.min.x + bb.max.x) * 0.5 * scale, (bb.min.y + bb.max.y) * 0.5 * scale, 0.0)
    off = rot.quaternion().rotate_vector(mid)
    loc = unreal.Vector(x - off.x, y - off.y, z_bottom - bb.min.z * scale)
    act = eas.spawn_actor_from_class(unreal.StaticMeshActor, loc, rot)
    comp = act.static_mesh_component
    comp.set_static_mesh(mesh)
    act.set_actor_scale3d(unreal.Vector(scale, scale, scale))
    comp.set_editor_property("ld_max_draw_distance", cull)
    act.set_actor_label("Town_%s_%s" % (group, label))
    act.set_folder_path(unreal.Name(FOLDER + "/" + group))
    return act


def try_building(kind, x, y, yaw, rnd, group, label, sink=25.0):
    if not MESHES.get(kind):
        return False
    mesh = rnd.choice(MESHES[kind])
    w, d, h = footprint(mesh)
    scale = 1.0
    r = math.hypot(w, d) * 0.5
    if not clear_of_everything(x, y, r + 150):
        return False
    z = site_ok(x, y, w * scale, d * scale, yaw)
    if z is None:
        return False
    spawn(mesh, x, y, z - sink, yaw, scale, label, group, 60000.0 if h > 900 else 40000.0)
    placed.append((x, y, r + 150))
    return True


rnd = random.Random(2027)
counts = {}

# ------------------------------------------------------------------ 1. streets: buildings facing the roads
for road in roads["roads"]:
    pts = road["points"]
    n_here = 0
    k = 4
    while k < len(pts) - 4:
        x0, y0 = pts[k - 1]
        x1, y1 = pts[k + 1]
        dx, dy = x1 - x0, y1 - y0
        ln = math.hypot(dx, dy) or 1.0
        fx, fy = dx / ln, dy / ln
        road_yaw = math.degrees(math.atan2(fy, fx))
        for side in (1, -1):
            if rnd.random() < 0.08:
                continue
            kind = rnd.choices(("house", "big", "shrine"), (0.65, 0.2, 0.15))[0]
            if not MESHES.get(kind):
                kind = "house"
            if not MESHES.get(kind):
                continue
            mesh_w, mesh_d, _ = footprint(MESHES[kind][0])
            setback = ROAD_HALF + ROAD_CLEAR + max(mesh_w, mesh_d) * 0.55 + rnd.uniform(100, 600)
            px = pts[k][0] - fy * side * setback
            py = pts[k][1] + fx * side * setback
            # the front of the pack's buildings faces -X or +X depending on the mesh; turn it toward the road
            yaw = road_yaw + (90.0 if side == 1 else -90.0) + kinds.get("_front_yaw", 0.0)
            if try_building(kind, px, py, yaw, rnd, "Street_" + road["name"], "%s_%d" % (kind, n_here)):
                n_here += 1
                counts[kind] = counts.get(kind, 0) + 1
            # a second row behind the first, so the streets read as a town rather than a single line
            if rnd.random() < 0.6:
                back = setback + 2300 + rnd.uniform(0, 500)
                bx = pts[k][0] - fy * side * back
                by = pts[k][1] + fx * side * back
                kind2 = rnd.choices(("house", "big", "shrine"), (0.55, 0.3, 0.15))[0]
                if try_building(kind2, bx, by, yaw, rnd, "Street_" + road["name"], "%s_back_%d" % (kind2, n_here)):
                    n_here += 1
                    counts[kind2] = counts.get(kind2, 0) + 1
        k += rnd.randint(5, 7)                        # 400 cm points: a plot every ~20-28 m
    log("road %s: %d buildings" % (road["name"], n_here))

# ------------------------------------------------------------------ 2. hamlets in the open fields
hamlets = 0
for attempt in range(12000):
    if hamlets >= 110:
        break
    x, y = rnd.uniform(-75000, 72000), rnd.uniform(-72000, 70000)
    if ground(x, y) < SEA + 250 or not clear_of_everything(x, y, 2500):
        continue
    d = road_dist(x, y)
    if d < 4000 or d > 26000:                         # near enough to ride to, far enough to fill a gap
        continue
    built = 0
    centre_yaw = rnd.uniform(0, 360)
    for b in range(rnd.randint(3, 7)):
        a = centre_yaw + b * rnd.uniform(50, 80)
        dist = rnd.uniform(1400, 3200) if b else 0.0
        bx, by = x + math.cos(math.radians(a)) * dist, y + math.sin(math.radians(a)) * dist
        face = math.degrees(math.atan2(y - by, x - bx)) if b else rnd.uniform(0, 360)
        kind = rnd.choices(("house", "big", "shrine"), (0.7, 0.15, 0.15))[0]
        if try_building(kind, bx, by, face + 90.0 + kinds.get("_front_yaw", 0.0), rnd, "Hamlet_%d" % hamlets, "%s_%d" % (kind, b)):
            built += 1
            counts[kind] = counts.get(kind, 0) + 1
    if built:
        hamlets += 1
log("hamlets: %d" % hamlets)

# ------------------------------------------------------------------ 3. small things: lanterns and props by the roads
props = 0
for road in roads["roads"]:
    pts = road["points"]
    for k in range(6, len(pts) - 6, 12):
        x0, y0 = pts[k - 1]
        x1, y1 = pts[k + 1]
        ln = math.hypot(x1 - x0, y1 - y0) or 1.0
        fx, fy = (x1 - x0) / ln, (y1 - y0) / ln
        side = 1 if (k // 12) % 2 else -1
        px = pts[k][0] - fy * side * (ROAD_HALF + 160)
        py = pts[k][1] + fx * side * (ROAD_HALF + 160)
        if not MESHES.get("lantern"):
            break
        mesh = rnd.choice(MESHES["lantern"])
        w, d, h = footprint(mesh)
        ok = all((px - kx) ** 2 + (py - ky) ** 2 > (kr + 200) ** 2 for kx, ky, kr in keep + placed)
        if not ok:
            continue
        spawn(mesh, px, py, ground(px, py) - 5, math.degrees(math.atan2(fy, fx)), 1.0, "Lantern_%d" % props, "Lanterns", 15000.0)
        props += 1
log("roadside lanterns: %d" % props)

les.save_current_level()
total = len([a for a in eas.get_all_level_actors() if a.get_actor_label().startswith("Town_")])
log("built: %s; %d town actors in all" % (counts, total))
with open(LOG, "w", encoding="utf-8") as f:
    f.write("\n".join(lines))
