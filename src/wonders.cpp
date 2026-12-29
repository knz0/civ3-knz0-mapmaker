/* Natural wonders: rich spots, each round a tile fit for a city, WONDER_CLEAR or more steps from every start. */
#include "map.h"

using Tiles = std::vector<std::pair<int, int>>;     /* tile, terrain or resource */
namespace {
struct Plan { bool ok = false; double score = 0; Tiles turn, goods; };

int how_many(int n) {
    static const int MANY[][2] = {{1800, 2}, {3200, 3}, {5000, 4}, {8450, 6}, {12800, 8}};
    int k = 0;
    while (k < 5 && MANY[k][0] < n) k++;
    if (k == 5) return round_int(n / 1600.);
    if (!k) return MANY[0][1];
    const auto &a = MANY[k - 1], &b = MANY[k];
    return round_int(a[1] + (double)(b[1] - a[1]) * (n - a[0]) / (b[0] - a[0]));
}
Ints first(Ints a, size_t n) { cut(a, n); return a; }

struct Planner {
    World& w;
    Ints wet;                                       /* steps from water */
    Areas water;

    int some(int a, int b) { return a + floor_int(w.rand() * (b - a + 1)); }
    bool flat(int i) const { return w.over[i] < 0; }
    bool lies(int i, int b, int c = -1) const { return flat(i) && (w.base[i] == b || w.base[i] == c); }
    template <class F> Ints only(const Ints& t, F f) const { Ints c; for (int i : t) if (f(i)) c.push_back(i); return c; }
    static Ints without(const Ints& t, const Ints& c) { Ints r; for (int i : t) if (!has(c, i)) r.push_back(i); return r; }
    static Tiles all(const Ints& t, int v) { Tiles r; for (int i : t) r.push_back({i, v}); return r; }
    static void add(Tiles& a, const Tiles& b) { a.insert(a.end(), b.begin(), b.end()); }

    /* k tiles side by side out of these */
    Ints bunch(const Ints& t, int k) {
        if ((int)t.size() < k) return {};
        for (int n = 0; n < 4; n++) {
            Ints s{pick(w, t)};
            for (size_t h = 0; h < s.size() && (int)s.size() < k; h++) {
                const int i = s[h];
                for (int way : shuffle(w, Ints{0, 1, 2, 3, 4, 5, 6, 7})) {
                    const int j = w.nb[way][i];
                    if ((int)s.size() < k && has(t, j) && !has(s, j)) s.push_back(j);
                }
            }
            if ((int)s.size() == k) return s;
        }
        return {};
    }
    Tiles food(const Ints& t, int n) {
        Tiles r;
        for (int i : shuffle(w, t)) {
            const int g = w.over[i] == JUN ? 23 : w.over[i] == FOR || lies(i, T) ? 17 : lies(i, P) ? 20 : lies(i, G) ? w.rand() < .5 ? 19 : 20 : -1;
            if (g >= 0 && allowed(w.kind(i), g)) r.push_back({i, g});
        }
        cut(r, n);
        return r;
    }

    Plan gold(const Ints& t) {
        Plan p;
        const int k = some(3, 5);
        const Ints c = bunch(t, k);
        if (c.empty()) return p;
        const Tiles f = food(without(t, c), some(2, 4));
        if (f.size() < 2) return p;
        p.ok = true;
        p.score = only(c, [&](int i) { return w.over[i] == HILL; }).size() + f.size();
        p.turn = all(c, HILL);
        p.goods = all(c, 21);
        add(p.goods, f);
        return p;
    }
    /* whales keep to the sea, fish go anywhere near land */
    Plan fishing(const Ints& sea) {
        Plan p;
        const Ints c = shuffle(w, only(sea, [&](int i) { return (w.base[i] == COAST || w.base[i] == SEA) && water.size[water.of[i]] > 20; }));
        const int n = some(5, 7);
        const Ints deep = first(only(c, [&](int i) { return w.base[i] == SEA; }), some(2, 3));
        if ((int)c.size() < n + 1 || deep.empty()) return p;
        p.ok = true;
        p.score = c.size() + 4 * deep.size();
        p.goods = all(deep, 16);
        add(p.goods, all(first(without(c, deep), n - deep.size()), 18));
        return p;
    }
    Plan lake(const Ints& t, const Ints& sea) {
        Plan p;
        const Ints c = sea.empty() ? only(t, [&](int i) { return !w.river[i] && wet[i] > 2; }) : Ints{};
        const int n = some(5, 8);
        if ((int)c.size() < n + 4) return p;
        Ints s{pick(w, c)};
        for (size_t h = 0; h < s.size(); h++) for (int k : shuffle(w, Ints{kNE, kSE, kSW, kNW})) {
            const int j = w.nb[k][s[h]];
            if ((int)s.size() < n && has(c, j) && !has(s, j)) s.push_back(j);
        }
        if ((int)s.size() < n) return p;
        p.ok = true;
        p.score = (double)only(t, [&](int i) { return lies(i, P, G); }).size();
        p.turn = all(s, COAST);
        const Ints fish = shuffle(w, s);
        p.goods = all(first(fish, some(2, 4)), 18);
        return p;
    }
    Plan iron(const Ints& t) {
        Plan p;
        const Ints c = bunch(t, some(3, 4));
        if (c.empty()) return p;
        p.ok = true;
        p.score = only(c, [&](int i) { return w.over[i] == HILL || w.over[i] == MTN; }).size() + w.rand();
        for (size_t k = 0; k < c.size(); k++) p.turn.push_back({c[k], w.over[c[k]] == HILL || k == 1 ? HILL : MTN});
        p.goods = all(c, 1);
        return p;
    }
    Plan oil(const Ints& t) {
        Plan p;
        const Ints dry = bunch(only(t, [&](int i) { return lies(i, D, T); }), some(3, 4)), c = !dry.empty() ? dry : bunch(only(t, [&](int i) { return w.base[i] == G; }), 3);
        if (c.empty()) return p;
        p.ok = true;
        p.score = (dry.empty() ? 0 : 9) + w.rand();
        if (dry.empty()) p.turn = all(c, MARSH);
        p.goods = all(c, 4);
        return p;
    }
    Plan luxury(const Ints& t) {
        Plan p;
        const Ints kinds = w.pools ? w.rare : luxuries();
        const int g = pick(w, kinds), v = *std::find_if(COVER.begin(), COVER.end(), [&](int v) { return allowed(v, g); });
        const Ints c = bunch(t, some(4, 5));
        if (c.empty()) return p;
        const Ints fit = only(c, [&](int i) { return allowed(w.kind(i), g); });
        p.ok = true;
        p.score = fit.size() + w.rand();
        p.turn = all(without(c, fit), v);
        p.goods = all(c, g);
        return p;
    }
    Plan oasis(const Ints& t) {
        Plan p;
        const Ints c = shuffle(w, only(t, [&](int i) { return lies(i, D); })), f = only(t, [&](int i) { return w.over[i] == FP; });
        if (c.size() < 5) return p;
        p.ok = true;
        p.score = c.size() + 3 * std::min<double>(f.size(), 3);
        p.goods = all(first(c, some(3, 4)), 24);
        add(p.goods, all(first(f, 3), 20));
        return p;
    }
    Plan plan(const std::string& kind, const Ints& land, const Ints& sea) {
        return kind == "gold" ? gold(land) : kind == "fishing" ? fishing(sea) : kind == "lake" ? lake(land, sea) : kind == "iron" ? iron(land)
            : kind == "oil" ? oil(land) : kind == "luxury" ? luxury(land) : oasis(land);
    }
};
}  // namespace

