"""
Builds /Game/Maps/Island_Main for "The Sleeping Isle".

Run from the editor (Tools > Execute Python Script) or headless via Tools/BuildIsland.bat.
Safe to re-run: everything it creates is tagged 'Hollowmere' and is deleted and rebuilt.

Steps
  1. Duplicate /Game/Maps/PCGCabin -> /Game/Maps/Island_Main (first run only)
  2. Generate the 2 km island landscape around the original cabin terrain (C++ IslandEditorLibrary)
  3. Create an auto terrain material (sand / grass / forest floor / rock by height and slope)
  4. Ocean (Water plugin) + water zone, fallback plane if the plugin API fails
  5. PCG forests for the Whispering Woods and the west
  6. All gameplay actors: docks, boat, regions, gates, quest targets, NPC, princess, lighthouse,
     grotto, landmarks, lost pages, menu camera, map capture, atmosphere, nav bounds
  7. Save
"""
import math
import os
import unreal

# ------------------------------------------------------------------ settings
SOURCE_MAP = "/Game/Maps/PCGCabin"
TARGET_MAP = "/Game/Maps/Island_Main"
GEN_DIR = "/Game/Hollowmere"
SEA = -500.0                      # sea level (cm), must match Story.json "seaLevel"
TAG = "Hollowmere"
M = 100.0                         # metres -> cm

eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
EAL = unreal.EditorAssetLibrary
MEL = unreal.MaterialEditingLibrary
IEL = unreal.IslandEditorLibrary
LOG = []


def log(msg):
    LOG.append(str(msg))
    unreal.log("[Hollowmere] " + str(msg))


def asset(path):
    a = unreal.load_asset(path)
    if a is None:
        log("MISSING asset " + path)
    return a


# Shared assets
SM_CUBE = asset("/Engine/BasicShapes/Cube.Cube")
SM_CYL = asset("/Engine/BasicShapes/Cylinder.Cylinder")
SM_SPHERE = asset("/Engine/BasicShapes/Sphere.Sphere")
SM_CONE = asset("/Engine/BasicShapes/Cone.Cone")
SM_PLANE = asset("/Engine/BasicShapes/Plane.Plane")
SM_ROCK = asset("/Game/StarterContent/Props/SM_Rock.SM_Rock")
SM_BUSH = asset("/Game/StarterContent/Props/SM_Bush.SM_Bush")
SM_PLANKS = asset("/Game/Megascans/3D_Assets/Wooden_Planks_vkbhceaqx/S_Wooden_Planks_vkbhceaqx_lod0_Var1.S_Wooden_Planks_vkbhceaqx_lod0_Var1")
SM_TREE_FALLEN = asset("/Game/EuropeanHornbeam/Geometry/SimpleWind/SM_EuropeanHornbeam_Forest_03.SM_EuropeanHornbeam_Forest_03")
P_FIRE = asset("/Game/StarterContent/Particles/P_Fire.P_Fire")
S_FIRE = asset("/Game/StarterContent/Audio/Fire01.Fire01")
S_WIND = asset("/Game/StarterContent/Audio/Starter_Wind06.Starter_Wind06")
S_BIRDS = asset("/Game/StarterContent/Audio/Starter_Birds01.Starter_Birds01")
S_COLLAPSE = asset("/Game/StarterContent/Audio/Collapse01.Collapse01")


def mat(name):
    return asset("/Game/StarterContent/Materials/%s.%s" % (name, name))


MAT_WOOD = mat("M_Wood_Pine")
MAT_WOOD_DARK = mat("M_Wood_Walnut")
MAT_WOOD_WORN = mat("M_Wood_Floor_Walnut_Worn")
MAT_STONE = mat("M_Rock_Slate")
MAT_BASALT = mat("M_Rock_Basalt")
MAT_WALL = mat("M_Basic_Wall")
MAT_BRICK = mat("M_Brick_Hewn_Stone")
MAT_GLASS = mat("M_Glass")
MAT_RUST = mat("M_Metal_Rust")
MAT_GOLD = mat("M_Metal_Gold")
MAT_CHROME = mat("M_Metal_Burnished_Steel")
MAT_MARBLE = mat("M_Rock_Marble_Polished")
MAT_COBBLE = mat("M_CobbleStone_Rough")
MAT_WATER = mat("M_Water_Ocean")
MAT_MOSS = mat("M_Ground_Moss")


# ------------------------------------------------------------------ helpers
ISLAND = None  # generated landscape


def ground(x, y):
    """World Z (cm) of the island surface at x, y (cm)."""
    if ISLAND is not None:
        return IEL.sample_landscape_height(ISLAND, x, y, IEL.get_procedural_height(x, y, SEA))
    return IEL.get_procedural_height(x, y, SEA)


def pm(xm, ym, dz=0.0):
    """Point from metres, snapped to the ground, plus dz cm."""
    x, y = xm * M, ym * M
    return unreal.Vector(x, y, ground(x, y) + dz)


def coast(angle_deg, inland_m, dz=0.0):
    """Point on the coast at an angle (0 = north/+X, 90 = east/+Y), moved inland_m towards the centre."""
    r = IEL.get_coast_radius(angle_deg) - inland_m * M
    a = math.radians(angle_deg)
    x, y = math.cos(a) * r, math.sin(a) * r
    return unreal.Vector(x, y, ground(x, y) + dz)


def angle_of(xm, ym):
    return math.degrees(math.atan2(ym, xm))


def yaw_to(a, b):
    return math.degrees(math.atan2(b.y - a.y, b.x - a.x))


def tag(actor, label, folder):
    actor.set_actor_label(label)
    actor.set_folder_path(unreal.Name(TAG + "/" + folder))
    tags = list(actor.get_editor_property("tags"))
    tags.append(unreal.Name(TAG))
    actor.set_editor_property("tags", tags)
    return actor


def spawn(cls, loc, yaw=0.0, label="Actor", folder="Misc"):
    actor = eas.spawn_actor_from_class(cls, loc, unreal.Rotator(0.0, 0.0, yaw))
    if actor is None:
        log("FAILED to spawn %s" % label)
        return None
    return tag(actor, label, folder)


