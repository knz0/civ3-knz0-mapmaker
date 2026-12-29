/* Resources and goody huts. */
#include "map.h"

/* sparse, normal, rich and absurd: how much there is of strategic resources and luxuries, and of bonus resources */
const double AMOUNT[4] = {.6, 1, 1.6, 2.56}, FOOD[4] = {.7, 1, 1.35, 1.82};

/* Luxuries come in two pools, drawn anew for each map. Common kinds: each near about half the civs, and every civ has
 * one. Rare kinds: each near one civ in eight, for half the civs at most, and never two near one civ. Near is within
 * NEAR steps on land and nearer than to any other civ. Mirror has no pools: every civ there has the same land.
 * With o.split off there are none anywhere, and luxuries lie in clumps as in the ordinary game. */
static constexpr int NEAR = 8, ISLAND = 40;

template <class F> static Ints only(const Ints& t, F f) { Ints c; for (int i : t) if (f(i)) c.push_back(i); return c; }

template <class Free> static void spread_luxuries(World& w, const Options& o, Free free) {
    const Ints &common = w.common, &rare = w.rare;
    const int size = std::max(1, round_int(2 * AMOUNT[o.resources])), n = (int)w.starts.size();
    Ints civs(n);
    std::iota(civs.begin(), civs.end(), 0);
    std::vector<Ints> zone;
    for (const Reach& r : owned(w, NEAR)) { zone.emplace_back(); for (const auto& p : r) zone.back().push_back(p.first); }
    const auto on_map = [&](int g) { return has(w.good, g); };
    /* a group of one kind on these tiles, counting what is there; flat grass takes a new cover where nothing fits */
    const auto group = [&](const Ints& tiles, int g) {
        const Ints at = only(tiles, [&](int i) { return w.good[i] == g; });
        int n = (int)at.size(), first = n ? at[0] : -1;
        if (!n) {
            Ints c = only(tiles, [&](int i) { return free(i, g); });
            if (c.empty()) {
                const int v = *std::find_if(COVER.begin(), COVER.end(), [&](int v) { return allowed(v, g); });
                c = only(tiles, [&](int i) { return w.base[i] == G && w.over[i] < 0 && w.good[i] < 0 && !has(w.starts, i); });
                if (c.empty()) return false;
                const int i = pick(w, c);
                w.over[i] = v;
                w.bonus[i] = w.pine[i] = 0;
                c = {i};
            }
            first = pick(w, c);
            w.good[first] = g;
            n = 1;
        }
        if (n < size) {
            const Ints d = w.dist(w.only(first), 3);
            Ints more = shuffle(w, only(tiles, [&](int i) { return d[i] <= 3 && free(i, g); }));
            cut(more, size - n);
            for (int i : more) w.good[i] = g;
        }
        return true;
    };
    /* a legendary start has its common kinds already. Otherwise the first two kinds share the civs out, and each other kind goes to any half */
    std::vector<Ints> kinds(n);
    const auto add = [&](int a, int g) { if (!has(kinds[a], g)) kinds[a].push_back(g); };
    for (int a = 0; a < n; a++) for (int i : zone[a]) if (has(common, w.good[i])) add(a, w.good[i]);
    const int half = (n + 1) / 2;
    if (!o.legendary) {
        const Ints c = shuffle(w, civs);
        for (size_t k = 0; k < common.size(); k++) {
            const Ints any = k > 1 ? shuffle(w, civs) : c;
            for (int q = k == 1 ? half : 0; q < (k == 1 ? n : std::min(half, n)); q++) add(any[q], common[k]);
        }
    }
    for (int a = 0; a < n; a++) {
        bool any = false;
        for (int g : kinds[a]) any = group(zone[a], g) || any;
        if (!any) for (int g : common) if (group(zone[a], g)) break;
    }
    Ints lucky = shuffle(w, civs);
    cut(lucky, n >> 1);
    for (int r = 0; r < std::max(1, n >> 3); r++) for (int g : rare) {
        const auto k = std::find_if(lucky.begin(), lucky.end(), [&](int a) { return group(zone[a], g); });
        if (k == lucky.end()) break;
        lucky.erase(k);
    }
    /* land no civ starts on: small islands, and the rest */
    const Areas areas = w.label(w.land());
    std::vector<Ints> lands(areas.size.size()), small, large;
    for (int i = 0; i < w.n; i++) if (areas.of[i] >= 0) lands[areas.of[i]].push_back(i);
    Mask home(lands.size());
    for (int s : w.starts) home[areas.of[s]] = 1;
    for (size_t k = 0; k < lands.size(); k++) if (!home[k]) ((int)lands[k].size() <= ISLAND ? small : large).push_back(lands[k]);
    const auto missing = [&] { return only(rare, [&](int g) { return !on_map(g); }); };
    if (o.islands) {
        int left = small.empty() ? 0 : std::max({1, round_int(small.size() / 4.), w.plus ? round_int(w.n / 1250.) : 0}), placed = 0;
        Ints turn = missing();
        for (int g : shuffle(w, only(rare, on_map))) turn.push_back(g);
        const auto one = [&](const Ints& t) {
            for (size_t k = 0; k < turn.size(); k++) {
                if (!group(t, turn[k])) continue;
                std::rotate(turn.begin() + k, turn.begin() + k + 1, turn.end());
                placed++;
                return true;
            }
            return false;
        };
        for (const Ints& t : shuffle(w, small)) { if (!left) break; if (one(t)) left--; }
        if (w.plus) for (const Ints& t : w.lands) one(t);
        else if (small.size() < 4) for (const Ints& t : large) one(t);
        if (!placed) w.notes.push_back("This map has no islands for rare luxuries.");
    }
    /* common kinds where no civ is near, about as thick as elsewhere; and the rare kinds no civ has */
    Mask taken(w.n);
    for (const Ints& z : zone) for (int i : z) taken[i] = 1;
    if (o.islands) for (const Ints& t : small) for (int i : t) taken[i] = 1;
    Ints wild;
    for (int i = 0; i < w.n; i++) if (w.is_land(i) && !taken[i]) wild.push_back(i);
    for (int g : missing()) {
        const Ints f = only(wild, [&](int i) { return free(i, g); });
        if (f.empty()) continue;
        const Ints d = w.dist(w.only(pick(w, f)), 3);
        group(only(f, [&](int i) { return d[i] <= 3; }), g);
    }
    for (int k = round_int(wild.size() / 240.); k > 0; k--) {
        const int g = pick(w, common);
        const Ints f = only(wild, [&](int i) { return free(i, g); });
        if (f.empty()) continue;
        const int s = pick(w, f);
        const Ints d = w.dist(w.only(s), 3);
        Ints more = shuffle(w, only(f, [&](int i) { return i != s && d[i] <= 3; }));
        cut(more, size - 1);
        w.good[s] = g;
        for (int i : more) w.good[i] = g;
    }
}
/* which luxury kinds are near each civ */
std::vector<Ints> nearby(const World& w) {
    std::vector<Ints> r;
    for (const Reach& m : owned(w, NEAR)) {
        r.emplace_back();
        for (const auto& p : m) { const int g = w.good[p.first]; if (g >= 0 && GOODS[g].kind == LUXURY && !has(r.back(), g)) r.back().push_back(g); }
    }
    return r;
}