/* shapes the ground and plans what lies there; the resources go down once the starts have theirs */
void place_wonders(World& w) {
    using Kinds = std::vector<std::string>;
    const Ints far = w.dist(w.start_mask());
    const Areas areas = w.label(w.land());
    Mask home(areas.size.size());
    for (int s : w.starts) home[areas.of[s]] = 1;
    const Mask water = w.mask([&](int i) { return !w.is_land(i); });
    Planner make{w, w.dist(water), w.label(water, true)};
    const auto lost = [&](int i) { return !home[areas.of[i]] || (w.plus && w.off[i]); };
    Ints spots;
    for (int i = 0; i < w.n; i++) if (w.is_land(i) && far[i] > WONDER_CLEAR && w.over[i] != MTN && w.over[i] != VOLC && w.over[i] != MARSH) spots.push_back(i);
    const Kinds kinds = shuffle(w, Kinds{"gold", "fishing", "lake", "iron", "oil", "luxury", "oasis"});
    Kinds used;
    const int n = how_many(w.n);
    for (int k = 0, miss = 0; k < n && miss < 4; k++) {
        Ints free, there;
        for (int i : spots) {
            if (!w.is_land(i) || std::any_of(w.wonders.begin(), w.wonders.end(), [&](const Wonder& z) { return gap(w, z.at, i) < 12; })) continue;
            free.push_back(i);
            if (lost(i) == (k % 2 == 0)) there.push_back(i);
        }
        Kinds order, again;
        for (const std::string& q : kinds) (has(used, q) ? again : order).push_back(q);
        for (const std::string& q : shuffle(w, again)) order.push_back(q);
        Plan best;
        Wonder wonder;
        for (const Ints* from : {&there, &free}) {
            for (const std::string& kind : order) {
                Ints tried = shuffle(w, *from);
                cut(tried, 70);
                for (int s : tried) {
                    Ints land, sea;
                    for (int i : works(w, s)) {
                        if (far[i] < WONDER_CLEAR) continue;
                        if (!w.is_land(i)) sea.push_back(i);
                        else if (w.over[i] != VOLC && (w.hold.empty() || !w.hold[i])) land.push_back(i);
                    }
                    const Plan p = make.plan(kind, land, sea);
                    if (p.ok && (!best.ok || p.score > best.score)) { best = p; wonder = {kind, s, p.goods, false}; }
                }
                if (best.ok) break;
            }
            if (best.ok) break;
        }
        if (!best.ok) { miss++; continue; }
        for (const auto& [i, v] : best.turn) {
            if (v == COAST) { w.base[i] = COAST; w.over[i] = -1; }
            else { if (!(v == FOR && w.base[i] == T)) w.base[i] = G; w.over[i] = v; }
            w.bonus[i] = w.snow[i] = 0;
            w.pine[i] = v == FOR && w.base[i] == T;
        }
        if (!has(used, wonder.kind)) used.push_back(wonder.kind);
        if (used.size() == kinds.size()) used.clear();
        wonder.lost = lost(wonder.at);
        w.wonders.push_back(wonder);
    }
    fix(w);
    tidy(w);
}

void enrich(World& w) {
    w.rich.assign(w.n, 0);
    const Mask sea = workable(w);
    for (const Wonder& z : w.wonders) for (const auto& [i, g] : z.goods)
        if (w.good[i] < 0 && allowed(w.kind(i), g) && (w.is_land(i) || sea[i])) { w.good[i] = g; w.rich[i] = 1; }
}