def mesh_actor(mesh, loc, scale=(1, 1, 1), yaw=0.0, material=None, label="Prop", folder="Props", pitch=0.0, roll=0.0, collision=True):
    actor = eas.spawn_actor_from_class(unreal.StaticMeshActor, loc, unreal.Rotator(roll, pitch, yaw))
    smc = actor.static_mesh_component
    smc.set_static_mesh(mesh)
    smc.set_mobility(unreal.ComponentMobility.STATIC)
    actor.set_actor_scale3d(unreal.Vector(*scale))
    actor.set_actor_rotation(unreal.Rotator(roll=roll, pitch=pitch, yaw=yaw), False)
    if material:
        for i in range(max(1, smc.get_num_materials())):
            smc.set_material(i, material)
    if not collision:
        smc.set_collision_profile_name("NoCollision")
    return tag(actor, label, folder)


def set_comp_mesh(comp, mesh, rel_loc=(0, 0, 0), scale=(1, 1, 1), material=None, rot=(0, 0, 0)):
    comp.set_static_mesh(mesh)
    comp.set_relative_location(unreal.Vector(*rel_loc), False, False)
    comp.set_relative_scale3d(unreal.Vector(*scale))
    comp.set_relative_rotation(unreal.Rotator(roll=rot[0], pitch=rot[1], yaw=rot[2]), False, False)
    if material:
        for i in range(max(1, comp.get_num_materials())):
            comp.set_material(i, material)


def quest_target(quest_id, loc, label, folder="Quest", mesh=None, scale=(1, 1, 1), material=None, prompt="Examine",
                 seq=-1, consume=False, always=False, reach=False, radius=400.0, glow=True,
                 glow_color=(1.0, 0.8, 0.45), unique=None, yaw=0.0, mesh_offset=(0, 0, 0)):
    a = spawn(unreal.QuestTarget, loc, yaw, label, folder)
    a.set_editor_property("quest_id", unreal.Name(quest_id))
    if unique:
        a.set_editor_property("unique_key", unreal.Name(unique))
    a.set_editor_property("sequence_index", seq)
    a.set_editor_property("prompt", unreal.Text(prompt))
    a.set_editor_property("consume_on_use", consume)
    a.set_editor_property("always_interactable", always)
    a.set_editor_property("reach_trigger", reach)
    a.set_editor_property("trigger_radius", radius)
    a.set_editor_property("glow_when_current", glow)
    a.set_editor_property("glow_color", unreal.LinearColor(glow_color[0], glow_color[1], glow_color[2], 1.0))
    if mesh:
        set_comp_mesh(a.get_editor_property("mesh"), mesh, mesh_offset, scale, material)
    else:
        a.get_editor_property("mesh").set_collision_profile_name("NoCollision")
    a.get_editor_property("lid_mesh").set_collision_profile_name("NoCollision")
    return a


def add_fire(target, z=60.0, sound=True):
    fire = target.get_editor_property("fire")
    fire.set_template(P_FIRE)
    fire.set_relative_location(unreal.Vector(0, 0, z), False, False)
    fire.set_relative_scale3d(unreal.Vector(0.6, 0.6, 0.6))
    target.get_editor_property("activated_light").set_relative_location(unreal.Vector(0, 0, z + 40), False, False)
    if sound and S_FIRE:
        snd = target.get_editor_property("activated_sound")
        snd.set_sound(S_FIRE)


# ------------------------------------------------------------------ 1. map
def open_target_map():
    # Always start from a fresh copy of the original map: its 248 m landscape supplies the hand-sculpted
    # heights around the cabin, which the new island blends in. (Island_Main itself no longer has them.)
    if EAL.does_asset_exist(TARGET_MAP):
        les.load_level(SOURCE_MAP)  # make sure the target is not the loaded world
        for old in (TARGET_MAP, TARGET_MAP + "_BuiltData"):
            if EAL.does_asset_exist(old) and not EAL.delete_asset(old):
                raise RuntimeError("Could not delete old " + old)
    log("Duplicating %s -> %s" % (SOURCE_MAP, TARGET_MAP))
    if not EAL.duplicate_asset(SOURCE_MAP, TARGET_MAP):
        raise RuntimeError("Could not duplicate the source map")
    if not les.load_level(TARGET_MAP):
        raise RuntimeError("Could not load " + TARGET_MAP)
    world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
    removed = 0
    for a in eas.get_all_level_actors():
        if a.actor_has_tag(TAG) or a.get_class().get_name() == "WaterBrushManager":
            eas.destroy_actor(a)
            removed += 1
    log("Loaded %s, removed %d previously generated actors" % (TARGET_MAP, removed))
    return world


