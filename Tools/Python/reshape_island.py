"""
Reshapes Island_Main after the user's marked-up map (Saved/Markup):
  * black areas sink into the sea (ragged, natural shoreline; mission spots are protected),
  * the scattered SICKA town houses and lanterns go,
  * the box-shaped PCG forests go (plant_forests.py replants them in the green areas),
  * SICKA DYNASTY's own demo town (MAP_Demo, all of it but its sky and sun) is set down in the red area on flattened ground,
  * the four mission spots that stood in the black areas move: two nearby, two into the SICKA town,
  * a "Sicka Dynasty" region marks the town on the map; the map is framed tighter around the island.
Inputs: Saved/Markup/AreaGrid.json (labels on a 10 m grid), Saved/Markup/Plan.json (town and moved spots).
Log: Saved/Reshape.log
"""
import unreal, os, json, math, random

SAVED = unreal.Paths.project_saved_dir()
LOG = os.path.join(SAVED, "Reshape.log")
lines = []


def log(msg):
    lines.append(str(msg))
    unreal.log("[reshape] " + str(msg))


les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
IEL = unreal.IslandEditorLibrary
SEA = -500.0
les.load_level("/Game/Maps/Island_Main")

A = json.load(open(os.path.join(SAVED, "Markup", "AreaGrid.json")))
PLAN = json.load(open(os.path.join(SAVED, "Markup", "Plan.json")))
G = A["grid"]
N, O, C = A["n"], float(A["origin"]), float(A["cell"])


def to_world(i, j):
    return O + i * C, O + j * C


actors = eas.get_all_level_actors()
land = [a for a in actors if a.get_class().get_name() == "Landscape"][0]


def ground(x, y):
    return IEL.sample_landscape_height(land, x, y, SEA - 2000)


H = [[ground(*to_world(i, j)) for j in range(N)] for i in range(N)]
log("sampled heights")

# ------------------------------------------------------------------ 1. remove the scattered town and the box forests
removed = 0
for a in actors:
    lab = a.get_actor_label()
    if lab.startswith("Town_") or lab.startswith("Dress_Village_House"):
        eas.destroy_actor(a); removed += 1
log("removed %d scattered SICKA houses and lanterns" % removed)
for a in eas.get_all_level_actors():
    if a.get_class().get_name() == "PCGVolume":
        log("removed forest volume " + a.get_actor_label())
        eas.destroy_actor(a)

# ------------------------------------------------------------------ 2. move the mission spots out of the black areas
actors = eas.get_all_level_actors()
moved_to = {}
for key, dst in PLAN["move"].items():
    tgt = [a for a in actors if a.get_actor_label() == key]
    if not tgt:
        log("missing " + key); continue
    t = tgt[0]
    src = t.get_actor_location()
    lift = src.z - ground(src.x, src.y)
    group = [a for a in actors if a is not t and a.get_class().get_name() in ("StaticMeshActor", "BlockingVolume")
             and math.hypot(a.get_actor_location().x - src.x, a.get_actor_location().y - src.y) < 600
             and not a.get_actor_label().startswith("Road_")]
    moved_to[key] = (dst["x"], dst["y"], dst.get("z"), lift, src, [t] + group)
    log("%s: %d actors from (%d,%d) to (%d,%d)" % (key, 1 + len(group), src.x, src.y, dst["x"], dst["y"]))

# ------------------------------------------------------------------ 3. terrain: sink the black areas, flatten the town ground
protect = []
for a in actors:
    cls = a.get_class().get_name()
    if cls in ("QuestTarget", "PlayerStart", "TravellerBike", "PrincessCharacter", "CabinDoor") or "DressRuin" in [str(t) for t in a.tags]:
        if a.get_actor_label() in PLAN["move"]:
            continue
        l = a.get_actor_location()
        protect.append((l.x, l.y))
for key, (x, y, z, lift, src, grp) in moved_to.items():
    protect.append((x, y))
log("%d protected spots" % len(protect))

rng = random.Random(7)
LAT = {}


def lattice(i, j):
    k = (i, j)
    if k not in LAT:
        LAT[k] = rng.random() * 2 - 1
    return LAT[k]


def vnoise(x, y, scale):
    fx, fy = x / scale, y / scale
    i0, j0 = math.floor(fx), math.floor(fy)
    tx, ty = fx - i0, fy - j0
    tx, ty = tx * tx * (3 - 2 * tx), ty * ty * (3 - 2 * ty)
    a = lattice(i0, j0) * (1 - tx) + lattice(i0 + 1, j0) * tx
    b = lattice(i0, j0 + 1) * (1 - tx) + lattice(i0 + 1, j0 + 1) * tx
    return a * (1 - ty) + b * ty


def blur(m):
    out = [[0.0] * N for _ in range(N)]
    for i in range(N):
        for j in range(N):
            s = n = 0
            for a in (-1, 0, 1):
                for b in (-1, 0, 1):
                    ii, jj = i + a, j + b
                    if 0 <= ii < N and 0 <= jj < N:
                        s += m[ii][jj]; n += 1
            out[i][j] = s / n
    return out


