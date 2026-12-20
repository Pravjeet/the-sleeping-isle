"""
Grows Megascans Wild Grass over the island with Unreal's landscape grass: grass is generated around the camera
only and fades out with distance (no saved instances, cheap on a 4 GB card).

Where grass may grow = the terrain material's grass output weight = a mask texture that is 0 on roads, town
building footprints, the cabin/pier/lighthouse, the beach and sea, and slopes over ~38 degrees (fading in).
The mask is painted here from Saved/Roads.json and the Sicka_* actors in the level, written as
Saved/GrassMask.png and imported as /Game/Hollowmere/Grass/T_GrassMask.

Run inside the open editor (Tools/ue_remote.py --file).  Rerunnable: repaints the mask, rewrites the grass type,
and adds the material nodes only once.
"""
import unreal, os, json, math, re, struct, zlib

SAVED = unreal.Paths.project_saved_dir()
FOLDER = "/Game/Hollowmere/Grass"
MAT = "/Game/Hollowmere/Materials/M_HollowmereTerrain"
WILD = "/Game/Fab/Megascans/Plants/Wild_Grass_vlkhcbxia/Medium/vlkhcbxia_tier_2/StaticMeshes/SM_vlkhcbxia_Var"
CLUMPS = "/Game/Fab/Megascans/Plants/Grass_Clumps_rbdoo/Medium/rbdoo_tier_2/StaticMeshes/SM_rbdoo_Var"
# (mesh, instances per 100 m2): 8 Wild Grass variants and 3 Grass Clumps variants
MIX = [(WILD + v, 75.0) for v in "ABCDEFGH"] + [(CLUMPS + v, 20.0) for v in "ABC"]
N = 2048
SEA = -500.0
lines = []
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
MEL = unreal.MaterialEditingLibrary
EAL = unreal.EditorAssetLibrary
tools = unreal.AssetToolsHelpers.get_asset_tools()

land = [a for a in eas.get_all_level_actors() if a.get_class().get_name() == "Landscape"][0]
o, e = land.get_actor_bounds(False)
X0, Y0 = o.x - e.x, o.y - e.y
SIZE = max(e.x, e.y) * 2
PX = SIZE / N
lines.append("landscape from (%d,%d) size %d cm, %.1f cm per mask pixel" % (X0, Y0, SIZE, PX))

# ---------------------------------------------------------------- 1. mask  (row = Y, column = X)
mask = bytearray(b"\xff" * (N * N))

# beach and cliffs, from the live terrain sampled every 2 mask pixels (~2 m):
#   no grass below SEA + 210 cm (fades in over 75 cm; island halved 2026-12-20), none where the slope passes ~38 deg (fades from ~32 deg)
IEL = unreal.IslandEditorLibrary
H = N // 2
STEP = SIZE / H
hz = [IEL.sample_landscape_height(land, X0 + (i + 0.5) * STEP, Y0 + (j + 0.5) * STEP, SEA - 1000.0) for j in range(H) for i in range(H)]
bare = 0
for j in range(H):
    for i in range(H):
        z = hz[j * H + i]
        zx = hz[j * H + min(H - 1, i + 1)] - hz[j * H + max(0, i - 1)]
        zy = hz[min(H - 1, j + 1) * H + i] - hz[max(0, j - 1) * H + i]
        grad = math.sqrt(zx * zx + zy * zy) / (2 * STEP)
        w = min(1.0, max(0.0, (z - (SEA + 210.0)) / 75.0)) * min(1.0, max(0.0, (0.80 - grad) / 0.18))
        v = int(round(w * 255))
        if v < 255:
            if v == 0:
                bare += 1
            for dj in (0, 1):
                row = (2 * j + dj) * N + 2 * i
                mask[row] = v; mask[row + 1] = v
lines.append("terrain: %d of %d samples are sea, beach or cliff (no grass)" % (bare, H * H))


def disc_line(ax, ay, bx, by, r):
    x0 = int((min(ax, bx) - r - X0) / PX); x1 = int((max(ax, bx) + r - X0) / PX) + 1
    y0 = int((min(ay, by) - r - Y0) / PX); y1 = int((max(ay, by) + r - Y0) / PX) + 1
    dx, dy = bx - ax, by - ay
    L2 = dx * dx + dy * dy or 1.0
    for j in range(max(0, y0), min(N, y1)):
        wy = Y0 + (j + 0.5) * PX
        row = j * N
        for i in range(max(0, x0), min(N, x1)):
            wx = X0 + (i + 0.5) * PX
            t = max(0.0, min(1.0, ((wx - ax) * dx + (wy - ay) * dy) / L2))
            ex, ey = wx - ax - t * dx, wy - ay - t * dy
            if ex * ex + ey * ey <= r * r:
                mask[row + i] = 0


def rect(xa, xb, ya, yb):
    for j in range(max(0, int((ya - Y0) / PX)), min(N, int((yb - Y0) / PX) + 1)):
        row = j * N
        i0, i1 = max(0, int((xa - X0) / PX)), min(N, int((xb - X0) / PX) + 1)
        if i1 > i0:
            mask[row + i0:row + i1] = b"\x00" * (i1 - i0)