# ------------------------------------------------------------------ 3. terrain material
def build_terrain_material():
    path = GEN_DIR + "/Materials/M_HollowmereTerrain"
    if EAL.does_asset_exist(path):
        EAL.delete_asset(path)
    tools = unreal.AssetToolsHelpers.get_asset_tools()
    m = tools.create_asset("M_HollowmereTerrain", GEN_DIR + "/Materials", unreal.Material, unreal.MaterialFactoryNew())

    def expr(cls, x, y):
        return MEL.create_material_expression(m, cls, x, y)

    def const(v, x, y):
        c = expr(unreal.MaterialExpressionConstant, x, y)
        c.set_editor_property("r", v)
        return c

    def tex(path_, uv, x, y, normal=False):
        t = expr(unreal.MaterialExpressionTextureSample, x, y)
        t.set_editor_property("texture", asset(path_))
        t.set_editor_property("sampler_type", unreal.MaterialSamplerType.SAMPLERTYPE_NORMAL if normal else unreal.MaterialSamplerType.SAMPLERTYPE_COLOR)
        MEL.connect_material_expressions(uv, "", t, "UVs")
        return t

    def uv_scale(xy, size, x, y):
        d = expr(unreal.MaterialExpressionDivide, x, y)
        d.set_editor_property("const_b", size)
        MEL.connect_material_expressions(xy, "", d, "A")
        return d

    def lerp(a, a_out, b, b_out, alpha, x, y):
        l = expr(unreal.MaterialExpressionLinearInterpolate, x, y)
        MEL.connect_material_expressions(a, a_out, l, "A")
        MEL.connect_material_expressions(b, b_out, l, "B")
        MEL.connect_material_expressions(alpha, "", l, "Alpha")
        return l

    def clamp01(src, x, y):
        # 0..1 clamp built from Max/Min: a Saturate node's unnamed input is not always connected from script,
        # which leaves the whole material failing to compile.
        mx = expr(unreal.MaterialExpressionMax, x, y)
        mx.set_editor_property("const_b", 0.0)
        MEL.connect_material_expressions(src, "", mx, "A")
        mn = expr(unreal.MaterialExpressionMin, x + 100, y)
        mn.set_editor_property("const_b", 1.0)
        MEL.connect_material_expressions(mx, "", mn, "A")
        return mn

    wp = expr(unreal.MaterialExpressionWorldPosition, -2000, 0)
    xy = expr(unreal.MaterialExpressionComponentMask, -1800, 0)
    xy.set_editor_property("r", True)
    xy.set_editor_property("g", True)
    MEL.connect_material_expressions(wp, "", xy, "")
    z = expr(unreal.MaterialExpressionComponentMask, -1800, 300)
    z.set_editor_property("b", True)
    MEL.connect_material_expressions(wp, "", z, "")

    uv_grass = uv_scale(xy, 400.0, -1600, -400)
    uv_forest = uv_scale(xy, 300.0, -1600, -200)
    uv_sand = uv_scale(xy, 500.0, -1600, 0)
    uv_rock = uv_scale(xy, 700.0, -1600, 200)
    uv_macro = uv_scale(xy, 6000.0, -1600, 400)

    st = "/Game/StarterContent/Textures/"
    grass_d = tex(st + "T_Ground_Grass_D", uv_grass, -1300, -700)
    grass_n = tex(st + "T_Ground_Grass_N", uv_grass, -1300, -500, True)
    forest_d = tex("/Game/Megascans/Surfaces/Forest_Floor_vktfeilaw/T_Forest_Floor_vktfeilaw_4K_D", uv_forest, -1300, -300)
    forest_n = tex("/Game/Megascans/Surfaces/Forest_Floor_vktfeilaw/T_Forest_Floor_vktfeilaw_4K_N", uv_forest, -1300, -100, True)
    sand_d = tex(st + "T_Rock_Sandstone_D", uv_sand, -1300, 100)
    sand_n = tex(st + "T_Rock_Sandstone_N", uv_sand, -1300, 300, True)
    rock_d = tex(st + "T_Rock_Slate_D", uv_rock, -1300, 500)
    rock_n = tex(st + "T_Rock_Slate_N", uv_rock, -1300, 700, True)
    macro = tex(st + "T_Ground_Gravel_D", uv_macro, -1300, 900)

    # grass <-> forest floor by large scale noise
    noise = expr(unreal.MaterialExpressionSubtract, -1000, 900)
    noise.set_editor_property("const_b", 0.35)
    MEL.connect_material_expressions(macro, "R", noise, "A")
    noise_k = expr(unreal.MaterialExpressionMultiply, -850, 900)
    noise_k.set_editor_property("const_b", 4.0)
    MEL.connect_material_expressions(noise, "", noise_k, "A")
    noise_a = clamp01(noise_k, -700, 900)

    # sand near the sea: saturate((SEA + 350 - Z) / 180)
    sand_sub = expr(unreal.MaterialExpressionSubtract, -1000, 1100)
    MEL.connect_material_expressions(const(SEA + 350.0, -1150, 1100), "", sand_sub, "A")
    MEL.connect_material_expressions(z, "", sand_sub, "B")
    sand_div = expr(unreal.MaterialExpressionDivide, -850, 1100)
    sand_div.set_editor_property("const_b", 180.0)
    MEL.connect_material_expressions(sand_sub, "", sand_div, "A")
    sand_a = clamp01(sand_div, -700, 1100)

    # rock on slopes: saturate((0.8 - N.z) * 6)
    nrm = expr(unreal.MaterialExpressionVertexNormalWS, -1150, 1300)
    nz = expr(unreal.MaterialExpressionComponentMask, -1000, 1300)
    nz.set_editor_property("b", True)
    MEL.connect_material_expressions(nrm, "", nz, "")
    slope_sub = expr(unreal.MaterialExpressionSubtract, -850, 1300)
    MEL.connect_material_expressions(const(0.8, -1000, 1400), "", slope_sub, "A")
    MEL.connect_material_expressions(nz, "", slope_sub, "B")
    slope_k = expr(unreal.MaterialExpressionMultiply, -700, 1300)
    slope_k.set_editor_property("const_b", 6.0)
    MEL.connect_material_expressions(slope_sub, "", slope_k, "A")
    rock_a = clamp01(slope_k, -550, 1300)

    # Starter Content grass is straw-yellow: tint it a deep meadow green so it sits under the Megascans grass.
    tint = expr(unreal.MaterialExpressionConstant3Vector, -1150, -800)
    tint.set_editor_property("constant", unreal.LinearColor(0.15, 0.30, 0.07, 1.0))
    grass_t = expr(unreal.MaterialExpressionMultiply, -1000, -700)
    MEL.connect_material_expressions(grass_d, "RGB", grass_t, "A")
    MEL.connect_material_expressions(tint, "", grass_t, "B")
    forest_t = expr(unreal.MaterialExpressionMultiply, -1000, -300)
    MEL.connect_material_expressions(forest_d, "RGB", forest_t, "A")
    MEL.connect_material_expressions(const(0.8, -1150, -250), "", forest_t, "B")
    base1 = lerp(grass_t, "", forest_t, "", noise_a, -500, -600)
    base2 = lerp(base1, "", sand_d, "RGB", sand_a, -350, -500)
    base3 = lerp(base2, "", rock_d, "RGB", rock_a, -200, -400)
    nrm1 = lerp(grass_n, "RGB", forest_n, "RGB", noise_a, -500, 200)
    nrm2 = lerp(nrm1, "", sand_n, "RGB", sand_a, -350, 300)
    nrm3 = lerp(nrm2, "", rock_n, "RGB", rock_a, -200, 400)

    MEL.connect_material_property(base3, "", unreal.MaterialProperty.MP_BASE_COLOR)
    MEL.connect_material_property(nrm3, "", unreal.MaterialProperty.MP_NORMAL)
    MEL.connect_material_property(const(0.88, -200, 700), "", unreal.MaterialProperty.MP_ROUGHNESS)
    MEL.recompile_material(m)
    EAL.save_loaded_asset(m)
    log("Terrain material created")
    return m


# ------------------------------------------------------------------ 2. landscape
def build_landscape(terrain_mat):
    global ISLAND
    old = None
    for a in eas.get_all_level_actors():
        if a.get_class().get_name() == "Landscape" and not a.actor_has_tag(TAG):
            old = a
    for a in eas.get_all_level_actors():
        if a.get_actor_label() == "Hollowmere_Island":
            eas.destroy_actor(a)
    ISLAND = IEL.generate_island_landscape(old, terrain_mat, SEA, 16)
    if ISLAND is None:
        raise RuntimeError("Landscape generation failed")
    tag(ISLAND, "Hollowmere_Island", "Terrain")
    if old is not None:
        log("Removing original 248 m landscape (heights were copied into the new island)")
        eas.destroy_actor(old)
    log("Island landscape generated")


