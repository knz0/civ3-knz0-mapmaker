/* Map making: the world, the scripts that shape it, and everything that goes on the land.
 * The same options and seed always give the same map, so the order in which random numbers are drawn matters:
 * where an expression needs two of them, each is drawn in a statement of its own. */
#pragma once
#include <algorithm>
#include <array>
#include <cmath>
#include <cstdint>
#include <functional>
#include <numeric>
#include <stdexcept>
#include <string>
#include <vector>

#include "facts.h"
#include "num.h"

enum Terrain { D, P, G, T, FP, HILL, MTN, FOR, JUN, MARSH, VOLC, COAST, SEA, OCEAN };
enum Direction { kN, kNE, kE, kSE, kS, kSW, kW, kNW };

using Mask = std::vector<uint8_t>;
using Ints = std::vector<int>;

/* Numbers kept in single precision and always worked with in double: mixing the two would change maps. */
class Field {
    std::vector<float> v;
public:
    Field() = default;
    explicit Field(int n, double x = 0) : v(n, (float)x) {}
    double operator[](int i) const { return v[i]; }
    void set(int i, double x) { v[i] = (float)x; }
    int size() const { return (int)v.size(); }
    bool empty() const { return v.empty(); }
};

struct Random {
    uint32_t a = 0;
    double operator()() {
        a += 0x6D2B79F5;
        uint32_t t = a;
        t = (t ^ t >> 15) * (t | 1);
        t ^= t + (t ^ t >> 7) * (t | 61);
        return (t ^ t >> 14) / 4294967296.;
    }
};

inline int pmod(int a, int n) { return (a % n + n) % n; }
inline double pmod(double a, double n) { return std::fmod(std::fmod(a, n) + n, n); }
inline double pos(double v) { return v > 0 ? v : 0; }
inline int floor_int(double v) { return (int)std::floor(v); }
inline int round_int(double v) { return (int)num::round(v); }

/* What the player asks for. */
struct Options {
    int script = 0;                 /* place in SCRIPTS */
    int width = 100, height = 100, civs = 8, seed = 1;
    double land = 30;               /* percent of the map */
    int water = -1;                 /* one of WATERS on the maps with an ordinary game's land; -1: land decides */
    double temp = 0, wet = 0, tundra = 0, isles = 0;        /* sliders, -1 to 1 */
    double hills = 1, mountains = 1, rivers = 1;            /* times the usual */
    int resources = 1;              /* 0 sparse to 3 absurd */
    bool wrap = true, huts = true, balance = true, legendary = false, split = true, islands = true, wonders = false;
    bool volcanoes = true, sources = false;                 /* sources: rivers start in mountains */
    std::vector<int> strategics{0, 1, 2, 3};                /* what a balanced map promises: horses, iron, saltpeter, coal */
    int luxuries = 2;               /* kinds near a legendary start */
    int coast = 0;                  /* how many starts have to be by the sea, for the seafaring civs */
    bool sail = false;              /* the player's civ is one of them */
    std::string middle;             /* Donut: one of MIDDLES, or by the seed */
    int again = 0;                  /* how many times this map has been tried */
};

struct Water { const char* name; int sea, land; };
extern const std::vector<Water> WATERS;

struct Symmetry { int k = 0; bool rot = false; explicit operator bool() const { return k > 0; } };
struct Wonder { std::string kind; int at; std::vector<std::pair<int, int>> goods; bool lost; };
struct Valley { int c = -1; double R = 0, way = 0; };
struct Roll { bool odd = false; double mid = 0, temp = 0, wet = 0, peaks = 1, hills = 1, rivers = 1; };
struct Areas { Ints of, size; };    /* the area each tile is in (-1 none), and the size of each, largest first */

struct World {
    int W, H, C, n, seed;
    bool wrap;
    Symmetry sym;
    Random rand;
    Ints x, y;
    std::array<Ints, 8> nb;                         /* the tile next to each, or -1 */
    Ints canon;                                     /* the first of a tile's copies on a mirrored map */
    Ints base, over, good, river, hut, snow, pine, bonus;
    Ints starts;
    std::vector<std::string> notes;

