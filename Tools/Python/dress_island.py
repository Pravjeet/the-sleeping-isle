"""Dresses the empty parts of Island_Main (headless; re-runnable: everything labelled Dress_* is replaced).

    UnrealEditor-Cmd.exe PCGCabin.uproject -run=pythonscript -script=<this file>

- Driftwood Cove fishing village beside the pier: small A-frame houses (scaled copies of the cabin's own pieces),
  crates, a fire pit, and the motorbike parked at the head of the pier,
- ancient ruins on the open plains: a ring of columns (some fallen), broken walls, cracked paving, a statue, rubble,
- rock outcrops over the open land and along the beaches.
Only Starter Content and the cabin meshes are used, so nothing has to be downloaded.
Writes Saved/DressIsland.log.
"""
import math
import os
import random
import unreal

MAP = "/Game/Maps/Island_Main"
SEA = -500.0
M = 100.0
FOLDER = "Hollowmere/Dressing"
LOG = os.path.join(unreal.Paths.project_saved_dir(), "DressIsland.log")
IEL = unreal.IslandEditorLibrary
lines = []


def log(msg):
    lines.append(msg)
    unreal.log("[Dress] " + msg)


les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
les.load_level(MAP)
actors = eas.get_all_level_actors()
removed = 0
for a in actors:
    if a.get_actor_label().startswith("Dress_"):
        eas.destroy_actor(a)
        removed += 1
log("removed %d old dressing actors" % removed)
actors = eas.get_all_level_actors()
land = [a for a in actors if a.get_class().get_name() == "Landscape"][0]


def ground(x, y):
    return IEL.sample_landscape_height(land, x, y, IEL.get_procedural_height(x, y, SEA))


def slope(x, y, r=500.0):
    zs = [ground(x + dx, y + dy) for dx, dy in ((r, 0), (-r, 0), (0, r), (0, -r))]
    return math.degrees(math.atan2(max(zs) - min(zs), 2 * r))


def load(path):
    a = unreal.load_asset(path)
    if not a:
        log("MISSING " + path)
    return a


SM_ROCK = load("/Game/StarterContent/Props/SM_Rock")
SM_STATUE = load("/Game/StarterContent/Props/SM_Statue")
PILLAR = load("/Game/StarterContent/Architecture/Pillar_50x500")
WALL = load("/Game/StarterContent/Architecture/Wall_400x300")
WALL_WIN = load("/Game/StarterContent/Architecture/Wall_Window_400x300")
FLOOR = load("/Game/StarterContent/Architecture/Floor_400x400")
CUBE = load("/Engine/BasicShapes/Cube")
P_FIRE = load("/Game/StarterContent/Particles/P_Fire")
FIRE_SOUND = load("/Game/StarterContent/Audio/Fire01_Cue")
MAT = {n: load("/Game/StarterContent/Materials/" + n) for n in (
    "M_Rock_Sandstone", "M_Rock_Slate", "M_Rock_Basalt", "M_Brick_Hewn_Stone", "M_Brick_Cut_Stone",
    "M_CobbleStone_Rough", "M_Wood_Pine", "M_Wood_Oak", "M_Wood_Floor_Walnut_Worn", "M_Ground_Moss")}

# ------------------------------------------------------------------ keep-out zones (story spots, docks, the glade)
keep = []
for a in actors:
    cls = a.get_class().get_name()
    l = a.get_actor_location()
    r = {"QuestTarget": 1800, "StoryNPC": 2500, "BoatDock": 2500, "RegionGate": 3500, "PlayerStart": 2000}.get(cls)
    if r:
        keep.append((l.x, l.y, r))
keep.append((500, -500, 9000))                         # Hollow Glade + cabin
for i in range(8):                                     # Driftwood pier walkway
    keep.append((-49100 - i * 800, 0, 900))
placed = []                                            # (x, y, r) of what this script put down


