import os
import unreal

g = unreal.load_asset("/Game/PCG/NewPCG_Forest.NewPCG_Forest")
out = []
for n in g.get_editor_property("nodes"):
    s = n.get_settings()
    cname = s.get_class().get_name() if s else ""
    if cname in ("PCGDataFromActorSettings", "PCGUserParameterGetSettings", "PCGMatchAndSetAttributesSettings", "PCGFilterByTypeSettings", "PCGGetLandscapeSettings"):
        out.append("== %s %s" % (n.get_name(), cname))
        for p in ("actor_selector", "mode", "component_selector", "parameter_name", "match_attributes", "input_source", "set_attributes", "match_source", "target_type", "b_use_input_match_attribute", "input_match_attribute", "match_attribute", "b_keep_unmatched", "b_merge_single_point_data", "b_sanitize_input_data"):
            try:
                v = s.get_editor_property(p)
                if p == "actor_selector":
                    v = "filter=%s tag=%s class=%s selectmode=%s" % (v.get_editor_property("actor_filter"), v.get_editor_property("actor_selection_tag"), v.get_editor_property("actor_selection_class"), v.get_editor_property("actor_selection"))
                out.append("   %s = %s" % (p, v))
            except Exception as ex:
                pass
props = g.get_editor_property("user_parameters") if hasattr(g, "get_editor_property") else None
out.append("user_parameters: %s" % props)
with open(os.path.join(unreal.Paths.project_saved_dir(), "PCGGraph2.txt"), "w", encoding="utf-8") as f:
    f.write("\n".join(out))
