import unreal, os
out = []
EAL = unreal.EditorAssetLibrary
def dump_dir(path, filt=None, limit=400):
    out.append(f"--- {path}")
    for p in EAL.list_assets(path, recursive=True, include_folder=False)[:limit]:
        if filt and not any(f in p for f in filt):
            continue
        d = EAL.find_asset_data(p)
        out.append(f"{d.asset_class_path.asset_name!s:28s} {p}")
dump_dir("/Game/Characters")
dump_dir("/Game/ThirdPerson")
dump_dir("/Game/Materials")
dump_dir("/Game/PCG")
dump_dir("/Game/Fab")
dump_dir("/Game/EuropeanHornbeam", filt=["SM_", "/Maps/", "PCG", "MI_"], limit=2000)
dump_dir("/Game/StarterContent/Materials")
dump_dir("/Game/StarterContent/Props", filt=["SM_"])
dump_dir("/Game/StarterContent/Particles")
dump_dir("/Game/StarterContent/Audio")
dump_dir("/Game/Megascans/3D_Assets")
# landscape material info
m = unreal.load_asset("/Game/Materials/MM_Landscape")
if m:
    out.append("MM_Landscape textures: " + ", ".join(t.get_path_name() for t in unreal.MaterialEditingLibrary.get_used_textures(m)))
    out.append("MM_Landscape num expr: %d" % unreal.MaterialEditingLibrary.get_num_material_expressions(m))
# PCG graph
g = unreal.load_asset("/Game/PCG/NewPCG_Forest")
if g:
    out.append("PCG graph nodes:")
    for n in g.get_editor_property("nodes"):
        s = n.get_editor_property("settings_interface")
        out.append(f"  node {n.get_name()} settings={s.get_class().get_name() if s else None}")
        try:
            settings = s
            if settings and settings.get_class().get_name() == "PCGStaticMeshSpawnerSettings":
                sel = settings.get_editor_property("mesh_selector_parameters")
                for e in sel.get_editor_property("mesh_entries"):
                    out.append("     mesh " + str(e.get_editor_property("descriptor").get_editor_property("static_mesh")))
        except Exception as ex:
            out.append("     (err %s)" % ex)
with open(os.path.join(unreal.Paths.project_saved_dir(), "AssetDump.txt"), "w", encoding="utf-8") as f:
    f.write("\n".join(out))
