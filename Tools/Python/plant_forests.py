"""
Plants natural forests in the green areas of the user's marked map (Saved/Markup/AreaGrid.json) as foliage instances.
Edges are ragged (noise on the distance to the area's border), there are clearings inside and a few lone trees
straggle out past the edge, so no forest reads as a shape. Roads, mission spots, the cabin glade, the town and the
sea stay clear. Ground cover is kept light and culled close for 4 GB graphics cards.
Log: Saved/Forests.log
"""
import unreal, os, json, math, random

SAVED = unreal.Paths.project_saved_dir()
LOG = os.path.join(SAVED, "Forests.log")
lines = []


def log(msg):
    lines.append(str(msg))
    unreal.log("[forests] " + str(msg))


les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
EAL = unreal.EditorAssetLibrary
IEL = unreal.IslandEditorLibrary
SEA = -500.0
les.load_level("/Game/Maps/Island_Main")

A = json.load(open(os.path.join(SAVED, "Markup", "AreaGrid.json")))
G = A["grid"]
N, O, C = A["n"], float(A["origin"]), float(A["cell"])
actors = eas.get_all_level_actors()
land = [a for a in actors if a.get_class().get_name() == "Landscape"][0]


def ground(x, y):
    return IEL.sample_landscape_height(land, x, y, SEA - 2000)


GEO = "/Game/EuropeanHornbeam/Geometry/SimpleWind/SM_EuropeanHornbeam_"
TREES = [EAL.load_asset(GEO + "Forest_%02d" % k) for k in range(1, 11)]
SAPLINGS = [EAL.load_asset(GEO + "Sapling_%02d" % k) for k in range(1, 9)]
SEEDLINGS = [EAL.load_asset(GEO + "Seedling_%02d" % k) for k in range(1, 6)]
all_meshes = TREES + SAPLINGS + SEEDLINGS
gone = IEL.remove_foliage(all_meshes, unreal.Vector2D(-1e6, -1e6), unreal.Vector2D(1e6, 1e6))
log("removed %d old hornbeam foliage instances" % gone)

