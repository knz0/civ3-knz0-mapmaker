/* A 4000 BC save, written from scratch. Reads nothing of the game's: what the standard rules decide is in facts.cpp. */
#pragma once
#include "map.h"

/* what a civ begins with beyond its scout */
struct Kit {
    int settlers = 1, workers = 1, explorers = 0, armor = 0, gold = 10;
    bool operator==(const Kit& k) const { return settlers == k.settlers && workers == k.workers && explorers == k.explorers && armor == k.armor && gold == k.gold; }
};

struct Game {
    int civ = 0;                    /* the player's; 0 is random */
    std::vector<int> rivals;        /* 0 is random; shorter than the number of AI civs means random too */
    int civs = 8, difficulty = 2, aggression = 2, barbarians = 1, bits = 0;     /* bits: the game's rules */
    Kit kit;                        /* the player's cheat start */
    bool kit_for_all = false;
    bool by_map_size = false;       /* the optimal number of cities by the map's tiles, not by the land for each civ */
    std::vector<int> races;         /* the civs in the game, the player's first */
};

/* how many seafaring civs there will be: the ones chosen, and as many of the random ones as is usual */
int seafarers(const Game& g);
/* who plays: the civs asked for, and random ones for the rest */
Ints players(const Game& g, const World& w, Random& random);
/* gives each civ one of the map's starts; seafaring civs get one by the sea, linked starts put civs of one culture group near each other */
Ints seats(const World& w, const Game& g, Random& random);
/* a color for each civ, by its start */
Ints colors(const World& w, const Ints& races, const Ints& at);
/* w.starts holds the seats */
std::vector<uint8_t> write_save(World w, const Game& g);
