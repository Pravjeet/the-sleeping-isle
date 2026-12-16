"""Run inside the full (GUI) editor after build_island.py:

    UnrealEditor.exe PCGCabin.uproject -ExecutePythonScript="<path>/finalize_island.py"

It generates every PCG forest, waits until generation settles, takes verification
screenshots from fixed cameras into Saved/Screenshots/Hollowmere, saves Island_Main and quits.
Set QUIT_WHEN_DONE = False to keep the editor open afterwards.
"""
import os
import time
import unreal

QUIT_WHEN_DONE = True
MAP = "/Game/Maps/Island_Main"
SHOT_DIR = os.path.join(unreal.Paths.project_saved_dir(), "Screenshots", "Hollowmere")
LOG_PATH = os.path.join(unreal.Paths.project_saved_dir(), "FinalizeIsland.log")

les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)

SHOTS = [
    # name, camera location, look-at target
    ("01_Aerial", (-115000, -70000, 62000), (5000, 5000, 0)),
    ("02_ArrivalPier", (-79000, 3000, 900), (-51948, 0, 200)),
    ("03_Princess", (20, -451, 990), (-114, -451, 750)),
    ("04_Lighthouse", (-36000, 44000, 4800), (-43000, 52000, 4200)),
    ("05_Woods", (21000, 29000, 1400), (30000, 38000, 500)),
    ("06_Grotto", (76000, -8000, 900), (61000, -7500, -150)),
    ("07_HollowGlade", (-9000, -9000, 3500), (500, -500, 300)),
]

state = {"phase": "load", "t": time.time(), "last": -1, "stable_since": 0.0, "shot": 0, "cams": [], "handle": None}
lines = []


def log(msg):
    lines.append(msg)
    unreal.log("[Finalize] " + msg)
    with open(LOG_PATH, "w", encoding="utf-8") as f:
        f.write("\n".join(lines))


def pcg_volumes():
    return [a for a in eas.get_all_level_actors() if a.get_class().get_name() == "PCGVolume"]


def instance_count():
    total = 0
    for v in pcg_volumes():
        for c in v.get_components_by_class(unreal.InstancedStaticMeshComponent):
            total += c.get_instance_count()
    return total


SEA = -500.0
BEACH_MARGIN = 2500.0   # no trees within 25 m of the coastline
MIN_GROUND = SEA + 120  # nor anything rooted below 1.2 m above the sea
CELL = 5000.0


