# Civ 3 Map Maker

A small Windows program that makes new games for Civilization III: Conquests. Pick a map script and your settings, look at the preview, press **Make save**, then load the save in the game.

It is one .exe of about 2 MB that needs no browser and nothing installed. It writes the 4000 BC save itself. It does not run the game or read any of its files.

## What it does

- 30 map scripts: 3 vanilla maps, 19 custom shapes and 8 climates. One of them, Shuffle, leaves the land and the climate to the seed.
- **Vanilla maps:** Pangaea, Continents and Archipelago follow the game's own rules for land. With the same seed, size and water setting (80%, 70% or 60%) they have the land an ordinary game has.
- **Plus maps** (Pangaea+, Continents+, Archipelago+, Oval+): the same land, or an oval, with unclaimed lands, islands near and far, and two or three surprises the seed picks.
- **Snake:** lands of every size joined by land bridges one tile wide, for chokepoints and canal cities.
- **Horror and Horror-:** mostly tundra, desert, mountains and volcanoes, and good land round the capitals. On Horror-, yours is the capital without it.
- **Rivers** start in mountains, as in the ordinary game, or anywhere if you tick that. Snake and the maps of small islands get twice as many.
- **Coastal starts:** civs with the seafaring trait start by the sea on every map, and on Snake most of the others do too.
- **Sliders** for land, temperature, tundra, rainfall, hills, mountains and rivers, and for islands on the maps that have them. Resources go from sparse to absurd.
- **Natural wonders:** a few rich spots away from every start, such as hills of gold or great fishing grounds. On for plus maps, a choice on others.
- **Presets:** Vanilla, and your own.
- **Strategic balance:** every civ gets the strategic resources you pick within 3 tiles of its start.
- **Legendary start:** every civ gets 1 to 8 different luxuries: the first within 2 tiles, up to the fourth within 5, the rest within 8.
- **OCN from land and civs:** the optimal number of cities follows the land each civ has, in the game's five steps, and so do research costs. It can also follow the map size, as in the ordinary game.
- Sea resources only where a city could work them.
- Civ colors that are easy to tell apart, above all between neighbors.
- **Common and rare luxuries:** four kinds are near about half the civs each, and every civ has one. The other four are near only a few civs. Can be turned off.
- **Custom settings:** no volcanoes, or put rare luxuries on some of the islands.
- Recommends a number of civs for the land on the map, going by the land per civ in an ordinary game at 70% water.
- A preview you can zoom and drag, and pop out into a window of its own for a second screen.
- Several copies can be open at once. They share presets and never write over each other's saves.
- Name the save yourself, and keep the saves in a folder of their own.
- Shows how long the map and the save took to make.
- Civs, rivals, difficulty, AI aggression, barbarians, victory conditions and rules.
- **Cheat start:** extra settlers, workers, explorers, modern armor and gold.

It is made for Conquests or Complete with the standard rules, with or without C3X. If `conquests.biq` has been changed, saves may not load or may play wrongly.

## Build

You need MinGW-w64 and make, on Linux or Windows. No game files are needed.

    make          # out/civ3-map-maker.exe
    make test     # makes 290 maps and saves and checks that they come out as they should

The program needs Direct3D 9, which every Windows since Vista has. It also runs in Wine.

## Files

| File | What it holds |
| --- | --- |
| `src/make.cpp`, `scripts.cpp`, `snake.cpp`, `horror.cpp` | The map generator and the map scripts |
| `src/land.cpp` | The land of the vanilla maps, by our own version of the game's rules |
| `src/world.cpp`, `rivers.cpp`, `starts.cpp`, `resources.cpp`, `wonders.cpp` | The steps of a map |
| `src/save.cpp` | Writes the save file |
| `src/facts.cpp` | What the standard rules decide |
| `src/num.cpp` | Arithmetic that gives the same map for the same seed everywhere |
| `src/app.cpp`, `draw.cpp`, `worker.cpp` | What you see, the picture of the map, and the thread that makes maps |
| `src/settings.cpp`, `json.cpp`, `files.cpp` | Settings, presets and naming saves |
| `src/main.cpp`, `platform_win.cpp` | Windows: the two windows, folders and files |
| `tests` | The maps to check against, and the program that checks them |
| `icon.*`, `app.manifest` | The icon, and what Windows should know about the program |
| `third_party` | Dear ImGui and the font, see `THIRD-PARTY.md` |

Unofficial, and not connected to the makers of Civilization III or C3X. It contains no code or files from the game or from C3X. Several of the script ideas come from Civilization V map scripts; the code is our own.
