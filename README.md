# Civ 3 Map Maker

A small Windows program that makes new games for Civilization III: Conquests. Pick a map script and your settings, look at the preview, press **Make save**, then load the save in the game.

It writes the 4000 BC save itself. It does not run the game or read any of its files.

## What it does

- 22 map scripts: 16 world shapes and 6 climates.
- **Strategic balance:** every civ gets horses, iron, saltpeter and coal within 3 tiles of its start.
- **Legendary start:** every civ gets two different luxuries, one within 2 tiles and another within 5.
- Sea resources only where a city could work them.
- Civ colors that are easy to tell apart, above all between neighbors.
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
| `gen.js` | The map scripts and the map generator |
| `save.js` | Writes the save file |
| `facts.js` | What the standard rules decide |
| `ui.html` | The page you see |
| `main.c` | The Windows program that serves the page on your own computer |

Unofficial, and not connected to the makers of Civilization III or C3X. It contains no code or files from the game or from C3X. Several of the script ideas come from Civilization V map scripts; the code is our own.
