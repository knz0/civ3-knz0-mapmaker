#include "settings.h"

#include <tuple>

#include "json.h"

const std::vector<Rule> RULES = {
    {0, "Domination", true}, {1, "Space race", true}, {2, "Diplomatic", true}, {3, "Conquest", true}, {4, "Cultural", true}, {16, "Wonder victory", false}, {15, "Cultural conversions", true},
    {18, "Scientific leaders", true}, {8, "Preserve random seed", true}, {7, "Respawn AI players", false}, {9, "Accelerated production", false}, {10, "City elimination", false},
    {11, "Regicide", false}, {12, "Mass regicide", false}};

static MapSettings vanilla() {
    MapSettings m;
    m.script = "vanilla_continents";
    m.land = 26;
    m.balance = m.split = false;
    m.by_map_size = true;
    return m;
}
const MapSettings VANILLA_MAP = vanilla();

bool operator==(const MapSettings& a, const MapSettings& b) {
    const auto t = [](const MapSettings& m) {
        return std::tie(m.script, m.middle, m.size, m.width, m.height, m.civs, m.land, m.water, m.temp, m.tundra, m.wet, m.hills, m.mountains, m.rivers, m.isles, m.resources, m.wrap, m.huts, m.volcanoes, m.sources,
            m.balance, m.legendary, m.split, m.islands, m.wonders, m.by_map_size, m.strategics, m.luxuries);
    };
    return t(a) == t(b);
}

