# The Sleeping Isle — *A Tale of Hollowmere*

An offline, single-player story and exploration game made in **Unreal Engine 5.6** (C++ and Python editor scripting).

Elias, a traveller, rows his boat to the misty island of Hollowmere. He explores it region by region, solving the island's puzzles, and finds a silver casket holding the royal map to a hidden cabin. Inside, Princess Aurelia lies under a sleeping curse. A kiss wakes her, and the two of them are free to roam the island together: on foot, by boat or on a motorbike.

![Prologue: rowing to the island](Docs/Images/01_prologue_boat.png)

| | |
|---|---|
| ![Town street](Docs/Images/02_town_street.png) | ![Motorbike](Docs/Images/03_motorbike.png) |
| ![Map](Docs/Images/04_map.png) | ![The cabin](Docs/Images/05_cabin.png) |

> **This repository is a reference and overview of the project.** It holds the game's own source code, config, tools and story data. The 3D art (Fab, Quixel Megascans, MetaHuman and Starter Content packs) is licensed for use in games, not for redistribution, so it isn't included. See [Assets not included](#assets-not-included).

---

## Features

- **An island built from code,** about 1.4 km across. Python editor scripts generate the landscape, coastline and regions, then reshape them from a hand-marked map: marked areas sink into the sea, and forests grow in the areas marked for them.
- **Ten story chapters:** Prologue – Adrift · Footprints in the Sand · Light in the Dark · The Whispering Woods · Moonpetals · Against the Tide · The Cartographer's Map · The Thorned Ward · True Love's Kiss · Epilogue – A New Dawn.
- **Data-driven story.** Missions, dialogue, journal notes, regions and credits all live in one file, [`Content/Story/Story.json`](Content/Story/Story.json).
- **Regions that unlock as you progress,** with fog of war on the map, region gates, checkpoints and save/load.
- **Ways to travel:**
  - a rowing boat with docking at three piers
  - a motorbike Aurelia can ride pillion on, which you can call to you (**B**) and which shows on the map and compass
- **A road network** from the pier to every mission area. Roads are routed with A* over the terrain and drawn as spline meshes, and the map shows them.
- **The Sicka Dynasty,** a whole temple town set into the island on flattened ground and labelled on the map. Two of the landmark clues are hidden inside it.
- **Natural forests** planted as foliage, with ragged noise-driven edges, clearings and lone trees past the edge, kept off roads and mission spots.
- **Tuned for 4 GB graphics cards:** textures are capped at 2048 px, the streaming pool is limited to the card's memory, and small props are culled by distance.
- **MetaHuman characters** driven by mannequin animation through leader-pose, plus a scripted kiss cutscene.
- **A full HUD drawn on the Canvas:** objective tracker, compass with markers, world map, journal, subtitles, toasts, main and pause menus, and credits.
- **Keyboard/mouse and gamepad** support.

## Controls

| Key | Action |
|---|---|
| W A S D | Move / row / steer |
| Mouse | Look |
| Shift | Sprint (full throttle on the motorbike) |
| Space | Jump |
| E | Interact / talk / board / get off |
| M | Map |
| B | Call the motorbike |
| J or Tab | Journal |
| H | Hint |
| Esc or P | Pause menu |

## Project layout

```
PCGCabin.uproject           UE 5.6 project (C++)
Source/PCGCabin/            Game module
  IslandStorySubsystem      Story state machine: missions, regions, saves, dialogue, dev test tours
  IslandPlayerController    Enhanced Input set up in code, menus
  IslandHUD                 Every piece of UI, drawn on the Canvas
  TravellerCharacter        Elias: walking, boarding the boat and bike, cutscenes
  PrincessCharacter         Aurelia: sleeping on the bed, waking, following, kiss staging
  TravellerBoat / BoatDock  Rowing boat and piers
  TravellerBike             Motorbike: swept ground-following movement, pillion seat, calling it to you
  IslandRoad                Spline-mesh roads
  QuestTarget, RegionGate, RegionVolume, StoryNPC, CabinDoor, IslandMapCapture, IslandAtmosphere, IslandWater
Source/PCGCabinEditor/      Editor-only helpers called from Python: landscape generation, mesh merging, MetaHuman setup
Tools/Python/               Headless build pipeline (see below)
Tools/PlayTest.ps1          Runs the game at any story step and takes screenshots
Tools/Installer/            Inno Setup script for the Windows installer
Config/                     Engine, game and input settings
Content/Story/Story.json    The whole story
Docs/                       Design notes, setup guide, asset list
```

## Build pipeline

The level is assembled by scripts run headless with
`UnrealEditor-Cmd.exe PCGCabin.uproject -run=pythonscript -script=Tools/Python/<script>.py -unattended -nullrhi`:

| Script | What it does |
|---|---|
| `build_island.py` | Generates the island landscape, ocean, regions, piers and story actors |
| `finalize_island.py`, `fix_cabin.py` | Places the cabin, bed and characters |
| `build_characters.py`, `make_kiss_anim.py` | Assembles the MetaHumans and the kiss animation |
| `dress_island.py` | Ruins, rock outcrops, the pier-side village props and the motorbike |
| `lay_roads.py` | Routes roads with A* (slope, water and obstacle costs) and clears trees off them |
| `merge_prefabs.py` | Merges each modular building prefab into a single Nanite mesh |
| `build_town.py` | (old) lined the roads with merged buildings; superseded by the Sicka Dynasty town |
| `reshape_island.py` | Reads the marked map (a 10 m label grid), sinks the marked areas with a natural shoreline, flattens ground for the town, moves mission spots out of removed land and frames the map tighter |
| `place_sicka_town.py` | Copies SICKA DYNASTY's demo level (buildings, props, lights, effects, foliage; not its sky) into the island |
| `plant_forests.py` | Plants the natural forests in the marked areas |
| `optimise_textures.py` | Caps large textures at 2048 px for 4 GB cards |

Run order for the current island: `reshape_island.py`, `place_sicka_town.py`, `lay_roads.py`, `plant_forests.py`, `optimise_textures.py`.

Packaging: `RunUAT BuildCookRun -platform=Win64 -clientconfig=Shipping -cook -stage -pak -iostore -archive`, then `Tools/Installer/SleepingIsle.iss` with Inno Setup 6.

## Assets not included

To open the project with its levels and art, add these to `Content/` yourself (all free on Fab/Quixel for UE users):

- **European Hornbeam** (forest trees)
- **Quixel Megascans** surfaces and rocks
- **SICKA DYNASTY** by SICKA (the temple town; its `MAP_Demo` level is copied into the island)
- **MetaHumans** made in MetaHuman Creator (Elias, Aurelia)
- **Unreal Starter Content** and the **Third Person** template
- A small cabin model and assorted free props (see [`Docs/ASSET_SHOPPING_LIST.md`](Docs/ASSET_SHOPPING_LIST.md))

The `.uasset`/`.umap` files (the island map, materials and characters) aren't published, so this repo builds the C++ modules and documents the pipeline, but it isn't a ready-to-play project on its own.

## Requirements

- Unreal Engine 5.6 and Visual Studio 2022 (Desktop development with C++, game development with C++)
- Windows 10/11 64-bit, a DirectX 12 GPU with 6 GB+ VRAM, 16 GB RAM

---

Made with Unreal Engine. Unreal® is a trademark of Epic Games, Inc. This project is not affiliated with or endorsed by Epic Games.
