"""Import the Fab MetaHuman packages and assemble Elias (traveller) and Aurelia (princess).

Run in the GUI editor (cloud sign-in may pop up once):
  UnrealEditor.exe PCGCabin.uproject -ExecCmds="py C:/Projects/PCGCabin/Tools/Python/build_characters.py"

Steps: import .mhpkg -> open each character in MetaHuman Creator's subsystem ->
request face rig / 2k textures from Epic's cloud if missing -> dress Aurelia ->
assemble with the Optimized pipeline into /Game/Hollowmere/Characters/<Name>.
"""
import os
import time
import unreal

PROJECT = "C:/Projects/PCGCabin"
IMPORT_DIR = PROJECT + "/Imports/MetaHumans"
SOURCE_PATH = "/Game/Hollowmere/Characters/Source"
BUILD_ROOT = "/Game/Hollowmere/Characters"
QUALITY = 1           # 0 Low, 1 Medium, 2 High (Optimized pipeline). Medium keeps VRAM in budget
TEXTURE_RES = 2048    # cloud face texture resolution
CLOUD_TIMEOUT = 20 * 60
LOG_FILE = PROJECT + "/Saved/BuildCharacters.log"
QUIT_WHEN_DONE = True

# package file -> (game name, outfit package or None)
CAST = {
    "mhc_seo.mhpkg": "Aurelia",   # first: needs no cloud work, so she is saved even if Elias fails
    "mason.mhpkg": "Elias",
}
OUTFIT_FOR = {"Aurelia": "oa_minidress01_variant.mhpkg"}
BUILD_NAMES = ("Elias",)   # which characters to (re)assemble; one per editor session (VRAM)

# MetaHuman Creator Core Data wardrobe (Launcher option "MetaHuman Creator Core Data").
_G = "/MetaHumanCharacter/Optional/Grooms/Bindings/"
GROOMS = {
    "Aurelia": [("Hair", _G + "Hair/WI_Hair_S_Updo"),
                ("Eyebrows", _G + "Eyebrows/WI_Eyebrows_M_Natural"),
                ("Eyelashes", _G + "Eyelashes/WI_Eyelashes_L_Curl")],
    "Elias": [("Hair", _G + "Hair/WI_Hair_S_Casual"),
              ("Beard", _G + "Beards/WI_Beard_S_Full"),
              ("Eyebrows", _G + "Eyebrows/WI_Eyebrows_M_Full"),
              ("Eyelashes", _G + "Eyelashes/WI_Eyelashes_S_Fine"),
              ("Outfits", "/MetaHumanCharacter/Optional/Clothing/WI_DefaultGarment")],
}

MH = unreal.MetaHumanToolsLibrary
state = {"phase": "import", "t": time.time(), "chars": {}, "items": {}, "busy": False, "handle": None}


def log(msg):
    unreal.log("[Characters] " + msg)
    with open(LOG_FILE, "a", encoding="utf-8") as f:
        f.write(time.strftime("%H:%M:%S ") + msg + "\n")


def assets_under(path, cls_name):
    reg = unreal.AssetRegistryHelpers.get_asset_registry()
    found = []
    for data in reg.get_assets_by_path(path, recursive=True):
        if str(data.asset_class_path.asset_name) == cls_name:
            found.append(data.get_asset())
    return found


def import_packages():
    tasks = []
    for fname in sorted(os.listdir(IMPORT_DIR)):
        if not fname.endswith(".mhpkg"):
            continue
        stem = fname[:-6]
        dest = SOURCE_PATH + "/" + stem
        if unreal.EditorAssetLibrary.does_directory_exist(dest) and unreal.EditorAssetLibrary.list_assets(dest):
            log("Already imported " + fname)
            state["items"][fname] = dest
            continue
        task = unreal.AssetImportTask()
        task.filename = IMPORT_DIR + "/" + fname
        task.destination_path = dest
        task.automated = True
        task.save = True
        task.replace_existing = True
        tasks.append(task)
        state["items"][fname] = dest
    if tasks:
        unreal.AssetToolsHelpers.get_asset_tools().import_asset_tasks(tasks)
        for t in tasks:
            log("Imported %s -> %s" % (os.path.basename(t.filename), list(t.imported_object_paths)))


def find_character(dest):
    chars = assets_under(dest, "MetaHumanCharacter")
    if not chars:
        # some packages unpack outside the destination: search the whole game folder by name
        chars = assets_under("/Game", "MetaHumanCharacter")
        stem = dest.rsplit("/", 1)[-1].replace("mhc_", "").lower()
        chars = [c for c in chars if stem in c.get_name().lower()]
    return chars[0] if chars else None


def find_wardrobe(dest):
    items = assets_under(dest, "MetaHumanWardrobeItem")
    if not items:
        items = [i for i in assets_under("/Game", "MetaHumanWardrobeItem") if "dress" in i.get_name().lower()]
    return items[0] if items else None