def free(x, y, r):
    for kx, ky, kr in keep + placed:
        if math.hypot(x - kx, y - ky) < r + kr:
            return False
    return True


# ------------------------------------------------------------------ placement helpers
def put(mesh, x, y, z_bottom, yaw=0.0, scale=(1.0, 1.0, 1.0), pitch=0.0, roll=0.0, mat=None, label="Prop", group="Misc",
        cull=0.0, collision=True):
    """Spawns mesh with the bottom-centre of its (scaled, rotated) bounding box at (x, y, z_bottom)."""
    bb = mesh.get_bounding_box()
    rot = unreal.Rotator(roll=roll, pitch=pitch, yaw=yaw)
    q = rot.quaternion()
    corners = []
    for cx in (bb.min.x, bb.max.x):
        for cy in (bb.min.y, bb.max.y):
            for cz in (bb.min.z, bb.max.z):
                corners.append(q.rotate_vector(unreal.Vector(cx * scale[0], cy * scale[1], cz * scale[2])))
    mid_x = (min(c.x for c in corners) + max(c.x for c in corners)) / 2
    mid_y = (min(c.y for c in corners) + max(c.y for c in corners)) / 2
    low_z = min(c.z for c in corners)
    act = eas.spawn_actor_from_class(unreal.StaticMeshActor, unreal.Vector(x - mid_x, y - mid_y, z_bottom - low_z), rot)
    comp = act.static_mesh_component
    comp.set_static_mesh(mesh)
    act.set_actor_scale3d(unreal.Vector(*scale))
    if mat:
        for i in range(max(1, comp.get_num_materials())):
            comp.set_material(i, mat)
    if cull > 0:
        comp.set_editor_property("ld_max_draw_distance", cull)
    if not collision:
        comp.set_collision_enabled(unreal.CollisionEnabled.NO_COLLISION)
    act.set_actor_label("Dress_%s_%s" % (group, label))
    act.set_folder_path(unreal.Name(FOLDER + "/" + group))
    return act


ROCK_MATS = [None, MAT["M_Rock_Slate"], MAT["M_Rock_Basalt"], None]
ROCK_H = SM_ROCK.get_bounding_box().max.z - SM_ROCK.get_bounding_box().min.z
log("SM_Rock height %.0f cm" % ROCK_H)


def rock(x, y, size, rnd, group, label, mat=None, sink=0.35):
    """One rock about `size` cm tall, sunk into the ground."""
    k = size / max(ROCK_H, 1.0)
    sx, sy = k * rnd.uniform(0.8, 1.5), k * rnd.uniform(0.8, 1.5)
    z = min(ground(x + dx, y + dy) for dx, dy in ((0, 0), (size * 0.4, 0), (-size * 0.4, 0), (0, size * 0.4), (0, -size * 0.4)))
    return put(SM_ROCK, x, y, z - size * sink, yaw=rnd.uniform(0, 360), pitch=rnd.uniform(-12, 12), roll=rnd.uniform(-12, 12),
               scale=(sx, sy, k), mat=mat if mat is not None else rnd.choice(ROCK_MATS), group=group, label=label,
               cull=0.0 if size > 250 else 30000.0)


def outcrop(x, y, rnd, group, n, big):
    rock(x, y, big, rnd, group, "%d_0" % n)
    for i in range(rnd.randint(2, 5)):
        a = rnd.uniform(0, 2 * math.pi)
        d = rnd.uniform(big * 0.5, big * 1.3)
        rock(x + math.cos(a) * d, y + math.sin(a) * d, big * rnd.uniform(0.25, 0.6), rnd, group, "%d_%d" % (n, i + 1))


# ------------------------------------------------------------------ 1. Driftwood Cove village + bike
cabin_parts = [a for a in actors if a.get_actor_label().startswith("SM_SimpleCabin_SM_")]
base = [a for a in cabin_parts if a.get_actor_label() == "SM_SimpleCabin_SM_BasePillars"][0]
base_inv = unreal.MathLibrary.invert_transform(base.get_actor_transform())
SKIP = ("Counter", "InnerStairs", "UpperFloor")
ORIG_GLASS = load("/Game/Meshes/TableAndChair/SM_SimpleCabin_SM_GlassFrame_Glass")