# ------------------------------------------------------------------ 4. ocean
def build_ocean():
    ok = False
    try:
        zone = spawn(unreal.WaterZone, unreal.Vector(0, 0, SEA), 0, "Hollowmere_WaterZone", "Water")
        zone.set_editor_property("zone_extent", unreal.Vector2D(400000.0, 400000.0))
        ocean = spawn(unreal.WaterBodyOcean, unreal.Vector(0, 0, SEA), 0, "Hollowmere_Ocean", "Water")
        comp = ocean.get_water_body_component()
        try:
            comp.set_editor_property("affects_landscape", False)
        except Exception as ex:
            log("affects_landscape: %s" % ex)
        try:
            comp.set_editor_property("ocean_extents", unreal.Vector2D(400000.0, 400000.0))
        except Exception as ex:
            log("ocean_extents: %s" % ex)
        spline = ocean.get_water_spline()
        spline.clear_spline_points(False)
        for p in IEL.get_coastline(48, -1500.0, SEA):
            spline.add_spline_point(p, unreal.SplineCoordinateSpace.WORLD, False)
        spline.set_closed_loop(True, False)
        spline.update_spline()
        ok = True
        log("Water plugin ocean created")
    except Exception as ex:
        log("Water plugin ocean failed (%s), using fallback plane" % ex)
    if not ok:
        mesh_actor(SM_PLANE, unreal.Vector(0, 0, SEA), (4000, 4000, 1), 0, MAT_WATER, "Hollowmere_OceanPlane", "Water", collision=False)


# ------------------------------------------------------------------ 5. forests
def pcg_block(loc, half_x, half_y, half_z, yaw, label):
    """Invisible, collision-free brush box that the forest graph subtracts (it removes points inside PCGBlock actors).
    A spawned BlockingVolume gets a cube brush with a half extent of 100."""
    box = spawn(unreal.BlockingVolume, loc, yaw, label, "PCG/Exclusions")
    if box is None:
        return None
    box.set_actor_scale3d(unreal.Vector(half_x / 100.0, half_y / 100.0, half_z / 100.0))
    box.set_actor_enable_collision(False)
    try:
        box.get_component_by_class(unreal.BrushComponent).set_collision_enabled(unreal.CollisionEnabled.NO_COLLISION)
    except Exception as ex:
        log("PCGBlock collision: %s" % ex)
    tags = list(box.get_editor_property("tags"))
    tags.append(unreal.Name("PCGBlock"))
    box.set_editor_property("tags", tags)
    return box