void resources(World& w, const Options& o) {
    enum { WHALES = 16, GAME = 17, FISH = 18, CATTLE = 19, WHEAT = 20, GOLD = 21, TROPICAL = 23, OASIS = 24 };
    const int per = w.sym ? (int)w.images(0).size() : 1, goods = (int)GOODS.size();
    const double rich = AMOUNT[o.resources];
    Mask keep(w.n);
    for (int s : w.starts) for (int i : w.images(s)) keep[i] = 1;
    const Mask sea = workable(w);
    const auto free = [&](int i, int g) { return w.good[i] < 0 && (w.is_land(i) || sea[i]) && !keep[i] && w.canon[i] == i && allowed(w.kind(i), g); };
    const auto put = [&](int g, auto where) {
        Ints c;
        for (int i = 0; i < w.n; i++) if (free(i, g) && where(i)) c.push_back(i);
        if (c.empty()) return false;
        for (int z : w.images(pick(w, c))) w.good[z] = g;
        return true;
    };
    for (int g = 0; g < goods; g++) {
        if (GOODS[g].kind != STRATEGIC) continue;
        const int want = std::max(2, round_int(GOODS[g].ratio / 100. * o.civs * .7 * rich));
        int have = 0;
        for (int i = 0; i < w.n; i++) have += w.good[i] == g && !(!w.rich.empty() && w.rich[i]);
        for (; have < want; have += per) {
            const Ints d = w.dist(w.mask([&](int i) { return w.good[i] == g; }));
            if (!put(g, [&](int i) { return d[i] >= 9; }) && !put(g, [](int) { return true; })) break;
        }
    }
    if (w.pools) spread_luxuries(w, o, free);
    else for (int g = 0; g < goods; g++) {
        if (GOODS[g].kind != LUXURY) continue;
        const int areas = o.civs >= 8 ? 2 : 1, n = std::max(1, round_int((3 + floor_int(w.rand() * 3) + (o.civs >> 3)) * rich / per / areas));
        for (int a = 0; a < areas; a++) {
            Ints c;
            for (int i = 0; i < w.n; i++) if (free(i, g)) c.push_back(i);
            if (c.empty()) break;
            const Ints d = w.dist(w.only(pick(w, c)), 5);
            for (int q = 0; q < n; q++) put(g, [&](int i) { return d[i] <= 5; });
        }
    }
    /* gold rush: gold on the hills in the middle, cattle and wheat on the grass between */
    if (w.middle == "gold") for (int i = 0; i < w.n; i++) {
        if (w.heart[i] >= .36 || w.good[i] >= 0 || !w.is_land(i)) continue;
        const int g = w.over[i] == HILL ? GOLD : w.rand() < .5 ? CATTLE : WHEAT;
        if (w.rand() < (g == GOLD ? .7 : .5) && allowed(w.kind(i), g)) w.good[i] = g;
    }
    const auto share = [](int g) { return g == WHALES ? .075 : g == FISH ? .10 : g == TROPICAL ? .14 : g == OASIS ? .10 : g == GAME ? .12 : .065; };
    for (int g = 0; g < goods; g++) {
        if (GOODS[g].kind != BONUS) continue;
        Ints c;
        for (int i = 0; i < w.n; i++) if (free(i, g)) c.push_back(i);
        int n = round_int(c.size() * share(g) * FOOD[o.resources]);
        for (int i : shuffle(w, c)) {
            if (n <= 0) break;
            if (std::any_of(w.nb.begin(), w.nb.end(), [&](const Ints& b) { return b[i] >= 0 && w.good[b[i]] == g; })) continue;
            for (int z : w.images(i)) w.good[z] = g;
            n--;
        }
    }
    /* food near every start */
    for (int s : w.starts) {
        if (w.canon[s] != s && w.sym && !has(w.starts, w.canon[s])) continue;
        const Ints m = only(works(w, s), [&](int i) { return w.is_land(i); });
        const auto holds = [&](std::initializer_list<int> k) { return std::any_of(m.begin(), m.end(), [&](int i) { return std::find(k.begin(), k.end(), w.good[i]) != k.end(); }); };
        if (holds({GAME, FISH, CATTLE, WHEAT, TROPICAL})) continue;
        const Ints c = only(m, [&](int i) { return w.good[i] < 0 && !keep[i] && allowed(w.kind(i), CATTLE); });
        if (!c.empty()) for (int z : w.images(pick(w, c))) w.good[z] = CATTLE;
        /* game in the tundra or an oasis in the desert for the player on Horror- */
        else if (s == w.mine && !holds({OASIS})) {
            const auto fits = [&](int i) { return allowed(w.kind(i), OASIS) ? OASIS : allowed(w.kind(i), GAME) ? GAME : 0; };
            const Ints q = only(m, [&](int i) { return w.good[i] < 0 && fits(i); });
            if (q.empty()) throw Fail("no room for the starts");
            const int i = pick(w, q);
            w.good[i] = fits(i);
        }
    }
}

void huts(World& w) {
    const Mask L = w.land();
    Mask st(w.n);
    for (int s : w.starts) for (int i : w.images(s)) st[i] = 1;
    const Ints far = w.dist(st);
    Ints c, got;
    for (int i = 0; i < w.n; i++) if (w.canon[i] == i && L[i] && w.over[i] != VOLC && w.over[i] != MTN && w.good[i] < 0 && far[i] > 3) c.push_back(i);
    int n = round_int(count(L) / 50. / (w.sym ? (double)w.images(0).size() : 1));
    for (int i : shuffle(w, c)) {
        if (n <= 0) break;
        if (std::any_of(got.begin(), got.end(), [&](int j) { return gap(w, i, j) < 8; })) continue;
        n--;
        for (int z : w.images(i)) { w.hut[z] = 1; got.push_back(z); }
    }
}
