#include "save.h"

#include <cstring>

namespace {
struct Out {
    std::vector<uint8_t> b;
    size_t p = 0;
    explicit Out(size_t n) : b(n) {}
    Out& at(size_t to) { p = to; return *this; }
    Out& tag(const char* t) { while (*t) b[p++] = (uint8_t)*t++; return *this; }
    Out& i(std::initializer_list<int64_t> a) { for (int64_t x : a) { const uint32_t v = (uint32_t)x; for (int k = 0; k < 4; k++) b[p++] = (uint8_t)(v >> 8 * k); } return *this; }
    Out& i(const Ints& a) { for (int x : a) i({x}); return *this; }
    Out& r(int x, int n) { while (n-- > 0) i({x}); return *this; }
    Out& h(int x) { b[p++] = (uint8_t)x; b[p++] = (uint8_t)(x >> 8); return *this; }
    Out& y(std::initializer_list<int> a) { for (int x : a) b[p++] = (uint8_t)x; return *this; }
    Out& z(size_t n) { p += n; return *this; }
};

Ints shuffled(Ints a, Random& random) {
    for (int i = (int)a.size(); i > 1; i--) std::swap(a[i - 1], a[floor_int(random() * i)]);
    return a;
}

/* the picture at each tile's north corner: a sheet for the terrain mix and a base-3 index into it */
void textures(World& w, Mask& sheet, Mask& index) {
    struct Triple { int sheet; std::array<int, 3> of; };
    static const Triple TRIPLES[] = {{0, {T, G, COAST}}, {1, {P, G, COAST}}, {2, {D, G, COAST}}, {3, {D, P, COAST}}, {4, {D, G, P}}, {6, {COAST, SEA, OCEAN}}};
    const auto next = [](int f) { return f == 0 ? 2 : f == 1 ? 0 : f == 2 ? 1 : f == 5 ? 5 : -1; };
    const auto R = [&](int n) { return floor_int(w.rand() * n); };
    const Ints& b = w.base;
    const Ints* q[3] = {&w.nb[kN], &w.nb[kNW], &w.nb[kNE]};
    const auto mixed = [&](int i) { int s = 1 << b[i]; for (const Ints* a : q) if ((*a)[i] >= 0) s |= 1 << b[(*a)[i]]; return s; };
    sheet.assign(w.n, 0);
    index.assign(w.n, 0);
    for (int i = 0; i < w.n; i++) {
        int v[4], n[4], s = 0;
        for (int k = 0; k < 3; k++) v[k] = (*q[k])[i] < 0 ? b[i] : b[(*q[k])[i]];
        v[3] = b[i];
        for (int t : v) s |= 1 << t;
        if (s == 1 << SEA || s == 1 << OCEAN) { sheet[i] = s == 1 << SEA ? 7 : 8; index[i] = (uint8_t)R(81); continue; }
        if (s == (1 << G | 1 << COAST)) {
            int f = -1;
            for (int k : {kNW, kNE}) {
                const int j = w.nb[k][i];
                if (j >= 0 && j < i && next(sheet[j]) >= 0 && mixed(j) >> COAST & 1) { f = next(sheet[j]); break; }
            }
            static const int GRASS[] = {0, 1, 2, 5};
            sheet[i] = (uint8_t)(f < 0 ? GRASS[R(4)] : f);
            for (int k = 0; k < 4; k++) n[k] = v[k] == COAST ? 2 : sheet[i] == 5 ? R(2) : 1;
        } else if (s == 1 << G) {
            sheet[i] = 5;
            for (int& k : n) k = R(2);
        } else {
            const Triple* f = nullptr;
            for (const Triple& t : TRIPLES) if (!f && std::all_of(v, v + 4, [&](int x) { return has(t.of, x); })) f = &t;
            if (!f) throw Fail("no picture for this terrain mix");
            sheet[i] = (uint8_t)f->sheet;
            for (int k = 0; k < 4; k++) n[k] = (int)(std::find(f->of.begin(), f->of.end(), v[k]) - f->of.begin());
        }
        index[i] = (uint8_t)(n[0] + 3 * n[1] + 9 * n[2] + 27 * n[3]);
    }
}

/* which of the 25 tiles around a tile its units can see: own 9 always; the 16 beyond unless something as high stands between */
const int RING[16][2] = {{1, -3}, {2, -2}, {3, -1}, {3, 1}, {2, 2}, {1, 3}, {-1, 3}, {-2, 2}, {-3, 1}, {-3, -1}, {-2, -2}, {-1, -3}, {0, -4}, {4, 0}, {0, 4}, {-4, 0}};
const std::vector<std::array<int, 2>> BETWEEN[16] = {{{0, -2}, {1, -1}}, {{1, -1}}, {{2, 0}, {1, -1}}, {{2, 0}, {1, 1}}, {{1, 1}}, {{0, 2}, {1, 1}}, {{0, 2}, {-1, 1}}, {{-1, 1}},
    {{-2, 0}, {-1, 1}}, {{-2, 0}, {-1, -1}}, {{-1, -1}}, {{0, -2}, {-1, -1}}, {{0, -2}}, {{2, 0}}, {{0, 2}}, {{-2, 0}}};
Ints sight(const World& w) {
    const auto ground = [](int k) { return k == MTN || k == VOLC ? 3 : k == HILL ? 2 : k >= COAST ? 0 : 1; };
    const auto blocks = [&](int k) { return k == FOR || k == JUN ? 2 : ground(k); };
    Ints m(w.n);
    for (int i = 0; i < w.n; i++) {
        int v = 1;
        for (int b = 0; b < 8; b++) if (w.nb[(b + 1) % 8][i] >= 0) v |= 2 << b;
        const int e = ground(w.kind(i)), x = w.x[i], y = w.y[i];
        for (int k = 0; k < 16; k++) {
            const int t = w.at(x + RING[k][0], y + RING[k][1]);
            if (t < 0) continue;
            for (const auto& [c, d] : BETWEEN[k]) {
                const int j = w.at(x + c, y + d);
                if (j < 0) continue;
                const int o = blocks(w.kind(j));
                if (o < e || o == 0 || ground(w.kind(t)) > o) { v |= 1 << (k + 9); break; }
            }
        }
        m[i] = v;
    }
    return m;
}

/* Rivers with their corners. The map marks the sides they run along (NE 2, SE 8, SW 32, NW 128). For a step north,
 * east, south or west (1, 4, 16, 64) the game looks at a mark of its own: set where a river passes through the
 * corner between the two tiles, not where one ends there. Without it the step costs no more than on dry land. */
Ints crossings(const World& w) {
    Ints v = w.river;
    for (int y = 0; y < w.H; y++) for (int x = y & 1; x < w.W; x += 2) {
        const int n = w.at(x, y - 2), e = w.at(x + 1, y - 1), s = w.at(x, y), q = w.at(x - 1, y - 1);
        if (n < 0 || e < 0 || s < 0 || q < 0) continue;
        const bool ne = w.river[n] & 8, se = w.river[e] & 32, sw = w.river[s] & 128, nw = w.river[q] & 2;
        if ((ne || se) && (sw || nw)) { v[n] |= 16; v[s] |= 1; }
        if ((ne || nw) && (se || sw)) { v[e] |= 64; v[q] |= 4; }
    }
    return v;
}

/* the game counts a civ's units by what the AI uses them for: the place of each count in the player's record */
int role(int unit) { return unit == 0 ? 270 : unit == 1 ? 268 : unit == 21 ? 244 : 250; }
}  // namespace