    /* what a script says about its land; empty where it says nothing */
    Mask pole, off, old, hold, bridge, dry, pocket, source, rich;
    Ints homes, region;                             /* region: parts of the world that share the civs out */
    bool own = false, each = false, exact = false, minus = false, joined = false, plus = false;
    bool has_land_seed = false;
    int land_seed = 0, civs = 0, exile = -1, mine = -1, spare = 0, nrivers = 0, tries = 0;
    double frost = 0, mindist = 0;
    Field heart, belt, east, worth;
    std::string middle;
    std::vector<Ints> lands;                        /* plus maps: the lands no civ starts on */
    Ints cones;
    std::vector<std::string> surprises;
    Valley valley;
    Roll roll;
    bool pools = false;                             /* luxuries come as common and rare kinds */
    Ints common, rare;
    std::vector<Wonder> wonders;
    Options opt;

    World(int W, int H, int seed, bool wrap, Symmetry sym);

    int at(int x, int y) const {
        if (y < 0 || y >= H) return -1;
        if (wrap) { if (x < 0 || x >= W) x = pmod(x, W); }
        else if (x < 0 || x >= W) return -1;
        return y * C + (x >> 1);
    }
    std::vector<int> images(int i) const;
    bool is_land(int i) const { return base[i] < COAST; }
    int kind(int i) const { return over[i] >= 0 ? over[i] : base[i]; }

    template <class F> Mask mask(F f) const { Mask m(n); for (int i = 0; i < n; i++) m[i] = f(i) ? 1 : 0; return m; }
    template <class F> Field field(F f) const { Field m(n); for (int i = 0; i < n; i++) m.set(i, f(i)); return m; }
    Mask land() const { return mask([&](int i) { return is_land(i); }); }
    Mask start_mask() const { Mask m(n); for (int i : starts) m[i] = 1; return m; }
    Mask only(int i) const { Mask m(n); m[i] = 1; return m; }

    Field random();
    Field noise(double freq, int oct = 5, double gain = .5, bool ridged = false);
    double dx(int i, double f) const;               /* east-west distance from this fraction of the width, in map heights */
    double yy(int i) const;                         /* north to south, -1 to 1 */
    double lat(int i) const { return std::fabs(yy(i)); }

    /* steps from the tiles of m, 9999 where there is no way; pass says where a step may go */
    template <class F> Ints dist(const Mask& m, int max, F pass) const {
        Ints d(n, 9999), q;
        q.reserve(n);
        for (int i = 0; i < n; i++) if (m[i]) { d[i] = 0; q.push_back(i); }
        for (size_t h = 0; h < q.size(); h++) {
            const int i = q[h];
            if (d[i] >= max) continue;
            for (const Ints& b : nb) {
                const int j = b[i];
                if (j >= 0 && d[j] == 9999 && pass(j)) { d[j] = d[i] + 1; q.push_back(j); }
            }
        }
        return d;
    }
    Ints dist(const Mask& m, int max = 9999) const { return dist(m, max, [](int) { return true; }); }
    Areas label(const Mask& m, bool sides = false) const;   /* sides: joined along sides only, not at corners */
};

inline int count(const Mask& m) { return std::accumulate(m.begin(), m.end(), 0); }
template <class V, class X> bool has(const V& v, const X& x) { return std::find(v.begin(), v.end(), x) != v.end(); }

double gap(const World& w, int i, int j);
constexpr int POLE = 8;

/* the height that this share of the tiles ok lets through lies above */
template <class F> double quant(const Field& h, F ok, double frac) {
    std::vector<float> v;
    for (int i = 0; i < h.size(); i++) if (ok(i)) v.push_back((float)h[i]);
    if (v.empty()) return 9;
    const double k = std::floor((1 - frac) * v.size());
    const size_t at = k < 0 ? 0 : k > v.size() - 1. ? v.size() - 1 : (size_t)k;
    std::nth_element(v.begin(), v.begin() + at, v.end());
    return v[at];
}

template <class X> std::vector<X> shuffle(World& w, std::vector<X> a) {
    for (int i = (int)a.size() - 1; i > 0; i--) std::swap(a[i], a[floor_int(w.rand() * (i + 1))]);
    return a;
}
template <class X> const X& pick(World& w, const std::vector<X>& a) { return a[floor_int(w.rand() * a.size())]; }
template <class X> void cut(std::vector<X>& a, size_t n) { if (a.size() > n) a.resize(n); }

