"""Reports each PCG volume's bounds, and the spread and underwater share of its generated instances."""
import os
import unreal

les = unreal.get_editor_subsystem(unreal.LevelEditorSubsystem)
eas = unreal.get_editor_subsystem(unreal.EditorActorSubsystem)
les.load_level("/Game/Maps/Island_Main")
out = []
for a in eas.get_all_level_actors():
    cls = a.get_class().get_name()
    if cls == "PCGVolume":
        o, e = a.get_actor_bounds(False)
        out.append("%s bounds origin=(%.0f,%.0f,%.0f) extent=(%.0f,%.0f,%.0f) scale=%s" % (a.get_actor_label(), o.x, o.y, o.z, e.x, e.y, e.z, a.get_actor_scale3d()))
        total = 0
        under = 0
        mn = [1e12, 1e12]
        mx = [-1e12, -1e12]
        for c in a.get_components_by_class(unreal.InstancedStaticMeshComponent):
            n = c.get_instance_count()
            total += n
            for i in range(0, n, max(1, n // 200)):
                t = c.get_instance_transform(i, True)
                p = t.translation
                mn = [min(mn[0], p.x), min(mn[1], p.y)]
                mx = [max(mx[0], p.x), max(mx[1], p.y)]
                if p.z < -520:
                    under += 1
        out.append("   instances=%d sampledX=[%.0f,%.0f] Y=[%.0f,%.0f] underwater_samples=%d" % (total, mn[0], mx[0], mn[1], mx[1], under))
blocks = [a for a in eas.get_all_level_actors() if a.actor_has_tag("PCGBlock")]
out.append("PCGBlock actors: %d" % len(blocks))
for b in blocks[:2]:
    o, e = b.get_actor_bounds(False)
    out.append("  %s %s origin=(%.0f,%.0f,%.0f) extent=(%.0f,%.0f,%.0f)" % (b.get_actor_label(), b.get_class().get_name(), o.x, o.y, o.z, e.x, e.y, e.z))
with open(os.path.join(unreal.Paths.project_saved_dir(), "CheckPCG.txt"), "w", encoding="utf-8") as f:
    f.write("\n".join(out))