# ------------------------------------------------------------------ what must stay clear
roads = json.load(open(os.path.join(SAVED, "Roads.json")))
road_pts = {}
for r in roads["roads"]:
    for x, y in r["points"]:
        road_pts.setdefault((int(x // 2000), int(y // 2000)), []).append((x, y))
ROAD_CLEAR = roads.get("width", 520) * 0.5 + 300

spots = []
for a in actors:
    cls = a.get_class().get_name()
    if cls in ("QuestTarget", "PlayerStart", "TravellerBike", "CabinDoor", "TravellerBoat", "RegionGate") or "DressRuin" in [str(t) for t in a.tags]:
        l = a.get_actor_location()
        spots.append((l.x, l.y, 1200.0))
GLADE = (500.0, -500.0, 6600.0)
town = [a for a in actors if a.get_actor_label() == "Region_SickaDynasty"][0]
tl = town.get_actor_location()
te = town.get_editor_property("bounds").get_editor_property("box_extent")


def blocked(x, y):
    if math.hypot(x - GLADE[0], y - GLADE[1]) < GLADE[2]:
        return True
    if abs(x - tl.x) < te.x and abs(y - tl.y) < te.y:
        return True
    for sx, sy, r in spots:
        if abs(x - sx) < r and abs(y - sy) < r and math.hypot(x - sx, y - sy) < r:
            return True
    cx, cy = int(x // 2000), int(y // 2000)
    for dx in (-1, 0, 1):
        for dy in (-1, 0, 1):
            for px, py in road_pts.get((cx + dx, cy + dy), ()):
                if (px - x) ** 2 + (py - y) ** 2 < ROAD_CLEAR * ROAD_CLEAR:
                    return True
    return False


# ------------------------------------------------------------------ how deep inside a green area each cell is (cells; negative outside)
green = [[G[i][j].startswith("green") for j in range(N)] for i in range(N)]
INF = 99
din = [[INF if green[i][j] else 0 for j in range(N)] for i in range(N)]
dout = [[0 if green[i][j] else INF for j in range(N)] for i in range(N)]
for D, inside in ((din, True), (dout, False)):
    for _ in range(2):   # two chamfer passes are plenty for these sizes
        for i in range(N):
            for j in range(N):
                if D[i][j] == 0:
                    continue
                for a, b, w in ((-1, 0, 1), (0, -1, 1), (-1, -1, 1.41), (-1, 1, 1.41)):
                    ii, jj = i + a, j + b
                    if 0 <= ii < N and 0 <= jj < N:
                        D[i][j] = min(D[i][j], D[ii][jj] + w)
        for i in range(N - 1, -1, -1):
            for j in range(N - 1, -1, -1):
                if D[i][j] == 0:
                    continue
                for a, b, w in ((1, 0, 1), (0, 1, 1), (1, 1, 1.41), (1, -1, 1.41)):
                    ii, jj = i + a, j + b
                    if 0 <= ii < N and 0 <= jj < N:
                        D[i][j] = min(D[i][j], D[ii][jj] + w)

rng = random.Random(1234)
LAT = {}


def lattice(i, j, s):
    k = (i, j, s)
    if k not in LAT:
        LAT[k] = rng.random() * 2 - 1
    return LAT[k]


def vnoise(x, y, scale, s=0):
    fx, fy = x / scale, y / scale
    i0, j0 = math.floor(fx), math.floor(fy)
    tx, ty = fx - i0, fy - j0
    tx, ty = tx * tx * (3 - 2 * tx), ty * ty * (3 - 2 * ty)
    a = lattice(i0, j0, s) * (1 - tx) + lattice(i0 + 1, j0, s) * tx
    b = lattice(i0, j0 + 1, s) * (1 - tx) + lattice(i0 + 1, j0 + 1, s) * tx
    return a * (1 - ty) + b * ty


def depth(x, y):
    """Signed depth into the forest in cells, bilinear between grid cells, plus ragged-edge noise."""
    fi, fj = (x - O) / C, (y - O) / C
    i, j = int(fi), int(fj)
    if i < 0 or j < 0 or i >= N - 1 or j >= N - 1:
        return -INF

    def s(a, b):
        return din[a][b] if green[a][b] else -dout[a][b]
    ti, tj = fi - i, fj - j
    v = (s(i, j) * (1 - ti) + s(i + 1, j) * ti) * (1 - tj) + (s(i, j + 1) * (1 - ti) + s(i + 1, j + 1) * ti) * tj
    return v + vnoise(x, y, 4000, 1) * 2.6 + vnoise(x, y, 1300, 2) * 0.9


def smooth(e0, e1, x):
    t = min(1.0, max(0.0, (x - e0) / (e1 - e0)))
    return t * t * (3 - 2 * t)


def density(x, y):
    d = depth(x, y)
    if d < -4:
        return 0.0
    f = smooth(-1.5, 2.5, d)                 # thins out toward a ragged edge
    if d < 0:
        f = max(f, 0.05)                     # the odd straggler beyond the edge
    clearing = vnoise(x, y, 5200, 3)
    f *= smooth(-0.62, -0.30, clearing)      # glades and clearings inside the wood
    f *= 0.75 + 0.25 * vnoise(x, y, 2200, 4)  # denser and thinner patches
    return max(0.0, f)


def scatter(spacing, accept, make):
    """Jittered grid over the whole island; keeps a point with probability accept*density."""
    out = []
    lo, hi = O + C, O + (N - 2) * C
    steps = int((hi - lo) / spacing)
    for a in range(steps):
        for b in range(steps):
            x = lo + (a + rng.random()) * spacing
            y = lo + (b + rng.random()) * spacing
            f = density(x, y)
            if f <= 0 or rng.random() > f * accept:
                continue
            if blocked(x, y):
                continue
            z = ground(x, y)
            if z < SEA + 180:
                continue
            slope = max(abs(ground(x + 300, y) - z), abs(ground(x, y + 300) - z)) / 300.0
            if slope > 0.7:
                continue
            out.append(make(x, y, z - 15, f))
    return out


def tf(x, y, z, s):
    return unreal.Transform(unreal.Vector(x, y, z), unreal.Rotator(roll=0, pitch=0, yaw=rng.uniform(0, 360)), unreal.Vector(s, s, s))


trees = scatter(900, 1.0, lambda x, y, z, f: tf(x, y, z, rng.uniform(1.0, 1.95)))
saplings = scatter(800, 0.85, lambda x, y, z, f: tf(x, y, z, rng.uniform(1.0, 1.9)))
seedlings = scatter(380, 0.18, lambda x, y, z, f: tf(x, y, z, rng.uniform(0.8, 1.2)))
log("candidates: %d trees, %d saplings, %d seedlings" % (len(trees), len(saplings), len(seedlings)))


def spread(items, meshes, cull0, cull1, collide):
    groups = [[] for _ in meshes]
    for t in items:
        groups[rng.randrange(len(meshes))].append(t)
    n = 0
    for m, g in zip(meshes, groups):
        n += IEL.add_foliage(m, g, cull0, cull1, collide)
    return n


log("planted %d trees" % spread(trees, TREES, 0, 0, True))           # trees stay visible to the horizon (only ~3k)
log("planted %d saplings" % spread(saplings, SAPLINGS, 0, 30000, False))
log("planted %d seedlings" % spread(seedlings, SEEDLINGS, 0, 6000, False))
les.save_current_level()
log("saved")
with open(LOG, "w", encoding="utf-8") as f:
    f.write("\n".join(lines))
