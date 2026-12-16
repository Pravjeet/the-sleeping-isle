"""Lists the nodes of the forest PCG graph and their key settings."""
import os
import unreal

g = unreal.load_asset("/Game/PCG/NewPCG_Forest.NewPCG_Forest")
out = []
for n in g.get_editor_property("nodes"):
    s = n.get_settings()
    line = "%s | %s" % (n.get_name(), s.get_class().get_name() if s else None)
    if s:
        for prop in ("points_per_squared_meter", "point_extents", "looseness", "mesh_selector_parameters", "seed", "min_height", "max_height", "density_function", "use_absolute_offset", "offset_min", "offset_max", "scale_min", "scale_max", "minimum_value", "maximum_value", "lower_bound", "upper_bound", "target_attribute", "spatial_noise_mode", "exclude"):
            try:
                line += " %s=%s" % (prop, s.get_editor_property(prop))
            except Exception:
                pass
    out.append(line)
with open(os.path.join(unreal.Paths.project_saved_dir(), "PCGGraph.txt"), "w", encoding="utf-8") as f:
    f.write("\n".join(out))
