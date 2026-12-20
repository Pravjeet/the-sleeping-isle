"""
Lays a network of gravel roads from the Driftwood pier to every mission area of Hollowmere.

Headless:  UnrealEditor-Cmd <uproject> -run=pythonscript -script=Tools/Python/lay_roads.py ...
Rerunnable: deletes every actor labelled Road_* first.
Writes Saved/Roads.json (the centre lines) so the town builder can keep the roads clear,
and Saved/LayRoads.log.

Routing: A* on a 10 m grid over the landscape. Cost grows with the slope, water and anything solid
(rocks, ruins, houses, trees) is avoided. Destinations are joined one by one to the nearest point of the
network already laid, nearest first, so the roads branch like a tree from the pier.
"""
import heapq
import json
import math
import os

import unreal

MAP = "/Game/Maps/Island_Main"
SEA = -500.0
CELL = 500.0                      # 5 m grid on the halved island (was 10 m)
EXTENT = 46000.0                 # island halved 2026-12-20 (was 92000)
ROAD_WIDTH = 520.0
STEP = 400.0
LOG = os.path.join(unreal.Paths.project_saved_dir(), "LayRoads.log")
JSON_OUT = os.path.join(unreal.Paths.project_saved_dir(), "Roads.json")
IEL = unreal.IslandEditorLibrary
lines = []


def log(msg):
    lines.append(msg)
    unreal.log("[Roads] " + msg)


les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
def _open_map(path):
    # in the live editor the map is usually open already: reloading it would drop unsaved work
    w = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
    if not w or w.get_path_name().split(".")[0] != path:
        les.load_level(path)


_open_map(MAP)
removed = 0
for a in eas.get_all_level_actors():
    if a.get_actor_label().startswith("Road_"):
        eas.destroy_actor(a)
        removed += 1
log("removed %d old road actors" % removed)
actors = eas.get_all_level_actors()
land = [a for a in actors if a.get_class().get_name() == "Landscape"][0]


def ground(x, y):
    return IEL.sample_landscape_height(land, x, y, IEL.get_procedural_height(x, y, SEA))


# ------------------------------------------------------------------ material
def make_material():
    path = "/Game/Hollowmere/Materials/M_Road"
    if unreal.EditorAssetLibrary.does_asset_exist(path):
        unreal.EditorAssetLibrary.delete_asset(path)
    mel = unreal.MaterialEditingLibrary
    tools = unreal.AssetToolsHelpers.get_asset_tools()
    mat = tools.create_asset("M_Road", "/Game/Hollowmere/Materials", unreal.Material, unreal.MaterialFactoryNew())
    mat.set_editor_property("blend_mode", unreal.BlendMode.BLEND_OPAQUE)
    mat.set_editor_property("opacity_mask_clip_value", 0.4)
    mat.set_editor_property("used_with_spline_meshes", True)

    def node(cls, x, y):
        return mel.create_material_expression(mat, cls, x, y)

    # world-aligned UVs: the gravel keeps its size however long a segment is
    wp = node(unreal.MaterialExpressionWorldPosition, -1400, 0)
    rg = node(unreal.MaterialExpressionComponentMask, -1250, 0)
    rg.set_editor_property("r", True)
    rg.set_editor_property("g", True)
    div = node(unreal.MaterialExpressionDivide, -1100, 0)
    div.set_editor_property("const_b", 420.0)
    mel.connect_material_expressions(wp, "", rg, "")
    mel.connect_material_expressions(rg, "", div, "a")

    diff = node(unreal.MaterialExpressionTextureSample, -900, -200)
    diff.set_editor_property("texture", unreal.load_asset("/Game/StarterContent/Textures/T_Ground_Gravel_D"))
    mel.connect_material_expressions(div, "", diff, "UVs")
    nrm = node(unreal.MaterialExpressionTextureSample, -900, 200)
    nrm.set_editor_property("texture", unreal.load_asset("/Game/StarterContent/Textures/T_Ground_Gravel_N"))
    nrm.set_editor_property("sampler_type", unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL)
    mel.connect_material_expressions(div, "", nrm, "UVs")

    tint = node(unreal.MaterialExpressionConstant3Vector, -900, -400)
    tint.set_editor_property("constant", unreal.LinearColor(1.15, 0.95, 0.72, 1.0))
    mul = node(unreal.MaterialExpressionMultiply, -600, -300)
    mel.connect_material_expressions(diff, "RGB", mul, "a")
    mel.connect_material_expressions(tint, "", mul, "b")
    mel.connect_material_property(mul, "", unreal.MaterialProperty.MP_BASE_COLOR)
    mel.connect_material_property(nrm, "RGB", unreal.MaterialProperty.MP_NORMAL)
    rough = node(unreal.MaterialExpressionConstant, -600, -100)
    rough.set_editor_property("r", 0.92)
    mel.connect_material_property(rough, "", unreal.MaterialProperty.MP_ROUGHNESS)

    # ragged edges: fade out across the outer part of the width, broken up by the gravel texture
    uv = node(unreal.MaterialExpressionTextureCoordinate, -1400, 500)
    both = []
    for ch, yy in (("r", 450), ("g", 600)):
        m = node(unreal.MaterialExpressionComponentMask, -1250, yy)
        m.set_editor_property(ch, True)
        mel.connect_material_expressions(uv, "", m, "")
        sub = node(unreal.MaterialExpressionSubtract, -1100, yy)
        sub.set_editor_property("const_b", 0.5)
        mel.connect_material_expressions(m, "", sub, "a")
        ab = node(unreal.MaterialExpressionAbs, -950, yy)
        mel.connect_material_expressions(sub, "", ab, "")
        both.append(ab)
    # on the spline-mesh plane U runs across the road, so U shapes the edge
    edge = node(unreal.MaterialExpressionOneMinus, -800, 600)
    mul2 = node(unreal.MaterialExpressionMultiply, -800, 700)
    mul2.set_editor_property("const_b", 2.0)
    mel.connect_material_expressions(both[0], "", mul2, "a")
    mel.connect_material_expressions(mul2, "", edge, "")
    gain = node(unreal.MaterialExpressionMultiply, -650, 600)
    gain.set_editor_property("const_b", 3.5)
    mel.connect_material_expressions(edge, "", gain, "a")
    noise = node(unreal.MaterialExpressionMultiply, -650, 750)
    noise.set_editor_property("const_b", 1.1)
    mel.connect_material_expressions(diff, "R", noise, "a")
    add = node(unreal.MaterialExpressionAdd, -500, 650)
    mel.connect_material_expressions(gain, "", add, "a")
    mel.connect_material_expressions(noise, "", add, "b")
    off = node(unreal.MaterialExpressionSubtract, -350, 650)
    off.set_editor_property("const_b", 0.55)
    mel.connect_material_expressions(add, "", off, "a")
    # (solid road: the edge fade showed up as seams between segments)

    mel.recompile_material(mat)
    unreal.EditorAssetLibrary.save_loaded_asset(mat)
    return mat