/* thrown where a map does not work out; the maker tries again with another seed */
struct Fail : std::runtime_error { using std::runtime_error::runtime_error; };

/* ---- the land of an ordinary game (land.cpp) ---- */
enum GameKind { ARCHIPELAGO, CONTINENTS, PANGAEA };
Mask game_land(const World& w, int seed, GameKind kind, int water, double land);

/* ---- map scripts (scripts.cpp, snake.cpp, horror.cpp) ---- */
/* What a script changes about the ground: lat replaces the latitude; temp, moist and high are added to warmth, rain and
 * height; trees widens forests and jungles; peaks, hills and rivers multiply; paint goes over the finished ground. */
struct Climate {
    Field lat, temp, moist, high, trees;
    double peaks = 1, hills = 1, rivers = 1;
    std::function<void()> paint;
};
enum Group { VANILLA, SHAPES, CLIMATES };
struct Script {
    const char *id, *name;
    Group group;
    int land;                                       /* the usual land, in percent */
    const char* blurb;
    Field (*make)(World&, const Options&);          /* a height field, land where it is above 0 */
    Climate (*climate)(World&) = nullptr;
    int most = 0;                                   /* the most land it can hold */
    bool game = false;                              /* land by the rules of an ordinary game */
    bool plus = false;                              /* with surprises */
    bool isles = false;                             /* the islands slider works */
    bool thin = false;                              /* small or narrow lands, which get twice the rivers */
    bool sym = false;                               /* one piece repeated */
    bool minus = false;                             /* the player starts on bad land */
    double coast = 0;                               /* the share of civs that start by the sea at least */
    bool rolls = false;                             /* the seed decides what the sliders decide on other maps */
};
extern const std::vector<Script> SCRIPTS;
extern const std::vector<std::array<const char*, 2>> MIDDLES;
int script_at(const std::string& id);               /* -1 if there is none */

Field level(const World& w, const Field& h, double land);
Field shaped(const World& w, const Mask& m);
double many(const Options& o);
Field snake(World& w, const Options& o);
Climate snake_climate(World& w);
Field harsh(World& w, const Options& o);
Climate horror(World& w);
void exile(World& w, const Options& o);
void harden(World& w);
bool is_bad(const World& w, int i);
constexpr double GOOD_LEAST = .25, GOOD_MOST = .3;
double good_share(const World& w);

/* ---- ground and rivers (ground.cpp, rivers.cpp) ---- */
void fix(World& w);                                 /* the game's art has corners only for some terrain mixes */
void tidy(World& w);                                /* what no longer fits its ground goes */
void rivers(World& w, const Field& ridge, const Options& o, double times);
void rivers_from_mountains(World& w, const Field& ridge, const Field& temp, const Options& o, double times);
struct Across { int way, bit; };
Across across(int bit);                             /* the same side seen from the tile beyond it */

/* ---- starts, promises and resources (starts.cpp, resources.cpp, wonders.cpp) ---- */
constexpr int BALANCE_STEPS = 3, WONDER_CLEAR = 9;
using Reach = std::vector<std::pair<int, int>>;     /* tile, steps */
Reach around(const World& w, int s, int steps = BALANCE_STEPS);
std::vector<Reach> owned(const World& w, int far);
std::vector<int> works(const World& w, int s);      /* the 20 tiles a city can work around its own */
Mask workable(const World& w);
void starts(World& w, const Options& o);
Mask coastal(const World& w);                       /* land next to the sea; a lake does not count */
int shores(const Options& o);                       /* how many starts have to be by the sea */
constexpr int EASY = 6;                             /* the first tries hold out for that; some worlds have no more room there */
int reach_of(int k);                                /* how near the k-th luxury of a legendary start is, from 0 */
struct Promise { std::vector<std::pair<int, int>> near, lux; bool ok; };    /* resource, steps */
std::vector<Promise> promises(const World& w, const Options& o);
void balance(World& w, const Options& o);
extern const Ints COVER;
Ints luxuries();
std::vector<Ints> nearby(const World& w);           /* which luxury kinds are near each civ */
void resources(World& w, const Options& o);
void huts(World& w);
void place_wonders(World& w);
void enrich(World& w);
extern const double AMOUNT[4], FOOD[4];

/* Makes the map, trying again where the land does not suit; throws Fail with a message for the player. */
World generate(const Options& o);
