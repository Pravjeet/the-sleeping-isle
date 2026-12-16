# The Sleeping Isle: Setup, Build & Packaging Guide

Project: `C:\Projects\PCGCabin\PCGCabin.uproject` (Unreal Engine **5.6**)
Backup of your original 5.4 project: `C:\Projects\PCGCabin_Backup_UE54`
Game map: `/Game/Maps/Island_Main`. Your original `PCGCabin` map is untouched.

## 1. What is where

| Path | What it is |
|---|---|
| `Content/Story/Story.json` | **All story content**: missions, steps, hints, dialogue, notes, credits, region unlock order. Edit it freely; no recompile needed. |
| `Source/PCGCabin/` | C++ game code: story runner, traveller, boat, princess, NPC, HUD and menus, map, atmosphere, save system |
| `Source/PCGCabinEditor/` | Editor-only C++ that generates the island landscape |
| `Tools/Python/build_island.py` | Builds Island_Main: landscape, ocean, regions, piers, boat, every story location, forests |
| `Tools/Python/finalize_island.py` | Runs inside the full editor: generates the PCG forests, takes check screenshots, saves |
| `Tools/BuildIsland.bat` | Runs both scripts in order |
| `Tools/PackageGame.bat` | Builds the final Windows game into `Build/Windows` |
| `Docs/STORY_DESIGN.md` | Story, cast and mission design |
| `Docs/ASSET_SHOPPING_LIST.md` | Fab, MetaHuman and Mixamo assets to add yourself |

Everything the builder makes is tagged **`Hollowmere`** and sits in the `Hollowmere/...` folders of the World Outliner.

## 2. Opening and playing

1. Double-click `PCGCabin.uproject`. The first open on 5.6 compiles shaders, which can take 20–60 minutes once.
2. `Island_Main` opens by default. Press **Play**. For the real main menu flow, use **Play → Standalone Game**.
3. Controls:

| Action | Keyboard / mouse | Gamepad |
|---|---|---|
| Move / row | W A S D | Left stick |
| Look | Mouse | Right stick |
| Jump | Space | A |
| Sprint | Left Shift | L3 |
| Interact, board or leave the boat at a pier | E | X |
| Map | M | View |
| Journal | J or Tab | Y |
| Show hint again | H | D-pad up |
| Pause / back | Esc or P | Menu / B |

Progress auto-saves at every checkpoint. Use **Continue** in the main menu to resume.

## 3. Rebuilding the island

Run `Tools\BuildIsland.bat` after changing `build_island.py` or the landscape generator.

- **Warning:** it deletes and recreates every `Hollowmere`-tagged actor in Island_Main. Hand-placed changes to those actors are lost. Put your own extra actors in the level **without** that tag and they survive.
- The forests use `/Game/Hollowmere/PCG/PCG_IslandForest`, a copy of your original graph `/Game/PCG/NewPCG_Forest`. Your original is left unchanged.
  - In the copy, each volume samples only inside its own box (your original sampled the whole landscape, which on a 2 km island ran out of video memory).
  - Density is lighter: trees 0.08, bushes 0.5 and ground cover 1.5 points per m².
- The graph skips anything inside a volume tagged **`PCGBlock`**. The builder places 72 such boxes around the coast (no trees on beaches or the seabed) plus clearings at every story spot.
- To make your own clearing:
  1. Add a **Blocking Volume**.
  2. Set its collision to *NoCollision*.
  3. Tag it `PCGBlock`.
  4. Select the PCG volume → **Generate**.

## 4. Swapping in real characters (MetaHuman or Fab)

The code always prefers a mesh set in a Blueprint. If none is set, it uses `Config/DefaultGame.ini`.

**Simple swap (one skeletal mesh on the UE5 skeleton):** edit `Config/DefaultGame.ini`:

```ini
[/Script/PCGCabin.TravellerCharacter]
CharacterMesh=/Game/YourFolder/SK_Elias.SK_Elias
AnimClass=/Game/Characters/Mannequins/Animations/ABP_Manny.ABP_Manny_C

[/Script/PCGCabin.PrincessCharacter]
CharacterMesh=/Game/YourFolder/SK_Aurelia.SK_Aurelia
SleepingAnimation=/Game/YourFolder/Anims/Sleeping_Idle.Sleeping_Idle
```

**MetaHuman (several meshes: body, face, hair):**
1. Content Browser → right-click → Blueprint Class → search `TravellerCharacter` → name it `BP_Elias`.
2. In `BP_Elias`, set **Mesh** to the MetaHuman *Body* skeletal mesh and the Anim Class to `ABP_Manny` (or a retargeted one).
3. Add the MetaHuman **Face** (and hair or groom components) as children of Mesh. Copy them from the MetaHuman's own Blueprint and set *Leader Pose Component* to Mesh (the MetaHuman Blueprint's construction script shows how).
4. Set it in `DefaultGame.ini`:
   ```ini
   [/Script/PCGCabin.IslandGameMode]
   TravellerClassOverride=/Game/YourFolder/BP_Elias.BP_Elias_C
   ```
5. Princess: make `BP_Aurelia` from `PrincessCharacter` the same way. In Island_Main, select `Princess_Aurelia` → right-click → **Replace Selected Actors with → BP_Aurelia**. If she does not lie neatly on the bed, adjust **Sleep Mesh Offset / Rotation** in her Details panel.
6. Maren: set `[/Script/PCGCabin.StoryNPC]` in the ini, or use a Blueprint child placed over `NPC_Maren`.

Keep the new character's folder listed under *Project Settings → Packaging → Directories to always cook* if its assets are only referenced from the ini.

## 5. Replacing placeholder props

Every story object is a `QuestTarget` actor (the casket, lanterns, tablets, braziers, pages and so on). Select it and change **Mesh** (and **Lid Mesh** for the casket) in Details. The quest ID, glow and logic stay the same. Turn off the `Hollowmere` tag on anything you hand-edit if you plan to run BuildIsland.bat again. Otherwise, change the mesh path inside `build_island.py`.

## 6. Graphics & performance

- In-game **Settings** menu: quality preset (Low → Cinematic), resolution scale, window mode, VSync, frame limit and **Auto-detect**.
- Rendering defaults: Lumen GI and reflections (software ray tracing), Nanite, virtual textures and TSR.
- **Heaviest content:** the European Hornbeam tree pack (8.8 GB on disk), used by the forests. If the game stutters on 16 GB RAM:
  - lower `SAMPLER_DENSITY` in `build_island.py` (ground cover is 1.5 points/m²) and run BuildIsland.bat again;
  - or set a cull distance on the grass/bush Static Mesh Spawner nodes;
  - or shrink the `PCG_*` volumes in `build_island.py` → `build_forests()`.
- Delete unused Starter Content and the Hornbeam variants you do not use before packaging. That shrinks the build a lot.

## 7. Packaging the final game

Run `Tools\PackageGame.bat`. It does a **Shipping** build with compressed IoStore paks, into `Build\Windows\`. The first cook compiles every shader and can take 1–3 hours.
In the editor, you can do the same with **Platforms → Windows → Package Project**.