int seafarers(const Game& g) {
    int chosen = 0, sails = 0;
    for (int i = 0; i < g.civs; i++) {
        const int id = i ? i - 1 < (int)g.rivals.size() ? g.rivals[i - 1] : 0 : g.civ;
        chosen += id != 0;
        sails += seafaring(id);
    }
    int all = 0;
    for (const Race& r : RACES) all += seafaring(r.id);
    return sails + (int)std::ceil((double)(g.civs - chosen) * (all - sails) / std::max(1, (int)RACES.size() - chosen));
}

Ints players(const Game& g, const World& w, Random& random) {
    const Mask sea = coastal(w);
    int shore = 0;
    for (int i : w.starts) shore += i != w.mine && sea[i];
    Ints want{g.civ}, left, got;
    for (int i = 0; i + 1 < g.civs; i++) want.push_back(i < (int)g.rivals.size() ? g.rivals[i] : 0);
    for (const Race& r : RACES) if (!has(want, r.id)) left.push_back(r.id);
    left = shuffled(left, random);
    for (int id : want) { if (!id) { id = left.back(); left.pop_back(); } got.push_back(id); }
    const auto inland = [](int id) { return !seafaring(id); };
    /* no more seafaring civs than there are starts by the sea, as far as the random ones allow */
    int over = -shore;
    for (int id : got) over += seafaring(id);
    for (int k = (int)got.size() - 1; k >= 0 && over > 0; k--) {
        if (want[k] || !seafaring(got[k])) continue;
        const auto j = std::find_if(left.begin(), left.end(), inland);
        if (j == left.end()) break;
        got[k] = *j;
        left.erase(j);
        over--;
    }
    /* and a player who starts inland on Horror- does not draw one */
    if (w.mine >= 0 && !sea[w.mine] && !g.civ && seafaring(got[0])) {
        size_t k = 1;
        while (k < got.size() && (want[k] || seafaring(got[k]))) k++;
        const auto j = std::find_if(left.begin(), left.end(), inland);
        if (k < got.size()) std::swap(got[0], got[k]);
        else if (j != left.end()) got[0] = *j;
    }
    return got;
}