def prepare():
    for fname, name in CAST.items():
        char = find_character(state["items"].get(fname, SOURCE_PATH))
        if not char:
            log("ERROR: no MetaHuman Character found for " + fname)
            continue
        state["chars"][name] = char
        MH.begin_edit(char)
        log("Opened " + MH.describe_character(char))


def request_textures():
    for name, char in state["chars"].items():
        d = MH.describe_character(char)
        if "highResTextures=0" in d or "missingFaceTextures=0" not in d or "missingBodyTextures=0" not in d:
            log("Requesting %d textures for %s from Epic's cloud" % (TEXTURE_RES, name))
            MH.request_textures(char, TEXTURE_RES)


def any_busy():
    return any(MH.is_busy(c) for c in state["chars"].values())


def dress_and_build():
    for name, char in state["chars"].items():
        if name not in BUILD_NAMES:
            log("Skipping %s (not in BUILD_NAMES)" % name)
            continue
        outfit_pkg = OUTFIT_FOR.get(name)
        if outfit_pkg:
            item = find_wardrobe(state["items"].get(outfit_pkg, SOURCE_PATH))
            if item:
                ok = MH.wear_item(char, item)
                log("%s wears %s: %s" % (name, item.get_name(), ok))
            else:
                log("WARNING: outfit not found for " + name)
        for slot, path in GROOMS.get(name, []):
            item = unreal.load_asset(path)
            if not item:
                log("WARNING: %s not found" % path)
                continue
            if slot == "Outfits" and outfit_pkg:
                continue  # keep the package outfit
            ok = MH.wear_item(char, item, slot)
            log("%s %s: %s -> %s" % (name, slot, item.get_name(), ok))
        reason = MH.can_build(char)
        if reason:
            log("ERROR: cannot assemble %s: %s" % (name, reason))
            continue
        ok = MH.build(char, BUILD_ROOT, name, QUALITY)
        log("Assembled %s: %s" % (name, ok))
        MH.end_edit(char)
        unreal.EditorLoadingAndSavingUtils.save_dirty_packages(True, True)
    unreal.EditorLoadingAndSavingUtils.save_dirty_packages(True, True)
    log("Saved. Blueprints: %s" % [a for a in unreal.EditorAssetLibrary.list_assets(BUILD_ROOT, True) if "/BP_" in a])


def tick(dt):
    if state["busy"]:
        return
    state["busy"] = True
    try:
        now = time.time()
        phase = state["phase"]
        if phase == "import" and now - state["t"] > 10:
            import_packages()
            state["phase"], state["t"] = "prepare", now
        elif phase == "prepare" and now - state["t"] > 5:
            prepare()
            needs_cloud = any(any(k not in MH.describe_character(c) for k in ("highResTextures=1", "faceRig=1", "missingFaceTextures=0", "missingBodyTextures=0"))
                              for c in state["chars"].values())
            if needs_cloud:
                log("Signing in to Epic for MetaHuman cloud services (a sign-in window may open)")
                MH.sign_in_to_epic()
                state["phase"], state["t"] = "signin", now
            else:
                state["phase"], state["t"] = "rig", now
        elif phase == "signin":
            s = MH.sign_in_state()
            if s == 1:
                log("Signed in to Epic")
                for name, char in state["chars"].items():
                    if "faceRig=0" in MH.describe_character(char):
                        MH.request_face_rig(char)
                state["phase"], state["t"] = "rig", now
            elif s == -1 or now - state["t"] > 15 * 60:
                log("ERROR: Epic sign-in failed or timed out; characters needing cloud textures will be skipped")
                state["phase"], state["t"] = "build", now
        elif phase == "rig" and now - state["t"] > 5:
            if not any_busy():
                request_textures()
                state["phase"], state["t"] = "textures", now
            elif now - state["t"] > CLOUD_TIMEOUT:
                log("ERROR: face rig request timed out")
                state["phase"] = "finish"
        elif phase == "textures" and now - state["t"] > 5:
            if not any_busy():
                for c in state["chars"].values():
                    log("Ready? " + MH.describe_character(c))
                    MH.end_edit(c)  # save downloaded textures before assembling
                state["phase"] = "build"
            elif now - state["t"] > CLOUD_TIMEOUT:
                log("ERROR: texture request timed out")
                state["phase"] = "finish"
        elif phase == "build":
            dress_and_build()
            state["phase"] = "finish"
        elif phase == "finish":
            unreal.unregister_slate_post_tick_callback(state["handle"])
            log("Done")
            if QUIT_WHEN_DONE:
                unreal.SystemLibrary.quit_editor()
    except Exception as ex:
        log("ERROR: %s" % ex)
        state["phase"] = "finish"
    finally:
        state["busy"] = False


open(LOG_FILE, "w").close()
log("Starting character build")
state["handle"] = unreal.register_slate_post_tick_callback(tick)