def aframe_house(x, y, yaw, k, label):
    """Scaled copy of the cabin shell (its front glass faces along +X rotated by yaw)."""
    z = min(ground(x + dx, y + dy) for dx in (-500 * k, 0, 500 * k) for dy in (-500 * k, 0, 500 * k)) - 15
    site = unreal.Transform(unreal.Vector(x, y, z), unreal.Rotator(roll=0, pitch=0, yaw=yaw + 90), unreal.Vector(k, k, k))
    n = 0
    for part in cabin_parts:
        name = part.get_actor_label().replace("SM_SimpleCabin_SM_", "")
        if any(s in name for s in SKIP):
            continue
        rel = unreal.MathLibrary.compose_transforms(part.get_actor_transform(), base_inv)
        world = unreal.MathLibrary.compose_transforms(rel, site)
        mesh = ORIG_GLASS if name == "GlassFrame_Glass" else part.static_mesh_component.static_mesh
        act = eas.spawn_actor_from_class(unreal.StaticMeshActor, world.translation, world.rotation.rotator())
        act.static_mesh_component.set_static_mesh(mesh)
        act.set_actor_scale3d(world.scale3d)
        act.set_actor_label("Dress_Village_%s_%s" % (label, name))
        act.set_folder_path(unreal.Name(FOLDER + "/Village"))
        n += 1
    placed.append((x, y, 1300 * k))
    return n


rnd = random.Random(7)
shore_x = -48000.0   # head of the pier is at x -49100
village = []   # the A-frame cabins gave way to the SICKA town (build_town.py)
for i, (hx, hy, yaw, k) in enumerate(village):
    log("house %d at (%.0f, %.0f) slope %.1f: %d pieces" % (i, hx, hy, slope(hx, hy), aframe_house(hx, hy, yaw, k, "House%d" % i)))

# Crates by the pier, a fire pit between the houses.
for i, (cx, cy, s) in enumerate([(-47600, -900, 90), (-47520, -780, 70), (-47640, -760, 60), (-47300, 900, 80), (-46200, -1500, 75)]):
    put(CUBE, cx, cy, ground(cx, cy) - 4, yaw=rnd.uniform(0, 90), scale=(s / 100.0, s / 100.0, s / 100.0), mat=MAT["M_Wood_Pine"],
        group="Village", label="Crate%d" % i, cull=25000.0)
put(CUBE, -47560, -840, ground(-47560, -840) + 86, yaw=20, scale=(0.6, 0.6, 0.6), mat=MAT["M_Wood_Oak"], group="Village", label="CrateTop")
fx, fy = -42800.0, 800.0
fz = ground(fx, fy)
for i in range(9):
    a = i * 2 * math.pi / 9
    rock(fx + math.cos(a) * 85, fy + math.sin(a) * 85, 35, rnd, "Village", "FireRing%d" % i, mat=MAT["M_Rock_Basalt"], sink=0.4)
# (spawn by class: the asset factories need an editor viewport, which a commandlet does not have)
fire = eas.spawn_actor_from_class(unreal.Emitter, unreal.Vector(fx, fy, fz + 10), unreal.Rotator(roll=0, pitch=0, yaw=0))
fire.set_template(P_FIRE)
fire.set_actor_scale3d(unreal.Vector(0.7, 0.7, 0.7))
fire.set_actor_label("Dress_Village_FirePit")
fire.set_folder_path(unreal.Name(FOLDER + "/Village"))
if FIRE_SOUND:
    snd = eas.spawn_actor_from_class(unreal.AmbientSound, unreal.Vector(fx, fy, fz + 40), unreal.Rotator(roll=0, pitch=0, yaw=0))
    snd.get_editor_property("audio_component").set_sound(FIRE_SOUND)
    snd.set_actor_label("Dress_Village_FireSound")
    snd.set_folder_path(unreal.Name(FOLDER + "/Village"))
