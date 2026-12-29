/* What the standard Conquests rules decide, as far as a 4000 BC save shows it. */
#pragma once
#include <array>
#include <climits>
#include <vector>

enum Kind { BONUS, LUXURY, STRATEGIC };

struct Good { const char* name; Kind kind; int ratio; };

/* tech: the two it starts with. color: the player colors it can have. scout: whether it begins with one. culture: the
 * group for linked starts (0 American, 1 European, 2 Mediterranean, 3 Mid East, 4 Asian). king: its leader's unit. */
struct Race { int id, culture; const char *leader, *name; std::vector<int> tech, color; int scout, king; };

struct Size { const char* name; int w, h, ocn, civs; };

extern const std::vector<Good> GOODS;
extern const std::vector<Race> RACES;
extern const std::vector<const char*> DIFFICULTIES;
extern const std::vector<Size> SIZES;
extern const std::vector<std::vector<int>> ALLOWED;           /* the resources each terrain can hold */
extern const std::vector<std::vector<int>> ALIKE;             /* how far apart two of the 32 player colors look, times ten:
                                                                 [larger][smaller]; under 100 is too close */
extern const std::vector<std::array<int, 3>> GAME_RECORD;     /* place, value, repeats: an ordinary game's settings */
extern const std::vector<std::array<int, 2>> TABLE;           /* value, repeats: what each tech, unit and building is good for */

bool allowed(int terrain, int good);
const Race& race(int id);

/* the civs with the seafaring trait, which start by the sea */
bool seafaring(int race);

/* How many civs suit a map with this much land, you included: from, to. */
std::array<int, 2> advice(int w, int h, double land);
/* The save names one of the five sizes, and the game takes the optimal number of cities and the cost of research from
 * it. This picks the one that gives each civ about as much land in an ordinary game, or the nearest in tiles. */
int size_for(bool by_map_size, int w, int h, double land, int civs);
