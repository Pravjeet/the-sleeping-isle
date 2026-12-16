# Asset Shopping List (things you add yourself)

The game is **fully playable now** with placeholder art. Story, missions, menus, map, boat, water, landscape and forests all work.
The characters use the UE5 mannequins (Manny = Elias, Quinn = Aurelia). The lighthouse, boat, piers and props are built from basic shapes.

Downloading from Fab and Epic needs **your** Epic account login and acceptance of each licence, so that part is yours to do. The game was built so every swap is a drop-in, with no code changes. Each row below says where the new asset plugs in.

Your internet is slow, so this list is in priority order. Stop wherever you like: each item improves the game on its own.

**Size budget:** roughly 10 GB of project content, which packages down to about 6–8 GB. The existing European Hornbeam forest pack is already 8.8 GB on disk (see the optimisation section in SETUP_GUIDE.md).

## 1. Characters (biggest visual upgrade)

| Need | Recommended source | Size | Plugs into |
|---|---|---|---|
| **Elias** (rugged traveller: beard, loose shirt, boots) | **MetaHuman Creator**, built into UE 5.6 (Window → MetaHuman Creator). Free with UE. | 1–2 GB each at cinematic quality; use the "Medium/Optimized" LODs for the game | `TravellerClassOverride`, see SETUP_GUIDE §4 |
| **Aurelia** (princess: long hair, gown) | MetaHuman Creator, same as above. Pick a long-hair groom and a dress outfit from the 5.6 outfit library. | 1–2 GB | Replace `Princess_Aurelia` in the level, see SETUP_GUIDE §4 |
| **Maren** (old hermit woman) | MetaHuman Creator (age the face), or keep the mannequin | 0.5–1 GB | `[/Script/PCGCabin.StoryNPC]` in DefaultGame.ini |
| Alternative stylised characters | Fab, filter **Free** + "Character" + "UE5 skeleton compatible" (Epic's free Paragon heroes, for example) | 0.3–1 GB each | Same as above (mesh + anim BP in DefaultGame.ini) |

## 2. Animations (free)

| Need | Source | Notes |
|---|---|---|
| Sleeping on a bed (lying idle) | **Mixamo** (free with an Adobe account): search "Sleeping Idle" or "Laying Idle" | Retarget to the UE5 mannequin with the IK Retargeter (RTG_Mixamo → RTG_UE5Manny), then set `SleepingAnimation=` in DefaultGame.ini |
| Kiss / wake-up | Mixamo "Standing Up", "Waking" | Optional. The wake moment is currently a fade plus a banner |
| Rowing | Mixamo "Rowing" or "Sitting Idle" | Optional |
| Idle talking, old-woman walk | Mixamo "Talking", "Old Woman Walk" | Optional (Maren) |

## 3. Environment (Fab; Megascans are now sold on Fab, and a monthly free selection rotates)

| Need | Search on Fab | Replaces |
|---|---|---|
| Wooden rowing boat | "rowboat", "wooden boat" | `TravellerBoat` → Visual mesh (Blueprint child, or set the Hull mesh) |
| Lighthouse | "lighthouse" | `Hollowmere/Lighthouse` shape actors |
| Wooden pier / dock planks | "pier", "dock", "jetty" | `Hollowmere/Docks` plank meshes |
| Shipwreck | "shipwreck", "wrecked ship" | `Wreck_GullsMercy` mesh |
| Coastal rocks and cliffs | Megascans "coastal cliff", "beach rock" | Grotto rocks, coastline dressing |
| Sand, cliff and grass surfaces | Megascans surfaces | Plug into `/Game/Hollowmere/Materials/M_HollowmereTerrain` |
| Thorns / brambles | "thorn", "bramble", "dead vines" | `Gate_HollowGlade_Thorns` barrier meshes |
| Ornate chest / casket | "treasure chest", "jewelry box" | `Silver_Casket` mesh + lid |
| Lanterns, oil cans, braziers | "medieval props pack" | Matching QuestTarget meshes |
| Stone tablets and carved stones | "ancient stone tablet", "runestone" | `Tablet_*`, `Stone_CarvedEye` |

## 4. Audio (free)

| Need | Source |
|---|---|
| Ocean waves, wind, forest birds, crackling fire | Fab free audio packs, or **freesound.org** (CC0 filter) |
| Music: calm exploration, mysterious woods, romantic finale | Fab music packs, or CC0 tracks on freesound / OpenGameArt |

Replace the 4 `AmbientSound` actors in `Hollowmere/Audio`, or drop new ones into the level.

## How to download on a slow connection

1. In the Epic Games Launcher → Fab, use **Add to Project** with PCGCabin (UE 5.6) selected. Only that pack downloads.
2. For MetaHumans in UE 5.6, download at **Medium** quality first (much smaller). You can raise it later.
3. Large downloads resume after an interruption. Leave the launcher running overnight.
