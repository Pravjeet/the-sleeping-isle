"""
Seats the Sicka Dynasty town on the island ground (run after place_sicka_town.py, then re-run lay_roads.py).

The demo town was built as terraces on a hillside, so on perfectly flat ground the high terraces hang in the air
and the trees around it sink. This script:
  1. rasterises every floor, plaza tile and platform on a 1 m grid and sets the landscape under each to just below
     its top (so floors lie flush on land, never over or under it); gaps (courtyards, under stairs) are smoothed
     between the neighbouring floors and the untouched island ground at the edge,
  2. sets trees and other loose props that are not standing on a floor onto the new ground,
  3. re-seats the demo's grass and bushes on the new ground.
Log: Saved/FitTown.log
"""
import unreal, os, re, math

SAVED = unreal.Paths.project_saved_dir()
LOG = os.path.join(SAVED, "FitTown.log")
lines = []


def log(msg):
    lines.append(str(msg))
    unreal.log("[fit] " + str(msg))


les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
IEL = unreal.IslandEditorLibrary
def _open_map(path):
    # in the live editor the map is usually open already: reloading it would drop unsaved work
    w = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
    if not w or w.get_path_name().split(".")[0] != path:
        les.load_level(path)


_open_map("/Game/Maps/Island_Main")
acts = eas.get_all_level_actors()
land = [a for a in acts if a.get_class().get_name() == "Landscape"][0]


def ground(x, y):
    return IEL.sample_landscape_height(land, x, y, -1e6)


FLOOR = re.compile(r"Floor|MiniPavilionPlatform")
STAIR = re.compile(r"Stair")
STRUCT = re.compile(r"Floor|Stair|Stories|Wall|Pavilion|Roof|Column|Platform|Stall|Light|Shop|Bell|Fountain|Carriage|Dragon")

floors, stairs, others = [], [], []
for a in acts:
    if not a.get_actor_label().startswith("Sicka_") or a.get_class().get_name() != "StaticMeshActor":
        continue
    sm = a.static_mesh_component.static_mesh
    name = sm.get_name() if sm else ""
    o, e = a.get_actor_bounds(False)
    rec = (a, name, o, e)
    if FLOOR.search(name) and min(e.x, e.y) > 40:
        floors.append(rec)
    elif STAIR.search(name):
        stairs.append(rec)
    else:
        others.append(rec)
log("floors %d, stairs %d, other pieces %d" % (len(floors), len(stairs), len(others)))

# ------------------------------------------------------------------ 1. terrain grid (1 m cells)
CELL = 100.0
MARGIN = 3000.0
x0 = min(o.x - e.x for _, _, o, e in floors) - MARGIN
x1 = max(o.x + e.x for _, _, o, e in floors) + MARGIN
y0 = min(o.y - e.y for _, _, o, e in floors) - MARGIN
y1 = max(o.y + e.y for _, _, o, e in floors) + MARGIN
NR = int((x1 - x0) / CELL) + 1        # rows along world X
NC = int((y1 - y0) / CELL) + 1        # columns along world Y
log("grid %d x %d cells" % (NR, NC))
NAN = float("nan")
val = [[NAN] * NC for _ in range(NR)]
fixed = [[False] * NC for _ in range(NR)]
SINK = 12.0                           # terrain sits this far under a floor's top
for a, name, o, e in floors:
    top = o.z + e.z - SINK
    for i in range(max(0, int((o.x - e.x - x0) / CELL)), min(NR, int((o.x + e.x - x0) / CELL) + 1)):
        row = val[i]
        for j in range(max(0, int((o.y - e.y - y0) / CELL)), min(NC, int((o.y + e.y - y0) / CELL) + 1)):
            if not fixed[i][j] or top > row[j]:
                row[j] = top
                fixed[i][j] = True
