"""
Caps every game texture larger than 2048 px at 2048 (MaxTextureSize; the source art is untouched) so the game fits
a 4 GB graphics card and the package shrinks. UI textures are left alone. Log: Saved/Textures.log
"""
import unreal, os

CAP = 2048
AR = unreal.AssetRegistryHelpers.get_asset_registry()
EAL = unreal.EditorAssetLibrary
lines = []
done = skipped = 0
saved_px = 0
for path in ("/Game/EuropeanHornbeam", "/Game/SICKA_DYNASTY", "/Game/Megascans", "/Game/Hollowmere", "/Game/StarterContent", "/Game/Characters", "/Game/MetaHumans", "/Game/Fab"):
    if not EAL.does_directory_exist(path):
        continue
    for ad in AR.get_assets_by_path(path, recursive=True):
        if str(ad.asset_class_path.asset_name) != "Texture2D":
            continue
        dim = str(ad.get_tag_value("Dimensions") or "")
        try:
            w, h = [int(v) for v in dim.split("x")[:2]]
        except Exception:
            continue
        if max(w, h) <= CAP:
            continue
        tex = unreal.load_asset(str(ad.package_name))
        if not tex or tex.get_editor_property("lod_group") == unreal.TextureGroup.TEXTUREGROUP_UI:
            skipped += 1
            continue
        cur = tex.get_editor_property("max_texture_size")
        if cur and cur <= CAP:
            continue
        tex.set_editor_property("max_texture_size", CAP)
        EAL.save_loaded_asset(tex, False)
        saved_px += w * h - (CAP * CAP if w == h else CAP * CAP // 2)
        done += 1
        lines.append("%s %s" % (ad.package_name, dim))
lines.append("capped %d textures at %d (skipped %d UI); about %.0f Mpx less" % (done, CAP, skipped, saved_px / 1e6))
open(os.path.join(unreal.Paths.project_saved_dir(), "Textures.log"), "w").write("\n".join(lines))
