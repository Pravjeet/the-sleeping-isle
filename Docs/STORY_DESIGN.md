# The Sleeping Isle — Story & Mission Design

All story text, missions, dialogue and notes live in **`Content/Story/Story.json`**.
The C++ story runner reads that file at startup, so you can rewrite any line, hint or mission order without recompiling.

## Premise

**Elias Vane** is a drifter who has spent three days lost at sea in a small rowing boat. A storm wall that never moves throws him onto **Hollowmere**, an island that appears on no chart.

A hundred years ago, the enchantress **Morwen** put **Princess Aurelia of Valdmere** into an enchanted sleep. Aurelia had refused the marriage her mother arranged, so Morwen swore she would never choose anyone at all. She wrapped the island in storms so that no suitor sent by a king could reach her.

The royal cartographer **Silas Crane** hid the way to the princess so Morwen's hunters could never find her. He split the route into clues, locks and a map sealed inside a silver casket. Then he died on the island.

The curse breaks only for "one who comes by his own will, not for crown or coin". Elias came looking for treasure. He leaves with something else.

## Cast

| Character | Role |
|---|---|
| Elias Vane | The traveller (player). Dry, practical and honest. |
| Aurelia | The sleeping princess. Wakes up curious, sharp and warm, and joins Elias after the ending. |
| Maren | Silas's daughter, an old hermit in the Whispering Woods. She trades knowledge for favours. |
| Silas Crane | The dead cartographer. He speaks through his journal, the casket letter and 10 lost pages. |
| Morwen | The enchantress. Never seen; her presence is felt in the storms, the thorns and the colourless "cursed" lighting. |

## Region unlock order

Regions open one at a time. A locked region shows its own refusal message and pushes the player back, and the map stays fogged until a region is discovered.

1. Driftwood Cove + Castaway Beach (south, open from the start)
2. Lighthouse Point (south-east headland), opened by Silas's journal
3. The Whispering Woods (north-east), opened by lighting the lighthouse
4. Smuggler's Grotto (north sea cave, reachable only by boat), opened by Maren's Tide Key
5. Hollowmere Highlands (west), opened by the Royal Map from the casket
6. The Hollow Glade (centre: the cabin inside the thorn ring), opened by the thorn ward
7. Everything, after the curse lifts (free roam)

## Missions

| # | Mission | Steps | Mechanic | Inspired by |
|---|---|---|---|---|
| P | Adrift | Row to the pier, then search the shipwreck | Boat controls tutorial | RDR2 opening: arriving somewhere hostile with nothing |
| 1 | Footprints in the Sand | Follow the tracks (no marker), then search the camp and read the journal | Tracking by observation | RDR2 hunting and tracking |
| 2 | Light in the Dark | Climb to the lighthouse, find 3 oil cans, light the lamp | Scavenging, then a payoff (the beam sweeps the island) | GTA SA "collect, then trigger" setup missions |
| 3 | The Whispering Woods | Find the carved-eye stone, follow 5 blue lanterns in order (decoys are mixed in), reach the hut, meet Maren | Maze navigation with a decoy route | RDR stranger missions: a strange guide in the woods |
| 4 | Moonpetals | Gather 3 moonpetals from the woods, the lighthouse cliffs and the northern cliffs | Exploration fetch spread over the map | RDR2 Stranger side quests (gathering for an NPC) |
| 5 | Against the Tide | Board the boat, reach the grotto within 5:00, solve the Sun → Moon → Tide tablets, open the casket | Timed boat run plus an ordered puzzle that resets on a mistake | GTA IV / SA timed boat and vehicle missions |
| 6 | The Cartographer's Map | Find 3 landmarks drawn on the Royal Map, then reach the thorn wall | Treasure-map reading (the map shows X marks, not markers) | RDR2 treasure maps |
| 7 | The Thorned Ward | Light 4 braziers in the order the letter hints (E, W, N, S) | Riddle with a wrong-order reset | RDR2 Strange Man / riddle quests |
| 8 | True Love's Kiss | Enter the cabin, wake Aurelia, hear the curse tale | Cinematic ending: the world colour returns | Your original storyline |
| E | A New Dawn | Free roam with Aurelia following you, plus the 10 lost pages | Open-world epilogue with collectibles | RDR2 epilogue, GTA collectibles |

The **checkpoints** come after the wreck, the journal, the lamp, Maren, the casket and the kiss. Failing the grotto timer fades the screen and restarts from the last checkpoint.

**Difficulty (intermediate):** objective markers are deliberately switched off for the tracking, landmark and ward steps. Each step has a written hint that appears after a delay and can be shown again any time with **H**. The journal (**J**) keeps every note you have read.

## Side content

- **10 Lost Pages of Silas Crane** are scattered across every region. They tell his last year on the island and how Maren was born. They can be collected at any time, before or after the ending.
- **Free roam**: once the curse is broken, Aurelia follows the player on foot and sits in the boat with them.

## Ideas for expanding it later (all data-only changes in Story.json)

- A Morwen "hunter" rival treasure-seeker who reaches locations before you (a race mission, in the style of a GTA SA rival).
- A fishing or bird-watching mini-hunt for Maren (RDR2-style honour favours).
- A post-ending "Valdmere ruins" mission set on the boat at sunset.