# the ring keeps the island's own ground, so the shaped area blends into the land around it
ring = 2
base = ground((x0 + x1) / 2, (y0 + y1) / 2)
for i in range(NR):
    for j in range(NC):
        if i < ring or j < ring or i >= NR - ring or j >= NC - ring:
            val[i][j] = ground(x0 + i * CELL, y0 + j * CELL)
            fixed[i][j] = True
free = [(i, j) for i in range(NR) for j in range(NC) if not fixed[i][j]]
for i, j in free:
    val[i][j] = base
log("%d floor/ring cells fixed, %d cells to smooth" % (NR * NC - len(free), len(free)))
for it in range(160):                 # relax the free cells toward their neighbours' average
    for i, j in free:
        s = 0.0
        n = 0
        for di, dj in ((1, 0), (-1, 0), (0, 1), (0, -1)):
            s += val[i + di][j + dj]
            n += 1
        val[i][j] = s / n
target = [val[i][j] for i in range(NR) for j in range(NC)]
alpha = [1.0] * (NR * NC)
n = IEL.apply_height_grid(land, x0, y0, CELL, NC, NR, target, alpha)
log("landscape vertices changed: %d" % n)

# ------------------------------------------------------------------ 2. loose props onto the ground
snapped = 0
floor_cells = {}
for a, name, o, e in floors:
    for i in range(max(0, int((o.x - e.x - x0) / CELL)), min(NR, int((o.x + e.x - x0) / CELL) + 1)):
        for j in range(max(0, int((o.y - e.y - y0) / CELL)), min(NC, int((o.y + e.y - y0) / CELL) + 1)):
            floor_cells[(i, j)] = True
for a, name, o, e in others:
    if STRUCT.search(name):
        continue
    i, j = int((o.x - x0) / CELL), int((o.y - y0) / CELL)
    if floor_cells.get((i, j)):
        continue                       # stands on a floor, which is on the ground now
    g = ground(o.x, o.y)
    bottom = o.z - e.z
    if abs(bottom - g) > 30:
        l = a.get_actor_location()
        a.set_actor_location(unreal.Vector(l.x, l.y, l.z + (g - 5 - bottom)), False, False)
        snapped += 1
log("set %d trees and loose props on the ground" % snapped)

# ------------------------------------------------------------------ 3. grass and bushes
IFA = [a for a in acts if a.get_class().get_name() == "InstancedFoliageActor"]
moved = 0
for ifa in IFA:
    for comp in ifa.get_components_by_class(unreal.InstancedStaticMeshComponent):
        sm = comp.static_mesh
        cnt = comp.get_instance_count()
        if not sm or cnt == 0:
            continue
        keep, seat = [], []
        for k in range(cnt):
            t = comp.get_instance_transform(k, True)
            p = t.translation
            if x0 <= p.x <= x1 and y0 <= p.y <= y1 and "Hornbeam" not in sm.get_path_name():
                seat.append(t)
        if not seat:
            continue
        IEL.remove_foliage([sm], unreal.Vector2D(x0, y0), unreal.Vector2D(x1, y1))
        fixed_t = []
        for t in seat:
            p = t.translation
            fixed_t.append(unreal.Transform(unreal.Vector(p.x, p.y, ground(p.x, p.y) - 5), t.rotation.rotator(), t.scale3d))
        IEL.add_foliage(sm, fixed_t, 0.0, 12000.0, False)
        moved += len(fixed_t)
log("re-seated %d grass/bush instances" % moved)

# ------------------------------------------------------------------ report
bad = 0
for a, name, o, e in floors:
    gz = ground(o.x, o.y)
    if abs((o.z + e.z) - gz) > 60 and (o.z + e.z) > gz:
        bad += 1
log("floor pieces more than 60 cm above the ground at their centre (edge of a step): %d of %d" % (bad, len(floors)))
les.save_current_level()
log("saved")
with open(LOG, "w", encoding="utf-8") as f:
    f.write("\n".join(lines))
