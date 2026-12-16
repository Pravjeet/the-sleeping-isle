"""GUI editor: screenshots of the cabin and fine ray probes of its doorway and stairs.

    UnrealEditor.exe PCGCabin.uproject /Game/Maps/Island_Main -ExecCmds="py <this file>"

Writes Saved/Screenshots/Cabin/*.png and Saved/CabinFine.txt, then quits.
"""
import os
import time
import unreal

SHOT_DIR = os.path.join(unreal.Paths.project_saved_dir(), "Screenshots", "Cabin")
OUT = os.path.join(unreal.Paths.project_saved_dir(), "CabinFine.txt")
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
world = unreal.get_editor_subsystem(unreal.UnrealEditorSubsystem).get_editor_world()

SHOTS = [
    ("01_Front", (2600, -450, 520), (1000, -450, 420)),
    ("02_FrontLeft", (2000, -1700, 600), (1000, -450, 400)),
    ("03_Interior", (960, -300, 430), (200, -500, 380)),
    ("04_Stairs", (880, -120, 520), (540, -420, 430)),
    ("05_Loft", (420, -300, 900), (-110, -450, 720)),
    ("06_Back", (-1500, -450, 600), (0, -450, 450)),
    ("07_Ground", (700, -800, 330), (300, -300, 330)),
]

state = {"phase": "wait", "t": time.time(), "shot": 0, "task": None, "handle": None, "cams": []}
ignore = [a for a in eas.get_all_level_actors() if a.get_class().get_name() in ("BlockingVolume", "PrincessCharacter")]


def hit(a, b):
    h = unreal.SystemLibrary.line_trace_single(
        world, unreal.Vector(*a), unreal.Vector(*b),
        unreal.TraceTypeQuery.TRACE_TYPE_QUERY1, True, ignore, unreal.DrawDebugTrace.NONE, True)
    if h is None:
        return None
    t = h.to_tuple()
    who = t[9].get_actor_label().replace("SM_SimpleCabin_SM_", "") if t[9] else "?"
    return (t[4], who)


def probes():
    L = []
    # Front glass wall: trace -X from outside at several heights; show the x of the first hit.
    for z in (300, 380, 470):
        L.append("--- front wall, trace x 1300->700 at z=%d: y: hitX/actor" % z)
        y = -1000
        while y <= 100:
            r = hit((1300, y, z), (700, y, z))
            L.append("  y=%5d  %s" % (y, "open" if r is None else "%.0f %s" % (r[0].x, r[1])))
            y += 25
    # Back wall.
    for z in (320, 450):
        L.append("--- back wall, trace x -900->200 at z=%d" % z)
        y = -1000
        while y <= 100:
            r = hit((-900, y, z), (200, y, z))
            L.append("  y=%5d  %s" % (y, "open" if r is None else "%.0f %s" % (r[0].x, r[1])))
            y += 50
    # Side (roof) walls at head height from the centre outward.
    for x in (0, 300, 700):
        for z in (320, 450):
            r1 = hit((x, -450, z), (x, 400, z))
            r2 = hit((x, -450, z), (x, -1400, z))
            L.append("side x=%d z=%d  +Y:%s  -Y:%s" % (x, z, r1 and "%.0f %s" % (r1[0].y, r1[1]),
                                                      r2 and "%.0f %s" % (r2[0].y, r2[1])))
    # Stairs: every surface down each column.
    for x in (500, 520, 550, 580, 600):
        L.append("--- stairs column x=%d" % x)
        y = -580
        while y <= -120:
            zs = []
            z_from = 1000.0
            for _ in range(5):
                r = hit((x, y, z_from), (x, y, 150))
                if r is None:
                    break
                zs.append("%d:%s" % (round(r[0].z), r[1]))
                z_from = r[0].z - 3
            L.append("  y=%5d  %s" % (y, zs))
            y += 20
    # Loft edge: walkable floor around the stair top.
    L.append("--- loft floor x 300..620 at y -700..-150 (z of first hit from 1000 down to 400)")
    for y in range(-700, -140, 40):
        row = ""
        for x in range(300, 640, 20):
            r = hit((x, y, 1000), (x, y, 400))
            row += "." if r is None else ("%d" % min(9, max(0, int((r[0].z - 400) / 50))))
        L.append("  y=%5d %s" % (y, row))
    with open(OUT, "w", encoding="utf-8") as f:
        f.write("\n".join(L))


def tick(dt):
    try:
        now = time.time()
        if state["phase"] == "wait" and now - state["t"] > 25:
            probes()
            os.makedirs(SHOT_DIR, exist_ok=True)
            state.update(phase="shots", t=now - 100)
        elif state["phase"] == "shots" and now - state["t"] > 4:
            task = state["task"]
            if task is not None and not task.is_task_done() and now - state["t"] < 20:
                return
            i = state["shot"]
            if i >= len(SHOTS):
                state["phase"] = "done"
                for c in state["cams"]:
                    eas.destroy_actor(c)
                unreal.unregister_slate_post_tick_callback(state["handle"])
                unreal.SystemLibrary.quit_editor()
                return
            name, loc, target = SHOTS[i]
            start = unreal.Vector(*loc)
            rot = unreal.MathLibrary.find_look_at_rotation(start, unreal.Vector(*target))
            cam = eas.spawn_actor_from_class(unreal.CameraActor, start, rot)
            cam.camera_component.set_editor_property("field_of_view", 80.0)
            state["cams"].append(cam)
            state.update(shot=i + 1, t=now)
            state["task"] = unreal.AutomationLibrary.take_high_res_screenshot(
                1280, 720, os.path.join(SHOT_DIR, name + ".png").replace("\\", "/"), cam)
    except Exception as ex:
        unreal.log_error("cabin_shots: %s" % ex)
        unreal.SystemLibrary.quit_editor()


try:
    unreal.get_default_object(unreal.EditorPerformanceSettings).set_editor_property("throttle_cpu_when_not_foreground", False)
except Exception:
    unreal.SystemLibrary.execute_console_command(None, "t.IdleWhenNotForeground 0")
state["handle"] = unreal.register_slate_post_tick_callback(tick)
