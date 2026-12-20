"""
halve_island.py shrank the terrain by scaling the landscape actor to 50%. The water system does not cope with a
scaled landscape (no sea is drawn over it), so this bakes the current, halved heights back into a normal 100%
landscape: sample the scaled terrain every metre over the middle 1 km, restore the actor's original transform,
write those heights there, and make everything outside a flat sea floor.  Positions on the island do not change.

Run inside the open editor (Tools/ue_remote.py --file). Writes Saved/UnscaleLandscape.log.
"""
import unreal, os

SAVED = unreal.Paths.project_saved_dir()
IEL = unreal.IslandEditorLibrary
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
land = [a for a in eas.get_all_level_actors() if a.get_class().get_name() == "Landscape"][0]
lines = []
s = land.get_actor_scale3d()
if abs(s.x - 100.0) < 0.01:
    raise SystemExit("landscape is already at 100% scale")

o, e = land.get_actor_bounds(False)
X0, X1, Y0, Y1 = o.x - e.x, o.x + e.x, o.y - e.y, o.y + e.y
CELL = 100.0
NX = int((Y1 - Y0) / CELL) + 1      # columns along world Y
NY = int((X1 - X0) / CELL) + 1      # rows along world X
FLOOR = None
target = []
for r in range(NY):
    x = X0 + r * CELL
    for c in range(NX):
        target.append(IEL.sample_landscape_height(land, x, Y0 + c * CELL, -1900.0))
edge = [target[i] for i in range(NX)] + [target[-1 - i] for i in range(NX)]
FLOOR = sum(edge) / len(edge)
lines.append("sampled %d x %d heights over x %d..%d, y %d..%d; sea floor at the edge %.0f cm" % (NY, NX, X0, X1, Y0, Y1, FLOOR))

# original transform (before halve_island.py): 100% scale, corner at -100800, z 0
land.set_actor_scale3d(unreal.Vector(100.0, 100.0, 100.0))
land.set_actor_location(unreal.Vector(-100800.0, -100800.0, 0.0), False, True)

# 1. everything outside the island square: flat sea floor (10 m grid, alpha 0 inside the square)
C = 1000.0
n = int(201600 / C) + 1
oa, ot = [], []
for r in range(n):
    x = -100800.0 + r * C
    for c in range(n):
        y = -100800.0 + c * C
        inside = X0 + C <= x <= X1 - C and Y0 + C <= y <= Y1 - C
        oa.append(0.0 if inside else 1.0)
        ot.append(FLOOR)
v1 = IEL.apply_height_grid(land, -100800.0, -100800.0, C, n, n, ot, oa)
# 2. the island square, metre by metre
v2 = IEL.apply_height_grid(land, X0, Y0, CELL, NX, NY, target, [1.0] * len(target))
lines.append("landscape back at 100%%: %d sea-floor and %d island vertices written" % (v1, v2))
z = [a for a in eas.get_all_level_actors() if a.get_class().get_name() == "WaterZone"]
if z:
    z[0].call_method("ForceUpdateWaterInfoTexture")
open(os.path.join(SAVED, "UnscaleLandscape.log"), "w").write("\n".join(lines))
print("\n".join(lines))
