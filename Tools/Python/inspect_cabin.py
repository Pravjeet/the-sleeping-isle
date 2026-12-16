"""List cabin pieces around the princess (mesh, bounds, collision) to Saved/CabinDump.txt."""
import os
import unreal

MAP = "/Game/Maps/Island_Main"
RADIUS = 2500.0
out = os.path.join(unreal.Paths.project_saved_dir(), "CabinDump.txt")
les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
les.load_level(MAP)
actors = unreal.get_editor_subsystem(unreal.EditorActorSubsystem).get_all_level_actors()

centre = None
for a in actors:
    if a.get_class().get_name() == "PrincessCharacter":
        centre = a.get_actor_location()
lines = ["princess at %s" % centre]
for a in actors:
    loc = a.get_actor_location()
    if centre is None or (loc - centre).length() > RADIUS:
        continue
    cls = a.get_class().get_name()
    if cls.startswith("PCG") or cls in ("InstancedFoliageActor",):
        continue
    origin, ext = a.get_actor_bounds(False)
    lines.append("%-26s %-34s loc=(%.0f,%.0f,%.0f) rot=%s ext=(%.0f,%.0f,%.0f)" % (
        cls, a.get_actor_label(), loc.x, loc.y, loc.z, a.get_actor_rotation(), ext.x, ext.y, ext.z))
    for c in a.get_components_by_class(unreal.StaticMeshComponent):
        mesh = c.static_mesh
        if not mesh:
            continue
        body = mesh.get_editor_property("body_setup")
        ctype = body.get_editor_property("collision_trace_flag") if body else None
        nprims = 0
        if body:
            agg = body.get_editor_property("agg_geom")
            g = lambda n: len(agg.get_editor_property(n) or [])
            nprims = g("box_elems") + g("convex_elems") + g("sphere_elems") + g("sphyl_elems")
        lines.append("      %s  profile=%s trace=%s simplePrims=%d" % (
            mesh.get_path_name(), c.get_collision_profile_name(), ctype, nprims))
with open(out, "w", encoding="utf-8") as f:
    f.write("\n".join(lines))
unreal.log("CabinDump written: " + out)
