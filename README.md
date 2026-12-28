# Civ 3 Map Maker

A small Windows program that makes new games for Civilization III: Conquests. Pick a map script and your settings, look at the preview, press **Make save**, then load the save in the game.

It writes the 4000 BC save itself. It does not run the game or read any of its files.

## What it does

- 30 map scripts: 3 vanilla maps, 19 custom shapes and 8 climates. One of them, Shuffle, leaves the land and the climate to the seed.
- **Vanilla maps:** Pangaea, Continents and Archipelago follow the game's own rules for land. With the same seed, size and water setting (80%, 70% or 60%) they have the land an ordinary game has.
- **Plus maps** (Pangaea+, Continents+, Archipelago+, Oval+): the same land, or an oval, with unclaimed lands, islands near and far, and two or three surprises the seed picks.
- **Snake:** lands of every size joined by land bridges one tile wide, for chokepoints and canal cities.
- **Horror and Horror-:** mostly tundra, desert, mountains and volcanoes, and good land round the capitals. On Horror-, yours is the capital without it.
- **Rivers start in mountains,** as in the ordinary game. Can be turned off.
- **Natural wonders:** a few rich spots away from every start, such as hills of gold or great fishing grounds. On for plus maps, a choice on others.
- **Presets:** Vanilla, and your own.
- **Strategic balance:** every civ gets the strategic resources you pick within 3 tiles of its start.
- **Legendary start:** every civ gets 1 to 8 different luxuries: the first within 2 tiles, up to the fourth within 5, the rest within 8.
- **OCN from land and civs:** the optimal number of cities follows the land each civ has, in the game's five steps, and so do research costs. It can also follow the map size, as in the ordinary game.
- Sea resources only where a city could work them.
- Civ colors that are easy to tell apart, above all between neighbors.
- **Common and rare luxuries:** four kinds are near about half the civs each, and every civ has one. The other four are near only a few civs. Can be turned off.
- **Custom settings:** turn volcanoes off, or put rare luxuries on some of the islands.
- Recommends a number of civs for the land on the map, going by the land per civ in an ordinary game at 70% water.
- A preview you can zoom and drag.
- Name the save yourself, and keep the saves in a folder of their own.
- Shows how long the map and the save took to make.
- Civs, rivals, difficulty, AI aggression, barbarians, victory conditions and rules.
- **Cheat start:** extra settlers, workers, explorers, modern armor and gold.

It is made for Conquests or Complete with the standard rules, with or without C3X. If `conquests.biq` has been changed, saves may not load or may play wrongly.

## Build

You need Python 3 and MinGW-w64. No game files are needed.

    sh build.sh

The result is `out/civ3-map-maker.exe`.

## Files

| File | What it holds |
| --- | --- |
| `land.js` | The land of the vanilla maps, by our own version of the game's rules |
| `gen.js` | The map scripts and the map generator |
| `save.js` | Writes the save file |
| `facts.js` | What the standard rules decide |
| `ui.html` | The page you see |
| `icon.svg`, `icon.ico`, `icon.rc` | The icon: the drawing, the sizes Windows shows, and what puts it in the program |
| `main.c` | The Windows program that serves the page on your own computer |

Unofficial, and not connected to the makers of Civilization III or C3X. It contains no code or files from the game or from C3X. Several of the script ideas come from Civilization V map scripts; the code is our own.