ROAD_MAT = make_material()
PLANE = unreal.load_asset("/Engine/BasicShapes/Plane")

# ------------------------------------------------------------------ grid
N = int(2 * EXTENT / CELL) + 1


def to_cell(x, y):
    return int(round((x + EXTENT) / CELL)), int(round((y + EXTENT) / CELL))


def to_world(i, j):
    return i * CELL - EXTENT, j * CELL - EXTENT


H = [[0.0] * N for _ in range(N)]
for i in range(N):
    for j in range(N):
        H[i][j] = ground(*to_world(i, j))
log("sampled %dx%d heights" % (N, N))

GLADE = (250.0, -250.0, 3000.0)          # the cabin clearing (halved island; the Thorn Wall stands 35 m out)
blocked = [[0.0] * N for _ in range(N)]     # extra cost multiplier per cell (0 = none)


def block_disc(x, y, r, weight):
    ci, cj = to_cell(x, y)
    k = int(r / CELL) + 1
    for i in range(max(0, ci - k), min(N, ci + k + 1)):
        for j in range(max(0, cj - k), min(N, cj + k + 1)):
            wx, wy = to_world(i, j)
            if math.hypot(wx - x, wy - y) <= r:
                blocked[i][j] = max(blocked[i][j], weight)


solid = 0
for a in actors:
    cls = a.get_class().get_name()
    if cls not in ("StaticMeshActor",):
        continue
    o, e = a.get_actor_bounds(False)
    r = math.hypot(e.x, e.y)
    if r < 60 or r > 4000 or e.z < 40:
        continue
    block_disc(o.x, o.y, r + 250, 40.0)
    solid += 1
trees = 0
tree_list = []
for a in actors:
    for comp in a.get_components_by_class(unreal.InstancedStaticMeshComponent):
        sm = comp.static_mesh
        if not sm:
            continue
        bb = sm.get_bounding_box()
        if bb.max.z - bb.min.z < 400:            # grass, flowers, bushes: drive through them
            continue
        n = comp.get_instance_count()
        for k in range(n):
            t = comp.get_instance_transform(k, True)
            block_disc(t.translation.x, t.translation.y, 450, 6.0)
            tree_list.append((comp, k, t.translation.x, t.translation.y))
            trees += 1
log("obstacles: %d props, %d instanced (trees, foliage)" % (solid, trees))

NEIGH = [(1, 0), (-1, 0), (0, 1), (0, -1), (1, 1), (1, -1), (-1, 1), (-1, -1)]


