/* The land of an ordinary game: our own version of the rules Civilization III: Conquests follows for its Pangaea,
 * Continents and Archipelago maps. The same seed, size, kind and water give the same land as the game does. */
#include "map.h"

namespace {
struct GameRandom {
    uint32_t s;
    explicit GameRandom(uint32_t seed) : s(seed) {}
    int get(int n) { s = s * 0x41c64e6d + 0x3039; return (int)((int64_t)(s >> 16 & 0x7fff) * n >> 15); }
};

/* A height map of 129 by 65 points from 0 to 255, stretched over the world. Each round halves the distance between the
 * points it has and adds less at random; grain is how many rounds are skipped at the start, so more grain breaks the
 * land up more. */
constexpr int GRID = 65;
struct Flags { bool wrap = false, polar = false, center = false; };
struct HeightMap {
    Flags f;
    double fx, fy;
    std::vector<uint8_t> a;

    HeightMap(int W, int H, uint32_t seed, int grain, Flags flags, const HeightMap* rift) : f(flags), fx(128. / W), fy(64. / H), a(129 * GRID) {
        GameRandom r(seed);
        r.get(1);
        const int first = 6 - grain, more = f.wrap ? 0 : 1;
        for (int p = first; p >= 0; p--) {
            const int mask = (2 << p) - 1;
            edges();
            for (int i = 0; i < (128 >> p) + more; i++) for (int j = 0; j < (64 >> p) + 1; j++) {
                const int x = i << p, y = j << p;
                if (p == first) { a[x * GRID + y] = (uint8_t)r.get(256); continue; }
                const int w = x - (1 << p), e = x + (1 << p), n = y - (1 << p), s = y + (1 << p), spread = 8 - first + p;
                const bool odd_x = x & mask, odd_y = y & mask;
                int v;
                if (odd_x && odd_y) v = (a[w * GRID + n] + a[e * GRID + n] + a[w * GRID + s] + a[e * GRID + s]) >> 2;
                else if (odd_x) v = (a[w * GRID + y] + a[e * GRID + y]) >> 1;
                else if (odd_y) v = (a[x * GRID + n] + a[x * GRID + s]) >> 1;
                else continue;
                a[x * GRID + y] = (uint8_t)std::max(0, std::min(255, v + r.get(1 << spread) - ((1 << (spread - 1)))));
            }
        }
        edges();
        if (rift) cut(*rift);
    }
    void edges() {
        if (f.polar) for (int x = 0; x < 129; x++) a[x * GRID] = a[x * GRID + 64] = 0;
        if (f.wrap) for (int y = 0; y < GRID; y++) a[128 * GRID + y] = a[y];
    }
    /* an ocean from north to south, and on Continents a second one on the other side of the world */
    void cut(const HeightMap& rift) {
        const auto round = [](int x) { return x < 0 ? x + 128 : x >= 128 ? x - 128 : x; };
        for (int y = 0; y < GRID; y++) for (int k = 0; k < 16; k++) {
            int at = (rift.a[96 * GRID + y] - 128) / 8;
            for (int x : {round(at + k), round(at - k)}) a[x * GRID + y] = (uint8_t)(a[x * GRID + y] * k >> 4);
            if (!f.center) continue;
            at = (rift.a[32 * GRID + y] - 128) / 4 + 64;
            for (int x : {round(at + k), round(at - k)}) a[x * GRID + y] = (uint8_t)((a[x * GRID + y] * k + 16 - k) >> 4);
        }
        for (int y = 0; y < GRID; y++) a[128 * GRID + y] = a[y];
    }
    int at(int x, int y) const {
        const double X = x * fx, Y = y * fy;
        const int i = (int)X, j = (int)Y, k = i * GRID + j;
        const double u = X - i, v = Y - j;
        const double h = a[k] * (1 - u) * (1 - v) + a[k + GRID] * u * (1 - v) + a[k + 1] * (1 - u) * v + a[k + GRID + 1] * u * v;
        return std::max(0, std::min(255, (int)h));
    }
    /* the height that this many percent of the points lie below */
    int percent(double p) const {
        int c = (int)(p * 255 / 100), lo = 0, hi = 255;
        if (!c) return 0;
        for (;;) {
            int n = 0;
            for (int x = 0; x < 128; x++) for (int y = 0; y < 64; y++) n += a[x * GRID + y] < c;
            if ((n * 100 >> 13) > p) hi = c; else lo = c;
            c = (lo + hi) >> 1;
            if (c == lo) return c;
        }
    }
};

constexpr int LAKE_FROM = 75, LAKE_MOST = 20;
/* land of LAKE_FROM tiles or more with no fresh water gets a lake of one tile, away from its coast */
void lakes(const World& w, Mask& m, uint32_t seed) {
    const Areas land = w.label(m), water = w.label(w.mask([&](int i) { return !m[i]; }), true);
    Mask wet(land.size.size());
    for (int i = 0; i < w.n; i++)
        if (!m[i] && water.size[water.of[i]] <= LAKE_MOST) for (const Ints& b : w.nb) if (b[i] >= 0 && m[b[i]]) wet[land.of[b[i]]] = 1;
    GameRandom rnd(seed + 0x7c0);
    Ints order(w.n);
    std::iota(order.begin(), order.end(), 0);
    for (int k = 0; k < 3; k++) rnd.get(1);
    for (int i = 0; i < w.n; i++) std::swap(order[i], order[i + rnd.get(w.n - i)]);
    for (size_t k = 0; k < land.size.size(); k++) {
        if (land.size[k] < LAKE_FROM || wet[k]) continue;
        for (int i : order) {
            if (land.of[i] != (int)k || !std::all_of(w.nb.begin(), w.nb.end(), [&](const Ints& b) { return b[i] >= 0 && m[b[i]]; })) continue;
            m[i] = 0;
            break;
        }
    }
}
}  // namespace