black = [[1.0 if G[i][j].startswith("black") else 0.0 for j in range(N)] for i in range(N)]
soft = blur(blur(black))


def smooth(e0, e1, x):
    t = min(1.0, max(0.0, (x - e0) / (e1 - e0)))
    return t * t * (3 - 2 * t)


TZ = [0.0] * (N * N)
AL = [0.0] * (N * N)
sunk = 0
for i in range(N):
    for j in range(N):
        x, y = to_world(i, j)
        if soft[i][j] <= 0.0 or H[i][j] < SEA - 1500:
            continue
        nz = vnoise(x, y, 6000) * 0.55 + vnoise(x, y, 2500) * 0.25
        a = min(1.0, max(0.0, (soft[i][j] - 0.5) * 2.2 + 0.5 + nz * 0.45))
        for px, py in protect:
            a *= smooth(3500, 7000, math.hypot(x - px, y - py))
        if a > 0:
            TZ[i * N + j] = SEA - 2200
            AL[i * N + j] = a
            if a > 0.5:
                sunk += 1
log("black: %d cells sink" % sunk)

T = PLAN["town"]
yaw = math.radians(T["yaw"])
cs, sn = math.cos(yaw), math.sin(yaw)
U0, U1, V0, V1 = -12804, 9859, -10445, 14903          # MAP_Demo mesh bounds (local)
flat_z = T["z"] - 12


def town_local(x, y):
    dx, dy = x - T["x"], y - T["y"]
    return T["cx"] + dx * cs + dy * sn, T["cy"] - dx * sn + dy * cs


flat = 0
for i in range(N):
    for j in range(N):
        x, y = to_world(i, j)
        u, v = town_local(x, y)
        d = max(U0 - u, u - U1, V0 - v, v - V1, 0.0)   # distance outside the footprint along the axes
        a = 1.0 - smooth(1500, 7000, d)
        if a > 0:
            TZ[i * N + j] = flat_z
            AL[i * N + j] = a
            flat += 1
log("town: %d cells flattened to z=%d" % (flat, flat_z))
changed = IEL.apply_height_grid(land, O, O, C, N, N, TZ, AL)
log("landscape vertices changed: %d" % changed)

# ------------------------------------------------------------------ 4. set the moved spots on the new ground
for key, (x, y, z, lift, src, grp) in moved_to.items():
    if z is None:
        z = ground(x, y) + lift
    d = unreal.Vector(x - src.x, y - src.y, z - src.z)
    for a in grp:
        a.set_actor_location(a.get_actor_location() + d, False, False)
    log("%s now at (%d,%d,%d)" % (key, x, y, z))

# ------------------------------------------------------------------ 6. regions: the town gets its own, Lighthouse Point steps back from it
reg = eas.spawn_actor_from_class(unreal.RegionVolume, unreal.Vector(T["x"], T["y"], 0), unreal.Rotator(0, 0, 0))
reg.set_actor_label("Region_SickaDynasty")
reg.set_folder_path("Regions")
reg.set_editor_property("region_id", unreal.Name("SickaDynasty"))
ex = abs((U1 - U0) / 2 * cs) + abs((V1 - V0) / 2 * sn) + 2000
ey = abs((U1 - U0) / 2 * sn) + abs((V1 - V0) / 2 * cs) + 2000
reg.get_editor_property("bounds").set_box_extent(unreal.Vector(ex, ey, 40000))
log("Region_SickaDynasty extent (%d,%d)" % (ex, ey))
town_ymax = T["y"] + ey
for a in eas.get_all_level_actors():
    if a.get_actor_label() == "Region_LighthousePoint":
        l = a.get_actor_location()
        b = a.get_editor_property("bounds")
        e = b.get_editor_property("box_extent")
        y0, y1 = max(l.y - e.y, town_ymax + 200), l.y + e.y
        a.set_actor_location(unreal.Vector(l.x, (y0 + y1) / 2, l.z), False, False)
        b.set_box_extent(unreal.Vector(e.x, (y1 - y0) / 2, e.z))
        log("Region_LighthousePoint now y %d..%d" % (y0, y1))

# ------------------------------------------------------------------ 7. frame the map tighter (less sea)
xs, ys = [], []
for i in range(0, N, 2):
    for j in range(0, N, 2):
        x, y = to_world(i, j)
        if ground(x, y) > SEA + 50:
            xs.append(x); ys.append(y)
cx, cy = (min(xs) + max(xs)) / 2, (min(ys) + max(ys)) / 2
size = max(max(xs) - min(xs), max(ys) - min(ys)) * 1.12
for a in eas.get_all_level_actors():
    if a.get_class().get_name() == "IslandMapCapture":
        a.set_actor_location(unreal.Vector(cx, cy, 0), False, False)
        a.set_editor_property("map_world_size", size)
        log("map frame centre (%d,%d) size %d (was 220000)" % (cx, cy, size))

les.save_current_level()
log("saved")
with open(LOG, "w", encoding="utf-8") as f:
    f.write("\n".join(lines))