def prune_forests():
    """Remove generated instances on beaches, under water and inside PCGBlock clearings, then freeze the
    result (Generate On Demand) so it is not regenerated at load time."""
    iel = unreal.IslandEditorLibrary
    coast_cache = {}

    def coast_r(deg):
        k = int(round(deg)) % 360
        if k not in coast_cache:
            coast_cache[k] = iel.get_coast_radius(float(k))
        return coast_cache[k]

    grid = {}
    clearings = 0
    for a in eas.get_all_level_actors():
        if not a.actor_has_tag("PCGBlock") or a.get_actor_label().startswith("PCGBlock_Coast"):
            continue
        o, e = a.get_actor_bounds(False)
        box = (o.x - e.x, o.x + e.x, o.y - e.y, o.y + e.y)
        clearings += 1
        for gx in range(int(box[0] // CELL), int(box[1] // CELL) + 1):
            for gy in range(int(box[2] // CELL), int(box[3] // CELL) + 1):
                grid.setdefault((gx, gy), []).append(box)

    import math
    removed = 0
    kept = 0
    for v in pcg_volumes():
        for c in v.get_components_by_class(unreal.InstancedStaticMeshComponent):
            doomed = []
            for i in range(c.get_instance_count()):
                p = c.get_instance_transform(i, True).translation
                bad = p.z < MIN_GROUND
                if not bad:
                    r = math.hypot(p.x, p.y)
                    bad = r > coast_r(math.degrees(math.atan2(p.y, p.x))) - BEACH_MARGIN
                if not bad:
                    for b in grid.get((int(p.x // CELL), int(p.y // CELL)), ()):
                        if b[0] <= p.x <= b[1] and b[2] <= p.y <= b[3]:
                            bad = True
                            break
                if bad:
                    doomed.append(i)
            if doomed:
                c.remove_instances(doomed)
            removed += len(doomed)
            kept += c.get_instance_count()
        comp = v.get_component_by_class(unreal.PCGComponent)
        if comp:
            comp.set_editor_property("generation_trigger", unreal.PCGComponentGenerationTrigger.GENERATE_ON_DEMAND)
    log("Pruned %d instances (beach/sea/%d clearings); %d remain; volumes frozen (on demand)" % (removed, clearings, kept))


def finish():
    for cam in state["cams"]:
        eas.destroy_actor(cam)
    les.save_current_level()
    log("Saved %s with %d PCG instances" % (MAP, instance_count()))
    unreal.unregister_slate_post_tick_callback(state["handle"])
    if QUIT_WHEN_DONE:
        unreal.SystemLibrary.quit_editor()


def tick(_dt):
    now = time.time()
    phase = state["phase"]
    try:
        if state.get("busy"):
            return  # load_level pumps Slate ticks; never re-enter
        if phase == "load" and now - state["t"] > 15:
            state.update(phase="loading", busy=True)
            world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()
            if not world or world.get_name() != "Island_Main":
                les.load_level(MAP)
            state["busy"] = False
            for v in pcg_volumes():
                comp = v.get_component_by_class(unreal.PCGComponent)
                if comp:
                    comp.generate(True)
            log("Generation started on %d PCG volumes" % len(pcg_volumes()))
            state.update(phase="generate", t=now, stable_since=now)
        elif phase == "generate" and now - state["t"] > 5:
            count = instance_count()
            if count != state["last"]:
                state.update(last=count, stable_since=now)
                log("PCG instances: %d" % count)
            settled = count > 0 and now - state["stable_since"] > 45
            if settled or now - state["t"] > 1800:
                log("Generation settled at %d instances" % count)
                state["busy"] = True
                prune_forests()
                les.save_current_level()  # save before screenshots, which can stall in a background window
                log("Saved %s with %d PCG instances" % (MAP, instance_count()))
                state["busy"] = False
                state.update(phase="warmup", t=time.time())
        elif phase == "warmup" and now - state["t"] > 90:
            os.makedirs(SHOT_DIR, exist_ok=True)
            state.update(phase="shots", t=now - 100)
        elif phase == "shots" and now - state["t"] > 4:
            task = state.get("task")
            if task is not None and not task.is_task_done() and now - state["t"] < 20:
                return  # keep the task referenced until the screenshot is written
            i = state["shot"]
            if i >= len(SHOTS):
                state["phase"] = "done"
                finish()
                return
            name, loc, target = SHOTS[i]
            start = unreal.Vector(*loc)
            rot = unreal.MathLibrary.find_look_at_rotation(start, unreal.Vector(*target))
            cam = eas.spawn_actor_from_class(unreal.CameraActor, start, rot)
            cam.camera_component.set_editor_property("field_of_view", 75.0)
            state["cams"].append(cam)
            path = os.path.join(SHOT_DIR, name + ".png").replace("\\", "/")
            state.update(shot=i + 1, t=now, busy=True)  # screenshot call pumps ticks too
            state["task"] = unreal.AutomationLibrary.take_high_res_screenshot(1600, 900, path, cam)
            state["busy"] = False
            log("Screenshot requested: " + name)
    except Exception as ex:
        import traceback
        log("ERROR in phase %s: %s\n%s" % (phase, ex, traceback.format_exc()))
        state["phase"] = "done"
        unreal.unregister_slate_post_tick_callback(state["handle"])


# Keep ticking and rendering at full speed even when the editor window is behind other windows.
try:
    unreal.get_default_object(unreal.EditorPerformanceSettings).set_editor_property("throttle_cpu_when_not_foreground", False)
except Exception as ex:
    unreal.log_warning("[Finalize] could not disable background throttling: %s" % ex)
state["handle"] = unreal.register_slate_post_tick_callback(tick)
log("Finalize script armed")