def in_glade(i, j):
    x, y = to_world(i, j)
    return math.hypot(x - GLADE[0], y - GLADE[1]) < GLADE[2]


def passable(i, j):
    return H[i][j] > SEA + 15


def nearest_passable(x, y):
    ci, cj = to_cell(x, y)
    best = None
    for r in range(0, 16):
        for i in range(ci - r, ci + r + 1):
            for j in range(cj - r, cj + r + 1):
                if 0 <= i < N and 0 <= j < N and passable(i, j) and blocked[i][j] < 30:
                    d = abs(i - ci) + abs(j - cj)
                    if best is None or d < best[0]:
                        best = (d, i, j)
        if best:
            return best[1], best[2]
    return ci, cj


def astar(start, goals, allow_glade=False):
    """Cheapest path from start to any cell in goals (a set). Returns list of cells start..goal."""
    gi = [g[0] for g in goals]
    gj = [g[1] for g in goals]

    def h(c):
        # admissible-ish: straight distance to the nearest goal
        return min(math.hypot(c[0] - a, c[1] - b) for a, b in zip(gi[::max(1, len(gi) // 200)], gj[::max(1, len(gj) // 200)])) * CELL

    openq = [(0.0, 0.0, start)]
    came = {start: None}
    cost = {start: 0.0}
    while openq:
        _, g, cur = heapq.heappop(openq)
        if cur in goals:
            path = []
            while cur:
                path.append(cur)
                cur = came[cur]
            return path
        if g > cost.get(cur, 1e30):
            continue
        ci, cj = cur
        for di, dj in NEIGH:
            ni, nj = ci + di, cj + dj
            if not (0 <= ni < N and 0 <= nj < N) or not passable(ni, nj):
                continue
            nxt = (ni, nj)
            if not allow_glade and in_glade(ni, nj) and nxt not in goals:
                continue
            dist = CELL * (1.4142 if di and dj else 1.0)
            grade = abs(H[ni][nj] - H[ci][cj]) / dist
            c = dist * (1.0 + 30.0 * grade * grade + (60.0 if grade > 0.3 else 0.0) + blocked[ni][nj])
            if H[ni][nj] < SEA + 100:                 # wet sand: allowed, not liked
                c *= 1.6
            ng = g + c
            if ng < cost.get(nxt, 1e30):
                cost[nxt] = ng
                came[nxt] = cur
                heapq.heappush(openq, (ng + h(nxt) * 0.9, ng, nxt))
    return None


# ------------------------------------------------------------------ destinations
targets = {}
for a in actors:
    cls = a.get_class().get_name()
    l = a.get_actor_location()
    if cls == "QuestTarget":
        targets[a.get_actor_label()] = (l.x, l.y)
    elif cls == "StaticMeshActor" and "DressRuin" in [str(t) for t in a.tags]:
        targets["Ruin_" + a.get_actor_label()] = (l.x, l.y)

DEST = [
    ("CastawayCamp", "Reach_CastawayCamp"),
    ("Lighthouse", "Reach_Lighthouse"),
    ("ThornWall", "Reach_ThornWall"),
    ("CarvedEye", "Stone_CarvedEye"),
    ("HermitHut", "Reach_HermitHut"),
    ("OldWell", "Landmark_OldWell"),
    ("TwinStones", "Landmark_TwinStones"),
    ("FallenOak", "Landmark_FallenOak"),
    ("BlueLantern", "BlueLantern_2"),
    ("Wreck", "Wreck_GullsMercy"),
]
for k in sorted(targets):
    if k.startswith("Ruin_"):
        DEST.append((k, k))
dests = [(name, targets[key]) for name, key in DEST if key in targets]
log("destinations: " + ", ".join(n for n, _ in dests))

HUB = (-23250.0, 300.0)                           # the village square by the pier head
network = {nearest_passable(*HUB)}
legs = []
pending = list(dests)
while pending:
    # nearest destination to the network first
    def dnet(item):
        cx, cy = to_cell(*item[1])
        return min(math.hypot(cx - a, cy - b) for a, b in network)
    pending.sort(key=dnet)
    name, (tx, ty) = pending.pop(0)
    start = nearest_passable(tx, ty)
    if start in network:
        log("%s is already on the road" % name)
        continue
    path = astar(start, network)
    if not path:
        log("NO ROUTE to %s" % name)
        continue
    path.reverse()                                # network junction .. destination
    legs.append((name, path))
    network.update(path)
    log("road to %s: %d cells" % (name, len(path)))

# the last stretch inside the glade: thorn wall to the cabin, opened by the braziers
if "Reach_ThornWall" in targets and "Reach_Cabin" in targets:
    s = nearest_passable(*targets["Reach_Cabin"])
    p = astar(s, network, allow_glade=True)
    if p:
        p.reverse()
        legs.append(("Cabin", p))
        network.update(p)
        log("road to Cabin: %d cells" % len(p))


# ------------------------------------------------------------------ smooth, drape and spawn
def chaikin(pts, it=3):
    for _ in range(it):
        out = [pts[0]]
        for a, b in zip(pts, pts[1:]):
            out.append((0.75 * a[0] + 0.25 * b[0], 0.75 * a[1] + 0.25 * b[1]))
            out.append((0.25 * a[0] + 0.75 * b[0], 0.25 * a[1] + 0.75 * b[1]))
        out.append(pts[-1])
        pts = out
    return pts


def resample(pts, step):
    out = [pts[0]]
    carry = 0.0
    for a, b in zip(pts, pts[1:]):
        seg = math.hypot(b[0] - a[0], b[1] - a[1])
        d = step - carry
        while d <= seg:
            t = d / seg
            out.append((a[0] + (b[0] - a[0]) * t, a[1] + (b[1] - a[1]) * t))
            d += step
        carry = seg - (d - step)
    if math.hypot(out[-1][0] - pts[-1][0], out[-1][1] - pts[-1][1]) > step * 0.3:
        out.append(pts[-1])
    return out


json_roads = []
total_len = 0.0
for name, cells in legs:
    pts = [to_world(*c) for c in cells]
    pts = resample(chaikin(pts), STEP)
    world, rolls = [], []
    half = ROAD_WIDTH * 0.5
    for k, (x, y) in enumerate(pts):
        a = pts[max(0, k - 1)]
        b = pts[min(len(pts) - 1, k + 1)]
        dx, dy = b[0] - a[0], b[1] - a[1]
        ln = math.hypot(dx, dy) or 1.0
        rx, ry = -dy / ln, dx / ln                 # right-hand side (UE: +Y right of +X)
        zc = ground(x, y)
        zr = ground(x + rx * half, y + ry * half)
        zl = ground(x - rx * half, y - ry * half)
        zq = max(ground(x + rx * half * 0.5, y + ry * half * 0.5), ground(x - rx * half * 0.5, y - ry * half * 0.5))
        world.append(unreal.Vector(x, y, max(zc, zq, (zl + zr) * 0.5) + 9.0))
        rolls.append(max(-22.0, min(22.0, math.degrees(math.atan2(zr - zl, ROAD_WIDTH)))))
    for k in range(1, len(world)):
        total_len += math.hypot(world[k].x - world[k - 1].x, world[k].y - world[k - 1].y)
    act = eas.spawn_actor_from_class(unreal.IslandRoad, world[0], unreal.Rotator(roll=0.0, pitch=0.0, yaw=0.0))
    act.set_editor_property("mesh", PLANE)
    act.set_editor_property("material", ROAD_MAT)
    act.set_editor_property("width", ROAD_WIDTH)
    act.set_editor_property("rolls", rolls)
    act.set_editor_property("points", world)
    act.set_actor_label("Road_" + name)
    act.set_folder_path(unreal.Name("Hollowmere/Roads"))
    json_roads.append({"name": name, "points": [[round(p.x), round(p.y)] for p in world]})

with open(JSON_OUT, "w", encoding="utf-8") as f:
    json.dump({"width": ROAD_WIDTH, "roads": json_roads}, f)
les.save_current_level()
log("laid %d roads, %.1f km in all" % (len(legs), total_len / 100000.0))
with open(LOG, "w", encoding="utf-8") as f:
    f.write("\n".join(lines))

# ------------------------------------------------------------------ clear the trees standing on a road
clear_r = ROAD_WIDTH * 0.5 + 250.0
cell_pts = {}
for r in json_roads:
    for x, y in r["points"]:
        cell_pts.setdefault((int(x // 2000), int(y // 2000)), []).append((x, y))
doomed = {}
for comp, k, x, y in tree_list:
    cx, cy = int(x // 2000), int(y // 2000)
    hit = False
    for dx in (-1, 0, 1):
        for dy in (-1, 0, 1):
            for px, py in cell_pts.get((cx + dx, cy + dy), ()):
                if (px - x) ** 2 + (py - y) ** 2 < clear_r * clear_r:
                    hit = True
                    break
            if hit:
                break
        if hit:
            break
    if hit:
        doomed.setdefault(comp, []).append(k)
cleared = 0
for comp, idx in doomed.items():
    for k in sorted(idx, reverse=True):
        if comp.remove_instance(k):
            cleared += 1
les.save_current_level()
log("cleared %d trees off the roads" % cleared)
with open(LOG, "w", encoding="utf-8") as f:
    f.write("\n".join(lines))