light = eas.spawn_actor_from_class(unreal.PointLight, unreal.Vector(fx, fy, fz + 120), unreal.Rotator(roll=0, pitch=0, yaw=0))
light.set_actor_label("Dress_Village_FireLight")
light.set_folder_path(unreal.Name(FOLDER + "/Village"))
lc = light.get_component_by_class(unreal.PointLightComponent)
lc.set_intensity(6000.0)
lc.set_light_color(unreal.LinearColor(1.0, 0.55, 0.25, 1.0))
lc.set_attenuation_radius(1600.0)
lc.set_cast_shadows(False)
placed.append((fx, fy, 600))
for i in range(4):   # logs to sit on
    a = math.radians(40 + i * 90)
    lx, ly = fx + math.cos(a) * 260, fy + math.sin(a) * 260
    put(load("/Engine/BasicShapes/Cylinder"), lx, ly, ground(lx, ly) - 8, yaw=math.degrees(a) + 90, pitch=90,
        scale=(0.45, 0.45, 1.6), mat=MAT["M_Wood_Floor_Walnut_Worn"], group="Village", label="Log%d" % i, cull=25000.0)

bx, by = shore_x - 200, 650.0
bike = eas.spawn_actor_from_class(unreal.TravellerBike, unreal.Vector(bx, by, ground(bx, by) + 60), unreal.Rotator(roll=0, pitch=0, yaw=25))
bike.tags = [unreal.Name("DressBike")]
bike.set_actor_label("Dress_Village_Motorbike")
bike.set_folder_path(unreal.Name(FOLDER + "/Village"))
placed.append((bx, by, 500))
log("bike at (%.0f, %.0f, %.0f)" % (bx, by, ground(bx, by)))


# ------------------------------------------------------------------ 2. ancient ruins
def ruin(cx, cy, seed, name):
    r = random.Random(seed)
    z0 = ground(cx, cy)
    stone, brick = MAT["M_Rock_Sandstone"], MAT["M_Brick_Hewn_Stone"]
    # cracked paving: a 4 x 4 grid of slabs with gaps
    for i in range(-2, 2):
        for j in range(-2, 2):
            if r.random() < 0.3:
                continue
            px, py = cx + (i + 0.5) * 410, cy + (j + 0.5) * 410
            put(FLOOR, px, py, ground(px, py) - 12, yaw=r.uniform(-4, 4), pitch=r.uniform(-2, 2), roll=r.uniform(-2, 2),
                scale=(1.0, 1.0, 1.0), mat=MAT["M_CobbleStone_Rough"], group="Ruins", label="%s_Slab%d%d" % (name, i, j))
    # ring of columns, a few broken or fallen
    count = 10
    for i in range(count):
        a = 2 * math.pi * i / count
        px, py = cx + math.cos(a) * 1050, cy + math.sin(a) * 1050
        roll_die = r.random()
        if roll_die < 0.25:      # fallen: lying on the ground, pointing outwards
            put(PILLAR, px + math.cos(a) * 200, py + math.sin(a) * 200, ground(px, py) - 20, yaw=math.degrees(a), pitch=90,
                scale=(1.4, 1.4, r.uniform(0.5, 0.8)), mat=stone, group="Ruins", label="%s_Fallen%d" % (name, i))
        else:
            h = 1.0 if roll_die > 0.6 else r.uniform(0.3, 0.7)
            put(PILLAR, px, py, ground(px, py) - 30, yaw=r.uniform(0, 90), pitch=r.uniform(-3, 3), roll=r.uniform(-3, 3),
                scale=(1.4, 1.4, h), mat=stone, group="Ruins", label="%s_Column%d" % (name, i))
    # broken outer walls
    for i in range(4):
        a = math.pi / 4 + i * math.pi / 2 + r.uniform(-0.2, 0.2)
        if r.random() < 0.2:
            continue
        px, py = cx + math.cos(a) * 1700, cy + math.sin(a) * 1700
        put(WALL_WIN if r.random() < 0.4 else WALL, px, py, ground(px, py) - 40, yaw=math.degrees(a) + 90, roll=r.uniform(-6, 6),
            scale=(r.uniform(0.8, 1.3), 1.5, r.uniform(0.45, 1.0)), mat=brick, group="Ruins", label="%s_Wall%d" % (name, i))
    # the statue on a plinth
    put(CUBE, cx, cy, z0 - 10, yaw=r.uniform(0, 90), scale=(2.2, 2.2, 0.9), mat=MAT["M_Brick_Cut_Stone"], group="Ruins", label=name + "_Plinth")
    statue =     put(SM_STATUE, cx, cy, z0 + 78, yaw=r.uniform(0, 360), scale=(2.4, 2.4, 2.4), group="Ruins", label=name + "_Statue")
    statue.tags = [unreal.Name("DressRuin")]
    # rubble
    for i in range(14):
        a = r.uniform(0, 2 * math.pi)
        d = r.uniform(300, 2100)
        rock(cx + math.cos(a) * d, cy + math.sin(a) * d, r.uniform(25, 80), r, "Ruins", "%s_Rubble%d" % (name, i), mat=stone, sink=0.3)
    placed.append((cx, cy, 2400))