Ints seats(const World& w, const Game& g, Random& random) {
    /* on Horror- one start is meant for the player */
    const int kept = w.mine < 0 ? 0 : 1;
    Ints at, rest;
    for (int i : w.starts) (i == w.mine ? at : rest).push_back(i);
    for (int i : shuffled(rest, random)) at.push_back(i);
    const Mask sea = coastal(w);
    const int n = (int)at.size();
    std::vector<bool> sails;
    for (int id : g.races) sails.push_back(seafaring(id));
    for (int a = kept; a < n; a++) {
        if (!sails[a] || sea[at[a]]) continue;
        for (int b = kept; b < n; b++) if (!sails[b] && sea[at[b]]) { std::swap(at[a], at[b]); break; }
    }
    if (!(g.bits >> 6 & 1)) return at;
    /* found by swapping places while that helps */
    Ints c;
    for (int id : g.races) c.push_back(race(id).culture);
    const auto pull = [&](int a) { double s = 0; for (int b = 0; b < n; b++) if (b != a && c[b] == c[a]) s += gap(w, at[a], at[b]); return s; };
    const auto fair = [&](int a, int b) { return !(sails[a] && sea[at[a]] && !sea[at[b]]); };
    bool better = true;
    for (int t = 0; better && t < 60; t++) {
        better = false;
        for (int a = kept; a < n; a++) for (int b = kept; b < a; b++) {
            if (c[a] == c[b] || !fair(a, b) || !fair(b, a)) continue;
            const double was = pull(a) + pull(b);
            std::swap(at[a], at[b]);
            if (pull(a) + pull(b) < was - 1e-6) better = true; else std::swap(at[a], at[b]);
        }
    }
    return at;
}

/* The player keeps the civ's own color. The others get colors that are easy to tell apart, above all from civs that
 * start near them, and one of their civ's own where that costs nothing. Barbarians have color 0. */
Ints colors(const World& w, const Ints& races, const Ints& at) {
    const int n = (int)races.size();
    const auto far = [](int a, int b) { return ALIKE[std::max(a, b)][std::min(a, b)] / 10.; };
    const double size = std::sqrt((double)w.W * w.H);
    std::vector<std::vector<double>> close(n, std::vector<double>(n));
    for (int a = 0; a < n; a++) for (int b = 0; b < n; b++) if (a != b) close[a][b] = pos(1 - gap(w, at[a], at[b]) / (.6 * size));
    const auto pair = [](double d, double near) { return (d < 10 ? 200 + 60 * (10 - d) : 0) * (1 + 4 * near) + 12 * near * pos(18 - d); };
    Ints c(n);
    c[0] = race(races[0]).color[0];
    const auto cost = [&](int a, int k) {
        const std::vector<int>& mine = race(races[a]).color;
        const int own = (int)(std::find(mine.begin(), mine.end(), k) - mine.begin());
        double s = (own == (int)mine.size() ? 45 : own ? 4 : 0) + pair(far(k, 0), 0);
        for (int b = 0; b < n; b++) if (b != a && c[b]) s += c[b] == k ? 1e6 : pair(far(k, c[b]), close[a][b]);
        return s;
    };
    const auto best = [&](int a) {
        int k = c[a];
        double s = k ? cost(a, k) : HUGE_VAL;
        for (int q = 1; q < 32; q++) { const double t = cost(a, q); if (t < s - 1e-6) { s = t; k = q; } }
        return k;
    };
    for (int a = 1; a < n; a++) c[a] = best(a);
    bool more = true;
    for (int t = 0; more && t < 40; t++) {
        more = false;
        for (int a = 1; a < n; a++) { const int k = best(a); if (k != c[a]) { c[a] = k; more = true; } }
        for (int a = 1; a < n; a++) for (int b = 1; b < a; b++) {
            const double was = cost(a, c[a]) + cost(b, c[b]);
            std::swap(c[a], c[b]);
            if (cost(a, c[a]) + cost(b, c[b]) < was - 1e-6) more = true; else std::swap(c[a], c[b]);
        }
    }
    return c;
}