roads = json.load(open(os.path.join(SAVED, "Roads.json")))
r = roads["width"] / 2 + 90
segs = 0
for rd in roads["roads"]:
    p = rd["points"]
    for k in range(len(p) - 1):
        disc_line(p[k][0], p[k][1], p[k + 1][0], p[k + 1][1], r); segs += 1
lines.append("roads: %d segments, %d cm clear each side" % (segs, r))

# town buildings, floors, stairs, walls, stalls (not trees, not hanging lights)
SKIP = re.compile(r"Tree|LightSet|Decal")
n_town = 0
for a in eas.get_all_level_actors():
    lab = a.get_actor_label()
    if not lab.startswith("Sicka_") or a.get_class().get_name() != "StaticMeshActor":
        continue
    sm = a.static_mesh_component.static_mesh
    if not sm or SKIP.search(sm.get_name()):
        continue
    bo, be = a.get_actor_bounds(False)
    if be.x * be.y < 400:  # tiny props: leave grass round them
        continue
    rect(bo.x - be.x - 40, bo.x + be.x + 40, bo.y - be.y - 40, bo.y + be.y + 40); n_town += 1
lines.append("town: %d footprints cleared" % n_town)

# the cabin and anything else we built that sits on the ground (labels from the island builder)
n_other = 0
for a in eas.get_all_level_actors():
    lab = a.get_actor_label()
    if re.match(r"(Cabin|Pier|Jetty|Lighthouse|Dock)", lab):
        bo, be = a.get_actor_bounds(False)
        if be.x < 4000 and be.y < 4000:
            rect(bo.x - be.x - 60, bo.x + be.x + 60, bo.y - be.y - 60, bo.y + be.y + 60); n_other += 1
lines.append("cabin/pier/lighthouse: %d cleared" % n_other)


def write_png(path, data, w, h):
    raw = b"".join(b"\x00" + bytes(data[j * w:(j + 1) * w]) for j in range(h))
    def chunk(t, d):
        c = struct.pack(">I", len(d)) + t + d
        return c + struct.pack(">I", zlib.crc32(t + d) & 0xffffffff)
    png = b"\x89PNG\r\n\x1a\n" + chunk(b"IHDR", struct.pack(">IIBBBBB", w, h, 8, 0, 0, 0, 0)) + chunk(b"IDAT", zlib.compress(raw, 6)) + chunk(b"IEND", b"")
    open(path, "wb").write(png)


png = os.path.join(SAVED, "GrassMask.png")
write_png(png, mask, N, N)
task = unreal.AssetImportTask()
task.set_editor_property("filename", png)
task.set_editor_property("destination_path", FOLDER)
task.set_editor_property("destination_name", "T_GrassMask")
task.set_editor_property("replace_existing", True)
task.set_editor_property("automated", True)
task.set_editor_property("save", False)
tools.import_asset_tasks([task])
tex = unreal.load_asset(FOLDER + "/T_GrassMask")
tex.set_editor_property("srgb", False)
tex.set_editor_property("compression_settings", unreal.TextureCompressionSettings.TC_GRAYSCALE)
tex.set_editor_property("address_x", unreal.TextureAddress.TA_CLAMP)
tex.set_editor_property("address_y", unreal.TextureAddress.TA_CLAMP)
tex.set_editor_property("lod_group", unreal.TextureGroup.TEXTUREGROUP_WORLD)
EAL.save_loaded_asset(tex)
lines.append("mask imported")

# ---------------------------------------------------------------- 2. grass type
gt_path = FOLDER + "/LG_WildGrass"
gt = unreal.load_asset(gt_path) if EAL.does_asset_exist(gt_path) else None
if gt is None:
    gt = tools.create_asset("LG_WildGrass", FOLDER, unreal.LandscapeGrassType, None)
vars_ = []
for path, dens in MIX:
    mesh = unreal.load_asset(path)
    if not mesh:
        continue
    g = unreal.GrassVariety()
    g.set_editor_property("grass_mesh", mesh)
    g.set_editor_property("grass_density", unreal.PerPlatformFloat(default=dens))
    g.set_editor_property("use_grid", False)
    g.set_editor_property("start_cull_distance", unreal.PerPlatformInt(default=2200))
    g.set_editor_property("end_cull_distance", unreal.PerPlatformInt(default=3600))
    g.set_editor_property("scaling", unreal.GrassScaling.UNIFORM)
    g.set_editor_property("scale_x", unreal.FloatInterval(0.85, 1.45))
    g.set_editor_property("random_rotation", True)
    g.set_editor_property("align_to_surface", True)
    g.set_editor_property("use_landscape_lightmap", False)  # dynamic (Lumen) lighting: no baked lightmap to borrow
    g.set_editor_property("receives_decals", False)
    g.set_editor_property("cast_dynamic_shadow", False)
    g.set_editor_property("cast_contact_shadow", True)
    vars_.append(g)