/* the game's three water settings: how many percent of the height map stays under water, and the land that leaves */
const std::vector<Water> WATERS = {{"80%", 82, 16}, {"70%", 72, 26}, {"60%", 62, 36}};

/* Land as a mask over the tiles of w. water is one of WATERS; without one, land (0 to 1) says how much there should be. */
Mask game_land(const World& w, int seed, GameKind kind, int water, double land) {
    const bool given = water >= 0 && water < (int)WATERS.size();
    const double sea = given ? WATERS[water].sea : std::max(4., std::min(95., 98 - 100 * land));
    GameRandom rnd((uint32_t)seed + 0xcc98);
    rnd.get(1);
    rnd.get(1);
    const Flags flags{w.wrap, true, kind == CONTINENTS};
    const auto make = [&](int grain, Flags f, uint32_t s, const HeightMap* rift) { return HeightMap(w.W, w.H, s, grain, f, rift); };
    Mask m;
    Areas areas;
    int draws = 0;
    for (int t = 1;; t++) {
        HeightMap h = make(3, {}, 0, nullptr);
        int shore, top;
        for (;;) {
            const int skip = 113 * draws++;
            const uint32_t s = (uint32_t)seed + skip;
            if (kind == ARCHIPELAGO) h = make(3, flags, ~s, nullptr);
            else {
                const HeightMap rift = make(2, {}, s + 12345, nullptr);
                h = make(2, flags, ~s, &rift);
                if (kind == CONTINENTS) {
                    const HeightMap fine = make(3, flags, s, &rift);
                    for (size_t i = 0; i < h.a.size(); i++) h.a[i] = (uint8_t)((h.a[i] + fine.a[i]) >> 1);
                }
            }
            shore = h.percent(sea);
            top = h.percent(96);
            /* the game takes a map whose shore is well off the middle of the scale at once, and gives up on that after 15 maps */
            if (!given || (skip < 1130 ? shore < 70 || shore > 130 : skip < 1695 ? shore < 80 || shore > 120 : true)) break;
        }
        /* one in fifty of the highest tiles is left out, and so is land that touches no other */
        Ints v(w.n);
        for (int i = 0; i < w.n; i++) v[i] = h.at(w.x[i], w.y[i]);
        m.assign(w.n, 0);
        for (int i = 0; i < w.n; i++) {
            if (v[i] > top && !rnd.get(50)) continue;
            if (v[i] > shore) for (const Ints& b : w.nb) if (b[i] >= 0 && v[b[i]] > shore) { m[i] = 1; break; }
        }
        areas = w.label(m);
        const auto size = [&](size_t k) { return k < areas.size.size() ? areas.size[k] : 0; };
        const int a = size(0), b = size(1), c = size(2);
        if (t >= 10 || (kind == ARCHIPELAGO ? c && a < 2 * c : kind == CONTINENTS ? b && a < 3 * b / 2 && a > 4 * c : a > 8 * b)) break;
    }
    /* a strip of sea between the two largest continents */
    if (kind == CONTINENTS) {
        const int R = 2 * std::min(4, ((w.W + w.H) >> 1) / 50) + 4;
        for (int i = 0; i < w.n; i++) {
            if (areas.of[i] != 1) continue;
            for (int a = -R; a <= R && m[i]; a++) for (int b = -R; b <= R; b++) {
                if ((a + b) & 1 || std::abs(a) + std::abs(b) > R) continue;
                const int j = w.at(w.x[i] + a, w.y[i] + b);
                if (j >= 0 && areas.of[j] == 0) { m[i] = 0; break; }
            }
        }
    }
    lakes(w, m, (uint32_t)seed);
    return m;
}