def find_spot(cx, cy, radius, need, rnd_, max_slope=7.0, tries=200):
    for _ in range(tries):
        a = rnd_.uniform(0, 2 * math.pi)
        d = rnd_.uniform(0, radius)
        x, y = cx + math.cos(a) * d, cy + math.sin(a) * d
        if ground(x, y) > SEA + 250 and slope(x, y, 900) < max_slope and free(x, y, need):
            return x, y
    return None


rnd = random.Random(11)
ruin_sites = [("NorthPlain", -30000, 30000), ("SouthPlain", 15000, -15000), ("EastRise", 5000, 16000), ("Highland", -20000, -52000)]
for i, (name, sx, sy) in enumerate(ruin_sites):
    spot = find_spot(sx, sy, 6000, 2400, rnd)
    if spot:
        ruin(spot[0], spot[1], 100 + i, name)
        log("ruins %s at (%.0f, %.0f) z %.0f" % (name, spot[0], spot[1], ground(*spot)))
    else:
        log("ruins %s: no free flat spot near (%.0f, %.0f)" % (name, sx, sy))

# ------------------------------------------------------------------ 3. rock outcrops (open land + beaches)
rnd = random.Random(23)
inland = beach = 0
for attempt in range(4000):
    if inland >= 70 and beach >= 30:
        break
    x, y = rnd.uniform(-68000, 70000), rnd.uniform(-70000, 68000)
    z = ground(x, y)
    if z < SEA - 30:
        continue
    on_beach = z < SEA + 180
    if (on_beach and beach >= 30) or (not on_beach and inland >= 70):
        continue
    if slope(x, y, 600) > 32 or not free(x, y, 1500 if on_beach else 1200):
        continue
    big = rnd.uniform(140, 320) if on_beach else rnd.choice((rnd.uniform(120, 260), rnd.uniform(260, 520)))
    outcrop(x, y, rnd, "Rocks", inland + beach, big)
    placed.append((x, y, 3500 if not on_beach else 2500))
    if on_beach:
        beach += 1
    else:
        inland += 1
log("rock outcrops: %d inland, %d on beaches" % (inland, beach))

les.save_current_level()
total = len([a for a in eas.get_all_level_actors() if a.get_actor_label().startswith("Dress_")])
log("saved; %d dressing actors" % total)
with open(LOG, "w", encoding="utf-8") as f:
    f.write("\n".join(lines))