std::vector<uint8_t> write_save(World w, const Game& g) {
    const Mask L = w.land();
    const Areas land = w.label(L), water = w.label(w.mask([&](int i) { return !L[i]; }), true);
    const int lands = (int)land.size.size(), nc = lands + (int)water.size.size(), n = (int)g.races.size(), tiles = count(L);
    const auto R = [&](int n) { return floor_int(w.rand() * n); };
    const auto rnd = [&] { return (int)(uint32_t)std::floor(w.rand() * 2147483648.); };
    Ints st = w.starts;
    cut(st, n);
    const Ints color = colors(w, g.races, st);

    /* the units; regicide: the leader is one; mass regicide: seven of them */
    struct Unit { int owner, race, type, tile; };
    std::vector<Unit> units;
    std::vector<std::vector<std::array<int, 2>>> army(n);
    const auto kit = [&](int c) { return c == 0 || g.kit_for_all ? g.kit : Kit{}; };
    const int kings = g.bits >> 12 & 1 ? 7 : g.bits >> 11 & 1;
    for (int c = 0; c < n; c++) {
        const Race& f = race(g.races[c]);
        const Kit k = kit(c);
        for (const std::array<int, 2>& q : {std::array<int, 2>{0, k.settlers}, {1, k.workers}, {f.king, kings}, {2, f.scout}, {3, k.explorers}, {21, k.armor}}) {
            if (!q[1]) continue;
            army[c].push_back(q);
            for (int u = 0; u < q[1]; u++) units.push_back({c + 1, f.id, q[0], st[c]});
        }
    }
    const Ints S = sight(w);
    Ints seen(w.n), known;
    for (int c = 0; c < n; c++) {
        const int s = st[c];
        int k = 0;
        const auto see = [&](int t) { if (t >= 0 && !((uint32_t)seen[t] >> (c + 1) & 1)) { seen[t] = (int)((uint32_t)seen[t] | 1u << (c + 1)); k++; } };
        see(s);
        for (const Ints& b : w.nb) see(b[s]);
        for (int q = 0; q < 16; q++) if (S[s] >> (q + 9) & 1) see(w.at(w.x[s] + RING[q][0], w.y[s] + RING[q][1]));
        known.push_back(k);
    }
    Out u(40000 + 212 * (size_t)w.n + 32 * 12500 + (size_t)n * 20 * nc * 2 + units.size() * 536);

    /* file head, then the part a scenario would fill, as in an ordinary game: the rules are the ones the player has */
    u.tag("CIV3").y({0, 0x1a, 0x18, 0, 0, 0, 10, 0, 0, 0});
    for (int k = 0; k < 16; k++) u.y({R(256)});
    u.tag("BIC ").i({524, 8081}).z(520);
    const size_t h = u.p;
    u.tag("BICQVER#").i({1, 720, 0, 0, 12, 8}).at(h + 736).tag("GAME").i({1});
    /* The game settings of an ordinary game. No list of playable civs, which means all of them: with a list, save
     * editors take the save for a scenario. */
    const size_t rec = h + 736 + 8;
    u.at(rec).i({7333, 1, 1, 0});
    for (const auto& [o, x, k] : GAME_RECORD) for (int q = 0; q < k; q++) u.b[rec + o + q] = (uint8_t)x;

    /* the game in progress */
    u.at(rec + 7337);
    const size_t g2 = u.p;
    const auto B = [&](size_t p, std::initializer_list<int64_t> x) { u.at(g2 + p).i(x); };
    u.tag("GAME");
    const int all = (int)((1ull << (n + 1)) - 1);
    const int turn = 1 + R(1000);
    B(4, {848, turn, 27174927, g.bits, 0, g.difficulty, 0, (int)units.size()});
    B(52, {-1, -1});
    const int rnd1 = rnd(), rnd2 = rnd();
    B(72, {rnd1, 0, 2, all, rnd2});
    B(300, {nc, n});
    B(596, {50000, 540, 600 + R(200), -1});
    B(808, {5, 1, 20000, 100000, 66, 66, 10, 5, 5, 100, 25, 1000});
    u.at(g2 + 856 + 4 * nc);
    for (int t = 0; t < 83; t++) {
        uint32_t who = 0;
        for (int c = 0; c < n; c++) if (has(race(g.races[c]).tech, t)) who |= 1u << (c + 1);
        u.i({(int)who});
    }
    /* what each tech, unit and building is good for: the game works this out for a new game only, and the AI uses it */
    u.r(-1, 83).z(21 * 4);
    for (const auto& [x, k] : TABLE) u.r(x, k);
    u.y({15, 0, 0});
    const auto date = [&] { u.tag("DATE").i({84}).z(76).i({-4000, 1}); };
    date();
    u.tag("PLGI").i({4, 0}).tag("PLGI").i({8, 0, 0});
    date();
    date();
    const int sx = w.x[st[0]], sy = w.y[st[0]];
    u.i({0, g.aggression});
    const size_t cn = u.p + 8;
    u.tag("CNSL").i({228, 1, -1, -1, -1}).at(cn + 144).i({5}).at(cn + 160)
        .i({sx - 2, sx + 2, sy - 4, sy + 2, 0, sx - 8, sx + 10, sy - 12, sy + 14, 0, -1, -1, -1, -1, 0, 64 * std::max(0, sx - 7), 32 * std::max(0, sy - 11)});

    /* the world */
    const int b = g.barbarians, size = size_for(g.by_map_size, w.W, w.H, tiles, n);
    u.tag("WRLD").i({2}).h(nc).tag("WRLD").i({164, lands, w.H, std::max(2, floor_int(w.mindist) - 2), n, round_int(100 * (1 - (double)tiles / w.n)), 0, w.W, -1}).i(st).r(-1, 31 - n)
        .i({w.has_land_seed ? w.land_seed : w.seed, (w.wrap ? 1 : 0) | 4});
    u.tag("WRLD").i({52, 3, 1, b, b, 1, 1, 0, 0, 3, 1, 3, 1, size});
    const Ints river = crossings(w);
    Mask sheet, index;
    textures(w, sheet, index);
    Ints top(w.n, -1);
    for (size_t k = 0; k < units.size(); k++) top[units[k].tile] = (int)k;
    const auto old = [](int k) { return k == COAST || k == SEA || k == OCEAN ? k - 2 : k == MARSH ? 8 : k == VOLC ? 6 : k; };
    for (int i = 0; i < w.n; i++) {
        const size_t p = u.p;
        const int B = w.base[i], K = w.kind(i), ov = w.hut[i] ? 32 : 0, bo = (w.bonus[i] ? 1 : 0) | (has(st, i) ? 8 : 0) | (w.snow[i] ? 16 : 0) | (w.pine[i] ? 32 : 0);
        u.tag("TILE").i({36, river[i], w.good[i], top[i]}).y({index[i], sheet[i], 0, 0, ov, old(K) << 4 | old(B), bo, 0}).i({-1}).h(-1).h(L[i] ? land.of[i] : lands + water.of[i]).h(6).h(-1).i({0});
        u.tag("TILE").i({12, ov}).y({0, K << 4 | B, 0, 0, 0, 0}).y({bo, 0}).tag("TILE").i({4, 0}).tag("TILE").i({128}).at(p + 84).i({seen[i], seen[i]}).at(p + 100).i({S[i]}).r(-1, 16).h(-1).at(p + 212);
    }
    for (int c : land.size) u.tag("CONT").i({8, 1, c});
    for (int c : water.size) u.tag("CONT").i({8, 0, c});
    for (size_t k = 0; k < GOODS.size(); k++) u.i({std::count(w.good.begin(), w.good.end(), (int)k)});

    /* 32 players: barbarians, the civs, empty places */
    for (int c = 0; c < 32; c++) {
        const size_t p = u.p;
        const bool on = c > 0 && c <= n;
        const auto A = [&](size_t o, std::initializer_list<int64_t> x) { u.at(p + o).i(x); };
        const Race* f = on ? &race(g.races[c - 1]) : nullptr;
        u.tag("LEAD").i({5532});
        const int key = 12337 + R(9);
        A(8, {c, c ? on ? f->id : -1 : 0});
        A(24, {-1});
        A(28, {on && c == 1 ? g.difficulty : 2});
        A(40, {-1, 4, -key, key + (on ? kit(c - 1).gold : 10)});
        A(140, {1});
        A(220, {-1});
        A(232, {-1});
        A(404, {5, 5});
        A(3356, {1});
        A(4508, {c <= 1 ? 0 : 1, 65280});
        if (on) {
            A(148, {known[c - 1]});
            int many = 0, civil = 0;
            for (const auto& [t, k] : army[c - 1]) {
                const size_t z = p + (t == f->king ? 282 : role(t));
                const int was = (int16_t)(u.b[z] | u.b[z + 1] << 8);
                u.at(z).h(was + k);
                many += k;
                if (t < 4) civil += k;
            }
            A(376, {many, many - civil});
            A(392, {nc, 2});
            A(4324, {color[c - 1]});
            A(4512, {65281});
        }
        if (!c) {
            A(392, {nc});
            u.at(p + 3356).y({0});
            for (int k = 1; k < 32; k++) u.y({1});
            A(4512, {65281});
        }
        u.at(p + 4892).r(-1, 96).r(0, 32).r(-1, 32).i({4, 0});
        const size_t q = p + 5540;
        u.at(q);
        /* what it has with each other player */
        if (c) for (int k = 0; k < 32; k++) { if (k && k != c) u.i({2, -1, 1, 0, 0, 0, 0}); else u.i({0}); }
        size_t e = q + 848;
        if (!c) {
            u.at(q + 626).r(-1, 83).at(q + 4429 + 8 * nc).r(-1, 2 * nc);
            e = q + 4429 + 20 * nc;
        } else if (on) {
            u.at(q + 1346).r(-1, 83);
            for (const auto& [t, k] : army[c - 1]) u.at(q + 1761 + 2 * t).h(k);
            for (int r = 0; r < 16; r++) for (int k = 0; k < n; k++) u.b[q + 2632 + 96 * r + 3 * k] = 1;
            u.at(q + 5149 + 8 * nc).r(-1, 2 * nc);
            e = q + 5149 + 20 * nc;
        }
        u.at(e).tag("CULT").i({16, 0, 0, 0, c});
        for (int k = 1; k < 3; k++) u.tag("ESPN").i({32, c, 0, 0, k, 0, 0, 0, 0});
        u.z(280).i({-1}).z(12);
    }
    for (size_t k = 0; k < units.size(); k++) {
        const size_t p = u.p;
        const Unit& v = units[k];
        const auto A = [&](size_t o, std::initializer_list<int64_t> x) { u.at(p + o).i(x); };
        u.tag("UNIT");
        A(4, {472, (int)k, w.x[v.tile], w.y[v.tile], -1, -1, v.owner, v.race, -1, v.type, 1});
        A(64, {-1});
        A(72, {-1});
        A(84, {-1, -1});
        A(152, {-1, -1, -1, -1});
        A(428, {-1, -1});
        A(440, {-1});
        A(448, {-1});
        A(456, {-1, -1});
        A(472, {2});
        u.at(p + 480).tag("IDLS").i({8, 1, 10}).r(-1, 10).at(p + 536);
    }
    u.z(256);
    for (int c = 0; c < 32; c++) u.tag("PALV").i({148, 0}).r(-1, 32).z(16);
    u.tag("HIST").i({1, all - 1, 0, -4000, n});
    for (int k = 1; k <= n; k++) u.i({k});
    u.z(12 * n);
    u.tag("TUTR").i({92}).z(92).tag("FAXX").i({88, 0}).r(-1, 8).i({1, 0}).y({1, 1, 0, 0, 0, 0, 1, 1}).z(36).tag("RPLS").i({1}).tag("RPLT").i({5, 0}).y({1, 0, 0, 0, 0, 0, 0, 0, 0})
        .tag("PEER").i({24, 0, 0, 0, -1, 0, 0});
    u.b.resize(u.p);
    return u.b;
}