gt.set_editor_property("grass_varieties", vars_)
EAL.save_loaded_asset(gt)
lines.append("grass type: %d varieties, %.0f clumps per 100 m2 in all, fade %d-%d cm" % (len(vars_), sum(d for p, d in MIX if unreal.load_asset(p)), 2200, 3600))

# ---------------------------------------------------------------- 3. terrain material grass output
# The base terrain graph is rebuilt in place from build_island.build_terrain_material() (same asset, so the
# landscape keeps it), then the grass nodes are appended. GRASS_DEBUG = True feeds weight 1 everywhere.
GRASS_DEBUG = globals().get("GRASS_DEBUG", False)
src = open(os.path.join(os.path.dirname(os.path.abspath(__file__)) if "__file__" in globals() else
                        os.path.join(unreal.Paths.project_dir(), "Tools/Python"), "build_island.py")).read()
head = src[:src.index("# ------------------------------------------------------------------ 1. map")]
fn = src[src.index("def build_terrain_material():"):src.index("# ------------------------------------------------------------------ 2. landscape")]
fn = fn.replace("""    if EAL.does_asset_exist(path):
        EAL.delete_asset(path)
    tools = unreal.AssetToolsHelpers.get_asset_tools()
    m = tools.create_asset("M_HollowmereTerrain", GEN_DIR + "/Materials", unreal.Material, unreal.MaterialFactoryNew())""",
"""    m = unreal.load_asset(path)
    MEL.delete_all_material_expressions(m)""")
fn = fn.replace("    MEL.recompile_material(m)\n    EAL.save_loaded_asset(m)\n", "")
assert "delete_all_material_expressions" in fn
ns_b = {}
exec(head, ns_b)
exec(fn, ns_b)
m = ns_b["build_terrain_material"]()
# delete_all_material_expressions leaves the grass output node behind, and a material may only have one
for e in [e for e in unreal.ObjectIterator(unreal.MaterialExpressionLandscapeGrassOutput) if e.get_outer() == m]:
    MEL.delete_material_expression(m, e)
lines.append("terrain material base graph rebuilt in place")
if True:
    def ex(cls, x, y):
        return MEL.create_material_expression(m, cls, x, y)

    def sat(src, x, y):
        # clamp to 0..1 with Max/Min (the Saturate node's unnamed input does not take a script connection here)
        mx = ex(unreal.MaterialExpressionMax, x, y); mx.set_editor_property("const_b", 0.0)
        MEL.connect_material_expressions(src, "", mx, "A")
        mn = ex(unreal.MaterialExpressionMin, x + 120, y); mn.set_editor_property("const_b", 1.0)
        MEL.connect_material_expressions(mx, "", mn, "A")
        return mn

    def k(v, x, y):
        c = ex(unreal.MaterialExpressionConstant, x, y); c.set_editor_property("r", v); return c

    X = -1400
    wp = ex(unreal.MaterialExpressionWorldPosition, X, 2000)
    xy = ex(unreal.MaterialExpressionComponentMask, X + 200, 2000)
    xy.set_editor_property("r", True); xy.set_editor_property("g", True)
    MEL.connect_material_expressions(wp, "", xy, "")
    org = ex(unreal.MaterialExpressionConstant2Vector, X + 200, 2150)
    org.set_editor_property("r", X0); org.set_editor_property("g", Y0)
    sub = ex(unreal.MaterialExpressionSubtract, X + 400, 2000)
    MEL.connect_material_expressions(xy, "", sub, "A"); MEL.connect_material_expressions(org, "", sub, "B")
    div = ex(unreal.MaterialExpressionDivide, X + 550, 2000)
    div.set_editor_property("const_b", SIZE)
    MEL.connect_material_expressions(sub, "", div, "A")
    ts = ex(unreal.MaterialExpressionTextureSample, X + 700, 2000)
    ts.set_editor_property("texture", tex)
    ts.set_editor_property("sampler_type", unreal.MaterialSamplerType.SAMPLERTYPE_LINEAR_GRAYSCALE)
    MEL.connect_material_expressions(div, "", ts, "UVs")

    out = ex(unreal.MaterialExpressionLandscapeGrassOutput, X + 1300, 2300)
    gi = unreal.GrassInput(); gi.set_editor_property("name", "WildGrass"); gi.set_editor_property("grass_type", gt)
    out.set_editor_property("grass_types", [gi])
    src_node, src_out = (k(1.0, X + 1100, 2450), "") if GRASS_DEBUG else (ts, "R")
    ok = MEL.connect_material_expressions(src_node, src_out, out, "WildGrass")
    lines.append("material nodes added, grass weight connected: %s" % ok)
    MEL.recompile_material(m)
    EAL.save_loaded_asset(m)

open(os.path.join(SAVED, "LandscapeGrass.log"), "w").write("\n".join(lines))
print("\n".join(lines))
