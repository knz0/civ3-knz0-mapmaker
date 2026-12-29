/* What the player has chosen, the presets, and the file they are kept in. */
#pragma once
#include "platform.h"
#include "save.h"

/* what a preset holds: the map, not who plays on it */
struct MapSettings {
    std::string script = "terra", middle = "random";
    int size = 2, width = 100, height = 100, civs = 8, land = 34, water = 1;    /* size: one of SIZES, or 5 for custom */
    double temp = 0, tundra = 0, wet = 0, hills = 1, mountains = 1, rivers = 1, isles = 0;
    int resources = 1;
    bool wrap = true, huts = true, volcanoes = true, sources = true, balance = true, legendary = false, split = true, islands = false, wonders = false, by_map_size = false;
    Ints strategics{0, 1, 2, 3};
    int luxuries = 2;
};
bool operator==(const MapSettings& a, const MapSettings& b);
inline bool operator!=(const MapSettings& a, const MapSettings& b) { return !(a == b); }

struct Preset { std::string name; MapSettings map; };

struct Settings {
    MapSettings map;
    int civ = 0, difficulty = 2, aggression = 2, barbarians = 1, bits = 0, seed = 0;
    Ints rivals;
    Kit kit;
    bool kit_for_all = false, own_folder = false, hide = false;
    bool has_before = false, before_islands = false, before_wonders = false;    /* as they were when a plus map switched them on */
    std::string name, preset, folder;               /* folder: where the saves go */
    Ints window, popout_window;                     /* left, top, width, height; empty until known */
};

constexpr const char* VANILLA_PRESET = "Vanilla";
extern const MapSettings VANILLA_MAP;
struct Rule { int bit; const char* name; bool on; };
extern const std::vector<Rule> RULES;               /* bits of the game's own Rules setting */

/* The file is shared by every open copy of the program. Each change to the presets is made to the file as it is at
 * that moment, so that no copy undoes another's; the settings are those of the copy that wrote last. */
class Store {
    std::string file;
public:
    std::vector<Preset> presets;
    Store();
    Settings load();
    void save(const Settings& s) { change(s, [](std::vector<Preset>&) {}); }
    template <class F> void change(const Settings& s, F edit) { const auto held = hold(); read_presets(); edit(presets); write(s); }
    void read_presets();
private:
    std::unique_ptr<platform::Lock> hold() const;
    void write(const Settings& s);
};
const Preset* find_preset(const std::vector<Preset>& p, const std::string& name);

Options options(const Settings& s);
Game game(const Settings& s);
