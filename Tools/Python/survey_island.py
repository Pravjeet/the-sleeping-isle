"""Headless survey of Island_Main: where the story actors, docks and trees are, and where the land is empty.
    UnrealEditor-Cmd.exe PCGCabin.uproject -run=pythonscript -script=<this file>
Writes Saved/IslandSurvey.txt (an ASCII map, 25 m cells) and Saved/IslandSurvey.json (cells + actors)."""
import json
import math
import os
import unreal

SEA = -500.0
CELL = 2500.0      # 25 m
HALF = 32          # cells each way from the centre (800 m)
IEL = unreal.IslandEditorLibrary
OUT_TXT = os.path.join(unreal.Paths.project_saved_dir(), "IslandSurvey.txt")
OUT_JSON = os.path.join(unreal.Paths.project_saved_dir(), "IslandSurvey.json")

unreal.get_editor_subsystem(unreal.LevelEditorSubsystem).load_level("/Game/Maps/Island_Main")
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
actors = eas.get_all_level_actors()
land = [a for a in actors if a.get_class().get_name() == "Landscape"]
land = land[0] if land else None


def height(x, y):
    return IEL.sample_landscape_height(land, x, y, IEL.get_procedural_height(x, y, SEA)) if land else IEL.get_procedural_height(x, y, SEA)


def cell_of(x, y):
    return int(math.floor(x / CELL)) + HALF, int(math.floor(y / CELL)) + HALF


N = HALF * 2
trees = [[0] * N for _ in range(N)]
marks = {}
listing = []
total_instances = 0
for a in actors:
    cls = a.get_class().get_name()
    label = a.get_actor_label()
    loc = a.get_actor_location()
    for comp in a.get_components_by_class(unreal.InstancedStaticMeshComponent):
        n = comp.get_instance_count()
        total_instances += n
        mesh = comp.static_mesh.get_name() if comp.static_mesh else "?"
        big = comp.static_mesh and comp.static_mesh.get_bounds().box_extent.z > 300
        step = 1 if n < 20000 else n // 20000
        for i in range(0, n, step):
            t = comp.get_instance_transform(i, True)
            cx, cy = cell_of(t.translation.x, t.translation.y)
            if 0 <= cx < N and 0 <= cy < N and big:
                trees[cx][cy] += step
    if cls in ("QuestTarget", "StoryNPC", "BoatDock", "TravellerBoat", "PrincessCharacter", "RegionGate", "ThornGate",
               "PlayerStart", "IslandLighthouse", "CabinDoor", "Lighthouse") or "Gate" in cls or label.startswith("Reach_"):
        listing.append({"label": label, "class": cls, "x": round(loc.x), "y": round(loc.y), "z": round(loc.z)})
        cx, cy = cell_of(loc.x, loc.y)
        if 0 <= cx < N and 0 <= cy < N:
            marks[(cx, cy)] = "D" if cls == "BoatDock" else ("B" if cls == "TravellerBoat" else ("P" if cls == "PrincessCharacter" else "Q"))
        if cls == "BoatDock":
            for name in ("disembark_point", "mooring_point"):
                c = a.get_editor_property(name)
                w = c.get_world_location()
                listing.append({"label": label + "." + name, "class": "Point", "x": round(w.x), "y": round(w.y), "z": round(w.z),
                                "yaw": round(c.get_world_rotation().yaw)})
    if cls == "RegionVolume":
        b = a.get_editor_property("bounds")
        e = b.get_editor_property("box_extent")
        listing.append({"label": label, "class": cls, "x": round(loc.x), "y": round(loc.y), "ex": round(e.x), "ey": round(e.y)})

cells = []
rows = []
for cy in range(N - 1, -1, -1):          # +Y (east) at the top
    row = ""
    for cx in range(N):                  # +X (north) to the right
        x = (cx - HALF + 0.5) * CELL
        y = (cy - HALF + 0.5) * CELL
        z = height(x, y)
        zs = [height(x + dx, y + dy) for dx, dy in ((600, 0), (-600, 0), (0, 600), (0, -600))]
        slope = math.degrees(math.atan2(max(zs) - min(zs), 1200.0))
        t = trees[cx][cy]
        if (cx, cy) in marks:
            c = marks[(cx, cy)]
        elif z < SEA - 50:
            c = "~"
        elif z < SEA + 150:
            c = ","              # beach / shallows
        elif slope > 30:
            c = "^"
        elif t >= 25:
            c = "T"
        elif t >= 6:
            c = "t"
        else:
            c = "."
        row += c
        cells.append({"cx": cx, "cy": cy, "x": round(x), "y": round(y), "z": round(z), "slope": round(slope, 1), "trees": t, "c": c})
    rows.append("%4d " % round((cy - HALF + 0.5) * CELL / 100) + row)

with open(OUT_TXT, "w", encoding="utf-8") as f:
    f.write("Island survey: 25 m cells, rows = y (m, east up), cols = x from %d m (north right)\n" % (-HALF * CELL / 100))
    f.write("~ sea  , beach  ^ steep  T forest  t sparse trees  . open land  D dock B boat P princess Q story actor\n")
    f.write("ISM instances total: %d\n\n" % total_instances)
    f.write("\n".join(rows))
    f.write("\n\n")
    for l in listing:
        f.write("%s\n" % l)
with open(OUT_JSON, "w", encoding="utf-8") as f:
    json.dump({"cells": cells, "actors": listing}, f)
unreal.log("Survey written")