def build_forest_exclusions():
    """Keep trees off the beaches and seabed, and out of every story location."""
    step = 5
    for a in range(0, 360, step):
        r = IEL.get_coast_radius(float(a))
        inner = r - 25 * M          # forest stops 25 m before the waterline
        outer = r + 300 * M
        centre = (inner + outer) * 0.5
        half_len = (outer - inner) * 0.5
        half_wide = outer * math.tan(math.radians(step * 0.5)) * 1.25
        rad = math.radians(a)
        pcg_block(unreal.Vector(math.cos(rad) * centre, math.sin(rad) * centre, 0), half_len, half_wide, 120 * M, float(a), "PCGBlock_Coast_%03d" % a)
    # Clearings around story spots so no tree grows through a clue, a hut or the glade.
    pcg_block(unreal.Vector(500, -500, 0), 66 * M, 66 * M, 80 * M, 0, "PCGBlock_HollowGlade")
    clear = 0
    for actor in eas.get_all_level_actors():
        if not actor.actor_has_tag(TAG):
            continue
        cls = actor.get_class().get_name()
        label = actor.get_actor_label()
        if cls == "QuestTarget":
            half = 25 * M if label in ("Reach_Lighthouse", "Reach_HermitHut") else 7 * M
        elif cls in ("StoryNPC", "BoatDock"):
            half = 15 * M
        else:
            continue
        l = actor.get_actor_location()
        pcg_block(unreal.Vector(l.x, l.y, l.z), half, half, 40 * M, 0, "PCGBlock_" + label)
        clear += 1
    log("Forest exclusions placed: %d coast boxes, %d clearings" % (360 // step, clear))


ISLAND_GRAPH = GEN_DIR + "/PCG/PCG_IslandForest"
# Points per m2 for each sampler in the copied graph (original: trees 0.1, bushes 1, ground cover 5).
SAMPLER_DENSITY = {"SurfaceSampler_1": 0.08, "SurfaceSampler_2": 0.5, "SurfaceSampler_28": 1.5}


def island_forest_graph():
    """Copy of the original forest graph that samples only inside each volume, with lighter density.
    The original graph samples the whole landscape, which on the 2 km island exhausts video memory."""
    if not EAL.does_asset_exist(ISLAND_GRAPH):
        if not EAL.duplicate_asset("/Game/PCG/NewPCG_Forest", ISLAND_GRAPH):
            log("Could not copy forest graph; falling back to the original")
            return asset("/Game/PCG/NewPCG_Forest.NewPCG_Forest")
    graph = unreal.load_asset(ISLAND_GRAPH)
    input_node = graph.get_input_node()
    for n in graph.get_editor_property("nodes"):
        s = n.get_settings()
        if s and s.get_class().get_name() == "PCGSurfaceSamplerSettings":
            # Bound sampling to the owning volume (the graph reads the whole landscape otherwise).
            try:
                graph.add_edge(input_node, "In", n, "Bounding Shape")
            except Exception as ex:
                log("Bounding shape edge on %s: %s" % (n.get_name(), ex))
            try:
                s.set_editor_property("unbounded", False)
            except Exception as ex:
                log("Sampler %s unbounded: %s" % (n.get_name(), ex))
            if n.get_name() in SAMPLER_DENSITY:
                s.set_editor_property("points_per_squared_meter", SAMPLER_DENSITY[n.get_name()])
    EAL.save_loaded_asset(graph, False)
    log("Island forest graph ready: " + ISLAND_GRAPH)
    return graph


def build_forests():
    graph = island_forest_graph()
    volumes = []
    for a in eas.get_all_level_actors():
        if a.get_class().get_name() == "PCGVolume" and not a.actor_has_tag(TAG):
            volumes.append(a)
    for v in volumes:  # the original forest volume also uses the bounded copy
        comp = v.get_component_by_class(unreal.PCGComponent)
        if comp and graph:
            comp.cleanup_local(True)
            comp.set_graph(graph)
    if graph:
        for label, cx, cy, ex, ey in [("PCG_WhisperingWoods", 300, 380, 190, 190), ("PCG_WestForest", -150, -330, 140, 120), ("PCG_NorthForest", 420, 80, 120, 110)]:
            v = spawn(unreal.PCGVolume, pm(cx, cy, 0), 0, label, "PCG")
            v.set_actor_scale3d(unreal.Vector(ex, ey, 60))
            comp = v.get_component_by_class(unreal.PCGComponent)
            comp.set_graph(graph)
            volumes.append(v)
    build_forest_exclusions()
    for v in volumes:
        comp = v.get_component_by_class(unreal.PCGComponent)
        if comp:
            try:
                comp.generate(True)
            except Exception as ex:
                log("PCG generate %s: %s" % (v.get_actor_label(), ex))
    log("PCG volumes queued: %d" % len(volumes))


# ------------------------------------------------------------------ 6. gameplay
def build_docks_and_boat():
    docks = [
        ("DriftwoodPier", "Driftwood Pier", 180.0),
        ("GrottoDock", "Grotto Landing", angle_of(650, -80)),
        ("EastJetty", "Lighthouse Jetty", angle_of(-430, 520) + 14.0),
    ]
    for dock_id, name, ang in docks:
        shore = coast(ang, 12.0)
        sea_pt = coast(ang, -45.0)
        yaw = yaw_to(shore, sea_pt)  # pier points out to sea
        deck_z = SEA + 140.0
        mid = unreal.Vector((shore.x + sea_pt.x) / 2, (shore.y + sea_pt.y) / 2, deck_z)
        d = spawn(unreal.BoatDock, mid, yaw, "Dock_" + dock_id, "Docks")
        d.set_editor_property("dock_id", unreal.Name(dock_id))
        d.set_editor_property("display_name", unreal.Text(name))
        length = math.hypot(sea_pt.x - shore.x, sea_pt.y - shore.y)
        fwd = unreal.Vector(math.cos(math.radians(yaw)), math.sin(math.radians(yaw)), 0)
        right = unreal.Vector(-fwd.y, fwd.x, 0)
        d.get_editor_property("disembark_point").set_world_location(unreal.Vector(shore.x, shore.y, max(shore.z, deck_z) + 20), False, False)
        d.get_editor_property("disembark_point").set_world_rotation(unreal.Rotator(0, 0, yaw + 180), False, False)
        moor = unreal.Vector(sea_pt.x + right.x * 350, sea_pt.y + right.y * 350, SEA)
        d.get_editor_property("mooring_point").set_world_location(moor, False, False)
        d.get_editor_property("mooring_point").set_world_rotation(unreal.Rotator(0, 0, yaw + 90), False, False)
        zone = d.get_editor_property("landing_zone")
        zone.set_world_location(unreal.Vector(sea_pt.x, sea_pt.y, SEA), False, False)
        zone.set_box_extent(unreal.Vector(1400, 1400, 800))
        # Pier deck: planks on pillars
        segs = int(length / 400) + 1
        for i in range(segs + 1):
            t = i / float(segs)
            px, py = shore.x + (sea_pt.x - shore.x) * t, shore.y + (sea_pt.y - shore.y) * t
            mesh_actor(SM_CUBE, unreal.Vector(px, py, deck_z - 10), (4.2, 2.6, 0.18), yaw, MAT_WOOD_WORN, "%s_Deck%d" % (dock_id, i), "Docks")
            for side in (-1, 1):
                mesh_actor(SM_CYL, unreal.Vector(px + right.x * 120 * side, py + right.y * 120 * side, SEA - 250), (0.3, 0.3, 4.2), 0, MAT_WOOD_DARK, "%s_Post%d_%d" % (dock_id, i, side), "Docks")
        if dock_id == "DriftwoodPier":
            unreal.log("Pier at %s" % mid)

    # The boat starts out at sea, south of the cove, facing the pier.
    pier = coast(180.0, -45.0)
    start = unreal.Vector(pier.x - 22000, pier.y + 3000, SEA)
    boat = spawn(unreal.TravellerBoat, start, yaw_to(start, pier), "Hollowmere_Boat", "Boat")
    set_comp_mesh(boat.get_editor_property("hull"), SM_CUBE, (0, 0, 10), (4.8, 1.7, 0.55), MAT_WOOD)
    set_comp_mesh(boat.get_editor_property("hull_detail"), SM_CUBE, (40, 0, 42), (0.35, 1.55, 0.08), MAT_WOOD_DARK)
    set_comp_mesh(boat.get_editor_property("mast"), SM_CONE, (235, 0, 10), (0.9, 1.7, 0.55), MAT_WOOD, rot=(0, -90, 0))
    log("Docks and boat placed")
    return start


def build_regions():
    regions = [
        ("DriftwoodCove", -470, 10, 110, 140),
        ("CastawayBeach", -400, -290, 150, 150),
        ("LighthousePoint", -440, 540, 150, 170),
        ("WhisperingWoods", 300, 380, 220, 220),
        ("Highlands", 140, -430, 240, 220),
        ("SmugglersGrotto", 640, -80, 70, 60),
        ("HollowGlade", 5, -5, 72, 72),
    ]
    for rid, cx, cy, ex, ey in regions:
        r = spawn(unreal.RegionVolume, unreal.Vector(cx * M, cy * M, 0), 0, "Region_" + rid, "Regions")
        r.set_editor_property("region_id", unreal.Name(rid))
        r.get_editor_property("bounds").set_box_extent(unreal.Vector(ex * M, ey * M, 40000))
    log("Regions placed")


def build_thorn_gate():
    gate = spawn(unreal.RegionGate, pm(5, -5, 0), 0, "Gate_HollowGlade_Thorns", "Regions")
    gate.set_editor_property("region_id", unreal.Name("HollowGlade"))
    barrier = gate.get_editor_property("barrier")
    detail = gate.get_editor_property("barrier_detail")
    barrier.set_static_mesh(SM_ROCK)
    barrier.set_material(0, MAT_BASALT)
    detail.set_static_mesh(SM_BUSH)
    origin = gate.get_actor_location()
    radius = 60.0 * M
    n = 110
    for i in range(n):
        a = 2 * math.pi * i / n
        x, y = origin.x + math.cos(a) * radius, origin.y + math.sin(a) * radius
        z = ground(x, y)
        rel = unreal.Vector(x - origin.x, y - origin.y, z - origin.z - 40)
        barrier.add_instance(unreal.Transform(rel, unreal.Rotator(0, 0, (i * 47) % 360), unreal.Vector(1.4, 1.1, 2.6 + (i % 3) * 0.4)), False)
        rel2 = unreal.Vector(rel.x * 0.985, rel.y * 0.985, rel.z + 80)
        detail.add_instance(unreal.Transform(rel2, unreal.Rotator(0, 0, (i * 71) % 360), unreal.Vector(3.0, 3.0, 4.0)), False)
    if S_COLLAPSE:
        gate.get_editor_property("open_sound").set_sound(S_COLLAPSE)
    # Braziers E, W, N, S (order of the verse: E=0, W=1, N=2, S=3)
    for idx, (ang, label) in enumerate([(90, "East"), (270, "West"), (0, "North"), (180, "South")]):
        a = math.radians(ang)
        loc = pm(5 + math.cos(a) * 72, -5 + math.sin(a) * 72, 0)
        t = quest_target("WardBrazier", loc, "Brazier_" + label, "Quest/Braziers", SM_CYL, (0.7, 0.7, 1.1), MAT_STONE,
                         prompt="Light the brazier", seq=idx, glow=False)
        set_comp_mesh(t.get_editor_property("lid_mesh"), SM_CYL, (0, 0, 110), (1.0, 1.0, 0.15), MAT_RUST)
        add_fire(t, 125)
    quest_target("ThornWall", pm(5, -75, 0), "Reach_ThornWall", "Quest", reach=True, radius=2500, glow=False)
    log("Thorn gate and braziers placed")


def build_story_locations():
    # ---- Prologue: wreck on the cove beach, west of the pier
    wreck_loc = coast(196.0, 18.0, 40)
    w = quest_target("Wreck", wreck_loc, "Wreck_GullsMercy", "Quest/Prologue", SM_CUBE, (9.0, 2.8, 2.2), MAT_WOOD_DARK,
                     prompt="Search the wreck", yaw=35)
    w.set_actor_rotation(unreal.Rotator(roll=18, pitch=-8, yaw=35), False)
    mesh_actor(SM_CYL, unreal.Vector(wreck_loc.x + 200, wreck_loc.y - 150, wreck_loc.z + 250), (0.25, 0.25, 7.0), 0, MAT_WOOD, "Wreck_Mast", "Props", pitch=50)

    # ---- Mission 1: castaway camp on Castaway Beach
    cam_ang = angle_of(-470, -270)
    camp = coast(cam_ang, 45.0)
    quest_target("CastawayCamp", camp, "Reach_CastawayCamp", "Quest/M1", reach=True, radius=1400, glow=False)
    mesh_actor(SM_CONE, unreal.Vector(camp.x, camp.y, camp.z + 90), (2.6, 2.6, 1.8), 20, MAT_WOOD_WORN, "Camp_Tent", "Props")
    j = quest_target("SilasJournal", unreal.Vector(camp.x + 160, camp.y + 60, camp.z + 5), "Silas_Journal", "Quest/M1", SM_CUBE,
                     (0.35, 0.25, 0.06), MAT_WOOD_DARK, prompt="Read the journal", always=True)
    set_comp_mesh(j.get_editor_property("lid_mesh"), SM_CUBE, (0, 0, -20), (0.8, 0.6, 0.35), MAT_WOOD)
    mesh_actor(SM_CYL, unreal.Vector(camp.x - 250, camp.y + 120, camp.z), (1.0, 1.0, 0.15), 0, MAT_STONE, "Camp_FirePit", "Props")

    # ---- Mission 2: lighthouse
    lh = pm(-430, 520, 0)
    mesh_actor(SM_CYL, unreal.Vector(lh.x, lh.y, lh.z + 1100), (6.0, 6.0, 22.0), 0, MAT_WALL, "Lighthouse_Tower", "Lighthouse")
    mesh_actor(SM_CYL, unreal.Vector(lh.x, lh.y, lh.z + 2280), (4.5, 4.5, 3.0), 0, MAT_GLASS, "Lighthouse_Lantern", "Lighthouse", collision=False)
    mesh_actor(SM_CONE, unreal.Vector(lh.x, lh.y, lh.z + 2560), (5.2, 5.2, 2.6), 0, MAT_RUST, "Lighthouse_Roof", "Lighthouse")
    mesh_actor(SM_CUBE, unreal.Vector(lh.x + 700, lh.y - 600, lh.z + 150), (5.0, 4.0, 3.0), 30, MAT_WOOD_WORN, "Keeper_Shed", "Lighthouse")
    quest_target("Lighthouse", lh, "Reach_Lighthouse", "Quest/M2", reach=True, radius=2600, glow=False)
    lamp_door = unreal.Vector(lh.x - 330, lh.y - 120, lh.z)
    lamp = quest_target("LighthouseLamp", lamp_door, "Lighthouse_Lamp", "Quest/M2", SM_CUBE, (0.2, 1.4, 2.4), MAT_WOOD_DARK,
                        prompt="Refill and light the lamp", yaw=yaw_to(lamp_door, lh))
    lamp.set_editor_property("spot_spin_speed", 45.0)
    lamp.set_editor_property("activated_light_intensity", 60000.0)
    spot = lamp.get_editor_property("spot")
    spot.set_world_location(unreal.Vector(lh.x, lh.y, lh.z + 2300), False, False)
    spot.set_world_rotation(unreal.Rotator(0, -4, 0), False, False)
    lamp.get_editor_property("activated_light").set_world_location(unreal.Vector(lh.x, lh.y, lh.z + 2300), False, False)
    oil = [coast(angle_of(-430, 520) + 9, 14.0, 20), unreal.Vector(lh.x + 760, lh.y - 480, ground(lh.x + 760, lh.y - 480) + 20), coast(angle_of(-430, 520) - 7, 10.0, 20)]
    for i, p in enumerate(oil):
        quest_target("OilCan", p, "OilCan_%d" % i, "Quest/M2", SM_CYL, (0.3, 0.3, 0.45), MAT_RUST, prompt="Take the oil can", consume=True)

    # ---- Mission 3: woods entrance, blue lanterns, hermit hut
    eye = pm(100, 190, 0)
    quest_target("WoodsEntrance", eye, "Stone_CarvedEye", "Quest/M3", SM_ROCK, (1.2, 1.2, 3.2), MAT_BASALT,
                 prompt="Examine the carved eye", reach=True, always=True, radius=1100, glow=False)
    lantern_pts = [(150, 245), (205, 300), (255, 280), (305, 345), (345, 395)]
    for i, (x, y) in enumerate(lantern_pts):
        lt = quest_target("BlueLantern", pm(x, y, 0), "BlueLantern_%d" % i, "Quest/M3", SM_CYL, (0.18, 0.18, 1.6), MAT_WOOD_DARK,
                          prompt="Light the lantern", seq=i, glow=True, glow_color=(0.35, 0.6, 1.0))
        set_comp_mesh(lt.get_editor_property("lid_mesh"), SM_SPHERE, (0, 0, 175), (0.35, 0.35, 0.45), MAT_GLASS)
        lt.set_editor_property("lid_open_rotation", unreal.Rotator(0, 0, 0))
        al = lt.get_editor_property("activated_light")
        al.set_relative_location(unreal.Vector(0, 0, 180), False, False)
        al.set_light_color(unreal.LinearColor(0.35, 0.55, 1.0, 1.0))
        lt.set_editor_property("activated_light_intensity", 12000.0)
    # decoy lanterns that are not on the path
    for i, (x, y) in enumerate([(190, 360), (290, 250), (240, 420)]):
        mesh_actor(SM_CYL, pm(x, y, 80), (0.18, 0.18, 1.6), 0, MAT_WOOD_DARK, "DecoyLantern_%d" % i, "Props")
    hut = pm(395, 445, 0)
    quest_target("HermitHut", hut, "Reach_HermitHut", "Quest/M3", reach=True, radius=1500, glow=False)
    mesh_actor(SM_CUBE, unreal.Vector(hut.x + 300, hut.y + 200, hut.z + 150), (6.0, 5.0, 3.2), 15, MAT_WOOD_WORN, "Hermit_Hut", "Props")
    mesh_actor(SM_CONE, unreal.Vector(hut.x + 300, hut.y + 200, hut.z + 450), (7.0, 6.0, 2.2), 15, MAT_WOOD_DARK, "Hermit_HutRoof", "Props")
    maren = spawn(unreal.StoryNPC, unreal.Vector(hut.x - 50, hut.y - 30, hut.z + 95), 200, "NPC_Maren", "NPC")
    maren.set_editor_property("quest_id", unreal.Name("Maren"))

    # ---- Mission 4: moonpetals (woods, below the lighthouse, northern cliffs)
    petals = [pm(240, 470, 10), coast(angle_of(-430, 520) + 22, 20.0, 10), pm(575, 200, 10)]
    for i, p in enumerate(petals):
        quest_target("Moonpetal", p, "Moonpetal_%d" % i, "Quest/M4", SM_BUSH, (0.35, 0.35, 0.35), None,
                     prompt="Pick the moonpetal", consume=True, glow=True, glow_color=(0.7, 0.8, 1.0))

    # ---- Mission 5: Smuggler's Grotto (north notch, sea access)
    g_ang = angle_of(650, -80)
    inner = coast(g_ang, 35.0)
    for k, (dx, dy, s) in enumerate([(-600, -900, 9), (-600, 900, 9), (-1100, 0, 11), (-300, -1300, 7), (-300, 1300, 7)]):
        a = math.radians(g_ang)
        rx = inner.x + math.cos(a) * dx - math.sin(a) * dy
        ry = inner.y + math.sin(a) * dx + math.cos(a) * dy
        # Root the rock at the lowest ground under its footprint so it never hangs over the notch.
        foot = s * 45.0
        low = min(ground(rx + fx * foot, ry + fy * foot) for fx in (-1, 0, 1) for fy in (-1, 0, 1))
        mesh_actor(SM_ROCK, unreal.Vector(rx, ry, low - 250), (s, s, s * 1.3), k * 63, MAT_BASALT, "Grotto_Rock%d" % k, "Grotto")
    for i, (sym, off) in enumerate([("Sun", -380), ("Moon", 0), ("Tide", 380)]):
        a = math.radians(g_ang + 90)
        p = unreal.Vector(inner.x + math.cos(a) * off, inner.y + math.sin(a) * off, 0)
        p.z = ground(p.x, p.y)
        order = {"Sun": 0, "Moon": 1, "Tide": 2}[sym]
        quest_target("GrottoTablet", p, "Tablet_" + sym, "Quest/M5", SM_CUBE, (0.25, 1.2, 1.8), MAT_MARBLE,
                     prompt="Press the %s tablet" % sym, seq=order, glow=False, yaw=g_ang, mesh_offset=(0, 0, 90))
    casket_loc = coast(g_ang, 48.0, 0)
    c = quest_target("SilverCasket", casket_loc, "Silver_Casket", "Quest/M5", SM_CUBE, (0.9, 0.55, 0.45), MAT_CHROME,
                     prompt="Open the casket", yaw=g_ang + 180, mesh_offset=(0, 0, 22))
    set_comp_mesh(c.get_editor_property("lid_mesh"), SM_CUBE, (0, -27, 50), (0.92, 0.57, 0.1), MAT_GOLD)
    c.set_editor_property("lid_open_rotation", unreal.Rotator(roll=-105, pitch=0, yaw=0))
    c.get_editor_property("activated_light").set_light_color(unreal.LinearColor(1.0, 0.8, 0.4, 1.0))
    c.set_editor_property("activated_light_intensity", 6000.0)

    # ---- Mission 6: landmarks
    ts = pm(260, -500, 0)
    t1 = quest_target("Landmark", ts, "Landmark_TwinStones", "Quest/M6", SM_ROCK, (1.3, 1.3, 4.0), MAT_BASALT,
                      prompt="Examine the twin stones", unique="Landmark_TwinStones", glow=False, mesh_offset=(0, -250, 0))
    set_comp_mesh(t1.get_editor_property("lid_mesh"), SM_ROCK, (0, 250, 0), (1.3, 1.3, 3.6), MAT_BASALT)
    t1.set_editor_property("lid_open_rotation", unreal.Rotator(0, 0, 0))
    fo = pm(-40, -530, 0)
    t2 = quest_target("Landmark", fo, "Landmark_FallenOak", "Quest/M6", SM_TREE_FALLEN, (1, 1, 1), None,
                      prompt="Examine the split oak", unique="Landmark_FallenOak", glow=False)
    t2.get_editor_property("mesh").set_relative_rotation(unreal.Rotator(roll=0, pitch=-84, yaw=0), False, False)
    ow = pm(300, -255, 0)
    t3 = quest_target("Landmark", ow, "Landmark_OldWell", "Quest/M6", SM_CYL, (2.4, 2.4, 1.0), MAT_BRICK,
                      prompt="Examine the old well", unique="Landmark_OldWell", glow=False, mesh_offset=(0, 0, 50))
    for k in (-1, 1):
        mesh_actor(SM_CUBE, unreal.Vector(ow.x + k * 110, ow.y, ow.z + 200), (0.15, 0.15, 2.6), 0, MAT_WOOD_DARK, "Well_Post%d" % k, "Props")
    mesh_actor(SM_CONE, unreal.Vector(ow.x, ow.y, ow.z + 360), (2.8, 2.8, 0.9), 0, MAT_WOOD_DARK, "Well_Roof", "Props")
    log("Story locations placed")


def build_cabin_and_princess():
    # Original cabin is centred around (500, -447); the bed (upstairs) around (-108, -465, 667).
    bed = None
    for a in eas.get_all_level_actors():
        if a.get_actor_label() == "Bed_Smania_Caesar__Caesar_bed_linen":
            bed = a
    if bed:
        origin, extent = bed.get_actor_bounds(False)
        top = origin.z + extent.z
        long_axis_x = extent.x >= extent.y
        log("Bed bounds origin=%s extent=%s" % (origin, extent))
    else:
        origin, top, long_axis_x = unreal.Vector(-108, -465, 632), 689.0, False
    yaw = 0.0 if long_axis_x else 90.0
    princess = spawn(unreal.PrincessCharacter, unreal.Vector(origin.x, origin.y, top + 92), yaw, "Princess_Aurelia", "NPC")
    floor_z = top - 100.0
    side = unreal.Vector(-math.sin(math.radians(yaw)), math.cos(math.radians(yaw)), 0)
    wake = unreal.Vector(origin.x + side.x * 160, origin.y + side.y * 160, floor_z + 95)
    princess.set_editor_property("wake_location", wake)
    princess.set_editor_property("wake_yaw", yaw - 90)
    quest_target("CabinDoor", unreal.Vector(500, -447, 150), "Reach_Cabin", "Quest/M8", reach=True, radius=1150, glow=False)
    log("Princess placed on the bed (yaw %.0f). Check her pose in the editor and adjust Sleep Mesh Offset/Rotation if needed." % yaw)


def build_lost_pages():
    spots = [(-520, 90), (-330, -420), (-300, 380), (40, 300), (480, 260), (560, -260), (-40, -430), (200, -620), (90, 60), (-180, 150)]
    for i, (x, y) in enumerate(spots):
        # Pull a page inland until it sits at least 80 cm above the sea, so none end up underwater.
        for _ in range(20):
            if ground(x * M, y * M) > SEA + 80:
                break
            x, y = x * 0.94, y * 0.94
        quest_target("LostPage", pm(x, y, 15), "LostPage_%d" % (i + 1), "Quest/LostPages", SM_CUBE, (0.3, 0.22, 0.02), MAT_WALL,
                     prompt="Pick up the torn page", consume=True, always=True, unique="LostPage_%d" % (i + 1),
                     glow=False, yaw=i * 37)
    log("Lost pages placed")


def build_world_systems(boat_start):
    # player start on the boat
    for a in eas.get_all_level_actors():
        if a.get_class().get_name() == "PlayerStart":
            a.set_actor_location(unreal.Vector(boat_start.x, boat_start.y, SEA + 300), False, True)
    # menu camera: from the sea, south-east, looking at the island
    cam_loc = unreal.Vector(-95000, 70000, SEA + 3500)
    cam = spawn(unreal.CameraActor, cam_loc, 0, "MenuCamera", "Systems")
    look = unreal.MathLibrary.find_look_at_rotation(cam_loc, unreal.Vector(-10000, 10000, 1500))
    cam.set_actor_rotation(look, False)
    tags = list(cam.get_editor_property("tags"))
    tags.append(unreal.Name("MenuCamera"))
    cam.set_editor_property("tags", tags)
    cam.get_editor_property("camera_component").set_editor_property("field_of_view", 60.0)

    mc = spawn(unreal.IslandMapCapture, unreal.Vector(0, 0, 0), 0, "MapCapture", "Systems")
    mc.set_editor_property("map_world_size", 190000.0)
    spawn(unreal.IslandAtmosphere, unreal.Vector(0, 0, 2000), 0, "CurseAtmosphere", "Systems")

    nav = spawn(unreal.NavMeshBoundsVolume, unreal.Vector(0, 0, 0), 0, "NavBounds", "Systems")
    nav.set_actor_scale3d(unreal.Vector(900, 900, 60))

    # The template's big blocking volume around the cabin would block the player: keep it for PCG, drop collision.
    for a in eas.get_all_level_actors():
        if a.get_class().get_name() == "BlockingVolume":
            try:
                a.get_editor_property("brush_component").set_collision_profile_name("NoCollision")
                log("Disabled collision on %s" % a.get_actor_label())
            except Exception as ex:
                log("BlockingVolume: %s" % ex)

    for label, (x, y), snd in [("Amb_WindCove", (-480, 0), S_WIND), ("Amb_WindCliffs", (560, -60), S_WIND), ("Amb_BirdsWoods", (300, 380), S_BIRDS), ("Amb_BirdsGlade", (5, -5), S_BIRDS)]:
        if snd:
            s = spawn(unreal.AmbientSound, pm(x, y, 300), 0, label, "Audio")
            s.get_editor_property("audio_component").set_sound(snd)

    ws = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world().get_world_settings()
    ws.set_editor_property("default_game_mode", unreal.IslandGameMode)
    try:
        ws.set_editor_property("kill_z", SEA - 6000.0)
    except Exception:
        pass
    log("World systems placed")


# ------------------------------------------------------------------ main
def main():
    open_target_map()
    terrain = build_terrain_material()
    build_landscape(terrain)
    build_ocean()
    build_regions()
    boat_start = build_docks_and_boat()
    build_thorn_gate()
    build_story_locations()
    build_cabin_and_princess()
    build_lost_pages()
    build_world_systems(boat_start)
    build_forests()
    les.save_current_level()
    EAL.save_directory(GEN_DIR, only_if_is_dirty=True, recursive=True)
    log("Island_Main saved")


try:
    main()
except Exception as ex:
    import traceback
    log("BUILD FAILED: %s\n%s" % (ex, traceback.format_exc()))
finally:
    with open(os.path.join(unreal.Paths.project_saved_dir(), "BuildIsland.log"), "w", encoding="utf-8") as f:
        f.write("\n".join(LOG))