/* ---- to and from the file; the names are those of the browser version, so that its settings can be read too ---- */
static Json to_json(const MapSettings& m) {
    Json j;
    j.set("script", m.script).set("middle", m.middle).set("size", m.size).set("width", m.width).set("height", m.height).set("civs", m.civs).set("land", m.land).set("water", m.water)
        .set("temp", m.temp).set("tundra", m.tundra).set("wet", m.wet).set("hills", m.hills).set("mountains", m.mountains).set("rivers", m.rivers).set("isles", m.isles).set("resources", m.resources)
        .set("wrap", m.wrap).set("huts", m.huts).set("volcanoes", m.volcanoes).set("sources", m.sources).set("balance", m.balance).set("strategics", numbers(m.strategics))
        .set("legendary", m.legendary).set("luxuries", m.luxuries).set("split", m.split).set("islands", m.islands).set("wonders", m.wonders).set("ocn", m.by_map_size ? "size" : "land");
    return j;
}
/* preset: one from before the settings for water and rivers keeps the share of land and the rivers it was made with */
static MapSettings map_from(const Json& j, bool preset) {
    MapSettings m;
    m.water = preset ? -1 : m.water;
    m.sources = !preset;
    j.read("script", m.script);
    if (script_at(m.script) < 0) m.script = "terra";
    const Script& s = SCRIPTS[script_at(m.script)];
    if (s.game && !j.get("water")) m.water = -1;
    j.read("middle", m.middle);
    j.read("size", m.size);
    j.read("width", m.width);
    j.read("height", m.height);
    j.read("civs", m.civs);
    j.read("land", m.land);
    j.read("water", m.water);
    j.read("temp", m.temp);
    j.read("tundra", m.tundra);
    j.read("wet", m.wet);
    j.read("hills", m.hills);
    m.mountains = m.hills;                          /* one slider for both, once */
    j.read("mountains", m.mountains);
    j.read("rivers", m.rivers);
    j.read("isles", m.isles);
    j.read("resources", m.resources);
    j.read("wrap", m.wrap);
    j.read("huts", m.huts);
    j.read("volcanoes", m.volcanoes);
    j.read("sources", m.sources);
    j.read("balance", m.balance);
    j.read("strategics", m.strategics);
    j.read("legendary", m.legendary);
    j.read("luxuries", m.luxuries);
    j.read("split", m.split);
    j.read("islands", m.islands);
    j.read("wonders", m.wonders);
    std::string ocn = "land";
    j.read("ocn", ocn);
    m.by_map_size = ocn == "size";
    /* a file someone has edited must not stop the program */
    const auto within = [](auto& v, double lo, double hi) { v = v < lo ? lo : v > hi ? hi : v; };
    within(m.size, 0, 5);
    within(m.width, 40, 362);
    within(m.height, 40, 362);
    m.width -= m.width % 2;
    m.height -= m.height % 2;
    if (m.width * m.height > 131000) m.height = 131000 / m.width / 2 * 2;
    within(m.civs, 2, 31);
    within(m.land, 15, s.most ? s.most : 85);
    within(m.water, -1, 2);
    for (double* v : {&m.temp, &m.tundra, &m.wet, &m.isles}) within(*v, -1, 1);
    within(m.hills, 0, 2);
    within(m.mountains, 0, 2);
    within(m.rivers, 0, 2.5);
    within(m.resources, 0, 3);
    within(m.luxuries, 1, 8);
    m.strategics.erase(std::remove_if(m.strategics.begin(), m.strategics.end(), [](int g) { return g < 0 || g > 7; }), m.strategics.end());
    std::sort(m.strategics.begin(), m.strategics.end());
    m.strategics.erase(std::unique(m.strategics.begin(), m.strategics.end()), m.strategics.end());
    return m;
}
static Json to_json(const Settings& s, const std::vector<Preset>& presets) {
    Json j = to_json(s.map), cheat, list;
    cheat.set("settlers", s.kit.settlers).set("workers", s.kit.workers).set("explorers", s.kit.explorers).set("armor", s.kit.armor).set("gold", s.kit.gold).set("ai", s.kit_for_all);
    list.type = Json::LIST;
    for (const Preset& p : presets) { Json q; q.set("name", p.name).set("map", to_json(p.map)); list.add(q); }
    j.set("civ", s.civ).set("rivals", numbers(s.rivals)).set("difficulty", s.difficulty).set("aggression", s.aggression).set("barbarians", s.barbarians).set("bits", s.bits).set("seed", s.seed)
        .set("cheat", cheat).set("own", s.own_folder).set("hide", s.hide).set("name", s.name).set("preset", s.preset).set("folder", s.folder);
    if (s.has_before) { Json b; b.add(s.before_islands); b.add(s.before_wonders); j.set("before", b); }
    j.set("window", numbers(s.window)).set("popout_window", numbers(s.popout_window)).set("presets", list);
    return j;
}
static Settings settings_from(const Json& j) {
    Settings s;
    s.map = map_from(j, false);
    const bool plus = SCRIPTS[script_at(s.map.script)].plus;
    if (plus && j.type == Json::OBJECT && j.get("script") && !j.get("wonders")) {       /* from before plus maps had wonders */
        s.has_before = true;
        s.before_islands = s.map.islands;
        s.map.wonders = s.map.islands = true;
    }
    if (const Json* b = j.get("before")) if (b->list.size() == 2) { s.has_before = true; s.before_islands = b->list[0].yes; s.before_wonders = b->list[1].yes; }
    for (const Rule& r : RULES) s.bits |= r.on << r.bit;
    j.read("civ", s.civ);
    j.read("rivals", s.rivals);
    j.read("difficulty", s.difficulty);
    j.read("aggression", s.aggression);
    j.read("barbarians", s.barbarians);
    j.read("bits", s.bits);
    s.seed = (int)(platform::random_seed() % 1000000000u);
    j.read("seed", s.seed);
    if (const Json* c = j.get("cheat")) {
        c->read("settlers", s.kit.settlers);
        c->read("workers", s.kit.workers);
        c->read("explorers", s.kit.explorers);
        c->read("armor", s.kit.armor);
        c->read("gold", s.kit.gold);
        c->read("ai", s.kit_for_all);
    }
    j.read("own", s.own_folder);
    j.read("hide", s.hide);
    j.read("name", s.name);
    j.read("preset", s.preset);
    j.read("folder", s.folder);
    j.read("window", s.window);
    j.read("popout_window", s.popout_window);
    const auto within = [](int& v, int lo, int hi) { v = std::max(lo, std::min(hi, v)); };
    within(s.civ, 0, (int)RACES.size());
    for (int& r : s.rivals) if (r < 0 || r > (int)RACES.size()) r = 0;
    if (s.rivals.size() > 30) s.rivals.resize(30);
    within(s.difficulty, 0, (int)DIFFICULTIES.size() - 1);
    within(s.aggression, 0, 4);
    within(s.barbarians, -1, 3);
    s.seed = std::max(0, s.seed);
    within(s.kit.settlers, 1, 8);
    within(s.kit.workers, 1, 8);
    within(s.kit.explorers, 0, 8);
    within(s.kit.armor, 0, 8);
    within(s.kit.gold, 0, 100000);
    return s;
}
static std::vector<Preset> presets_from(const Json& j) {
    std::vector<Preset> r;
    if (const Json* p = j.get("presets")) for (const Json& q : p->list) {
        Preset t;
        q.read("name", t.name);
        const Json* m = q.get("map");
        if (t.name.empty() || !m || find_preset(r, t.name)) continue;
        t.map = map_from(*m, true);
        r.push_back(t);
    }
    return r;
}
const Preset* find_preset(const std::vector<Preset>& p, const std::string& name) {
    for (const Preset& q : p) if (q.name == name) return &q;
    return nullptr;
}

