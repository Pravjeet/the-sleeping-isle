"""
Sets SICKA DYNASTY's own demo town (MAP_Demo: every building, prop, light, decal, effect and its foliage; not its sky,
sun or fog) down in the red area of the marked map, on the ground reshape_island.py flattened for it.
Run after reshape_island.py, before lay_roads.py. Re-running replaces the town. Log: Saved/SickaTown.log
"""
import unreal, os, json, math

SAVED = unreal.Paths.project_saved_dir()
LOG = os.path.join(SAVED, "SickaTown.log")
lines = []


def log(msg):
    lines.append(str(msg))
    unreal.log("[sicka] " + str(msg))


les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
IEL = unreal.IslandEditorLibrary
les.load_level("/Game/Maps/Island_Main")
PLAN = json.load(open(os.path.join(SAVED, "Markup", "Plan.json")))
T = PLAN["town"]
yaw = math.radians(T["yaw"])
cs, sn = math.cos(yaw), math.sin(yaw)

old = [a for a in eas.get_all_level_actors() if a.get_actor_label().startswith("Sicka_")]
for a in old:
    eas.destroy_actor(a)
log("removed %d old town actors" % len(old))
reg = [a for a in eas.get_all_level_actors() if a.get_actor_label() == "Region_SickaDynasty"]
if reg:
    l = reg[0].get_actor_location()
    e = reg[0].get_editor_property("bounds").get_editor_property("box_extent")
    n = IEL.remove_foliage([], unreal.Vector2D(l.x - e.x, l.y - e.y), unreal.Vector2D(l.x + e.x, l.y + e.y))
    log("removed %d foliage instances in the town" % n)

skip = ["BP_Sky_Sphere_C", "LightmassImportanceVolume", "SphereReflectionCapture", "DirectionalLight", "SkyLight",
        "ExponentialHeightFog", "PostProcessVolume", "GroupActor", "SkyAtmosphere", "VolumetricCloud"]
tx = T["x"] - (T["cx"] * cs - T["cy"] * sn)
ty = T["y"] - (T["cx"] * sn + T["cy"] * cs)
xform = unreal.Transform(unreal.Vector(tx, ty, T["z"]), unreal.Rotator(roll=0, pitch=0, yaw=T["yaw"]), unreal.Vector(1, 1, 1))
n = IEL.import_level_actors("/Game/SICKA_DYNASTY/Maps/MAP_Demo", xform, skip, "Sicka_", "Hollowmere/SickaDynasty")
log("SICKA DYNASTY town: %d actors placed" % n)
small = 0
for a in eas.get_all_level_actors():
    if not a.get_actor_label().startswith("Sicka_") or a.get_class().get_name() != "StaticMeshActor":
        continue
    smc = a.static_mesh_component
    smc.set_mobility(unreal.ComponentMobility.STATIC)
    o, e = a.get_actor_bounds(False)
    r = math.hypot(e.x, e.y)
    if r < 250:
        smc.set_editor_property("ld_max_draw_distance", 9000.0); small += 1
    elif r < 900:
        smc.set_editor_property("ld_max_draw_distance", 25000.0); small += 1
log("draw distance capped on %d small props" % small)


les.save_current_level()
log("saved")
with open(LOG, "w", encoding="utf-8") as fh:
    fh.write("\n".join(lines))