/* ---- the file ---- */
Store::Store() : file(platform::join(platform::settings_folder(), "map-maker-settings.json")) {}
std::unique_ptr<platform::Lock> Store::hold() const { return platform::lock(file + ".lock"); }

/* The first time, it starts from the settings and the save folder of the browser version, which keeps its own. */
Settings Store::load() {
    const auto held = hold();
    std::string text;
    Json j;
    if (platform::read(file, text) && Json::parse(text, j)) { presets = presets_from(j); return settings_from(j); }
    const std::string here = platform::program_folder();
    if (!platform::read(platform::join(here, "settings.json"), text) || !Json::parse(text, j)) j = Json();
    presets = presets_from(j);
    Settings s = settings_from(j);
    if (platform::read(platform::join(here, "save-folder.txt"), text) && platform::is_folder(text)) s.folder = text;
    write(s);
    return s;
}
void Store::read_presets() {
    std::string text;
    Json j;
    if (platform::read(file, text) && Json::parse(text, j)) presets = presets_from(j);
}
void Store::write(const Settings& s) { platform::replace(file, to_json(s, presets).write()); }

/* ---- what the map and the save are made from ---- */
Game game(const Settings& s) {
    Game g;
    g.civ = s.civ;
    g.rivals = s.rivals;
    g.civs = s.map.civs;
    g.difficulty = s.difficulty;
    g.aggression = s.aggression;
    g.barbarians = s.barbarians;
    g.bits = s.bits;
    g.kit = s.kit;
    g.kit_for_all = s.kit_for_all;
    g.by_map_size = s.map.by_map_size;
    return g;
}
Options options(const Settings& s) {
    const MapSettings& m = s.map;
    Options o;
    o.script = script_at(m.script);
    o.width = m.width;
    o.height = m.height;
    o.civs = m.civs;
    o.seed = s.seed;
    o.land = m.land;
    o.water = m.water;
    o.temp = m.temp;
    o.wet = m.wet;
    o.tundra = m.tundra;
    o.isles = SCRIPTS[o.script].isles ? m.isles : 0;
    o.hills = m.hills;
    o.mountains = m.mountains;
    o.rivers = m.rivers;
    o.resources = m.resources;
    o.wrap = m.wrap;
    o.huts = m.huts;
    o.balance = m.balance;
    o.strategics = m.strategics;
    o.legendary = m.legendary;
    o.luxuries = m.luxuries;
    o.split = m.split;
    o.islands = m.islands && m.split;
    o.wonders = m.wonders;
    o.volcanoes = m.volcanoes;
    o.sources = m.sources;
    o.middle = m.middle;
    const Game g = game(s);
    o.coast = seafarers(g);
    o.sail = seafaring(s.civ);
    return o;
}
