/* Where the civs begin, and what each is promised near its start. */
#include "map.h"

/* land a unit can walk to in this many moves (diagonals count as one), volcanoes excluded, nearest first */
Reach around(const World& w, int s, int steps) {
    thread_local Mask seen;
    if ((int)seen.size() != w.n) seen.assign(w.n, 0);
    Reach q{{s, 0}};
    seen[s] = 1;
    for (size_t h = 0; h < q.size(); h++) {
        const auto [i, d] = q[h];
        if (d >= steps) continue;
        for (const Ints& b : w.nb) {
            const int j = b[i];
            if (j >= 0 && !seen[j] && w.is_land(j) && w.over[j] != VOLC) { seen[j] = 1; q.push_back({j, d + 1}); }
        }
    }
    for (const auto& p : q) seen[p.first] = 0;
    q.erase(q.begin());
    return q;
}
/* for each start, the land around it that is nearer to it than to any other */
std::vector<Reach> owned(const World& w, int far) {
    std::vector<Reach> reach;
    for (int s : w.starts) reach.push_back(around(w, s, far));
    Ints steps(w.n, INT_MAX), owner(w.n, -1);
    for (int a = 0; a < (int)reach.size(); a++) for (const auto& [i, d] : reach[a]) if (d < steps[i]) { steps[i] = d; owner[i] = a; }
    for (int a = 0; a < (int)reach.size(); a++) reach[a].erase(std::remove_if(reach[a].begin(), reach[a].end(), [&](const auto& p) { return owner[p.first] != a; }), reach[a].end());
    return reach;
}
/* two out, without the far corners north, south, east and west */
std::vector<int> works(const World& w, int s) {
    std::vector<int> t;
    for (int x = -3; x <= 3; x++) for (int y = -3; y <= 3; y++) {
        if ((!x && !y) || (x + y) % 2 || std::abs(x) + std::abs(y) > 4) continue;
        const int i = w.at(w.x[s] + x, w.y[s] + y);
        if (i >= 0) t.push_back(i);
    }
    return t;
}
/* the tiles some city could work; the game lets no one found a city on mountains, volcanoes or marsh */
Mask workable(const World& w) {
    Mask m(w.n);
    for (int s = 0; s < w.n; s++) if (w.is_land(s) && w.over[s] != MTN && w.over[s] != VOLC && w.over[s] != MARSH) for (int i : works(w, s)) m[i] = 1;
    return m;
}
Mask coastal(const World& w) {
    const Areas a = w.label(w.mask([&](int i) { return !w.is_land(i); }), true);
    return w.mask([&](int i) { return w.is_land(i) && std::any_of(w.nb.begin(), w.nb.end(), [&](const Ints& b) { return b[i] >= 0 && !w.is_land(b[i]) && a.size[a.of[b[i]]] > 20; }); });
}
/* one for each seafaring civ, and most of them on Snake */
int shores(const Options& o) { return std::min(o.civs, std::max(o.coast, (int)std::ceil(o.civs * SCRIPTS[o.script].coast))); }

void starts(World& w, const Options& o) {
    static const double WORTH[] = {1, 3.2, 3.6, .8, 4.5, 2.2, .6, 2, .8, .8, 0, 1.5, 1.1, .8};
    const Field t = w.field([&](int i) { return WORTH[w.kind(i)] + (w.river[i] ? .8 : 0) + (w.bonus[i] ? .6 : 0); });
    const Field near = w.field([&](int i) { double s = 2 * t[i]; for (const Ints& b : w.nb) if (b[i] >= 0) s += t[b[i]]; return s; });
    const Field val = w.field([&](int i) { double s = near[i]; for (const Ints& b : w.nb) if (b[i] >= 0) s += near[b[i]] / 8; return s; });
    const Mask L = w.land();
    const Areas areas = w.label(L);
    const int land = count(L);
    const double room = !w.homes.empty() ? 14 : std::min(60., std::max(20., .5 * land / o.civs));
    Ints c;
    for (int i = 0; i < w.n; i++)
        if (w.canon[i] == i && (w.base[i] == P || w.base[i] == G) && w.over[i] < 0 && areas.size[areas.of[i]] >= room && (w.old.empty() || w.old[i]) && (w.off.empty() || !w.off[i])
            && w.y[i] > 2 && w.y[i] < w.H - 3 && around(w, i).size() >= 12) c.push_back(i);
    const int need = shores(o);
    const Mask sea = need ? coastal(w) : Mask(w.n);
    if (w.sym) {
        const int all = (int)w.images(0).size();
        int best = -1;
        double top = 0, apart = 0;
        for (int i : c) {
            const std::vector<int> im = w.images(i);
            double d = 99;
            for (size_t a = 1; a < im.size(); a++) d = std::min(d, gap(w, i, im[a]));
            const double s = std::min(d, 16.) * 3 + val[i];
            if (d >= 6 && (best < 0 || sea[i] > sea[best] || (sea[i] == sea[best] && s > top))) { best = i; top = s; apart = d; }
        }
        if (best < 0) throw Fail("no room for the starts");
        Ints im;
        for (int i : w.images(best)) if (!has(im, i)) im.push_back(i);
        w.mindist = apart;
        w.starts = shuffle(w, im);
        cut(w.starts, o.civs);
        w.spare = all - o.civs;
        return;
    }
    if ((int)c.size() < o.civs) throw Fail("no room for the starts");
    std::vector<double> vs;
    for (int i : c) vs.push_back(val[i]);
    std::sort(vs.begin(), vs.end());
    const double least = vs[floor_int(vs.size() * (w.each || (w.own && o.again > 2) ? 0 : !w.homes.empty() ? .1 : .4))], lo = vs.front(), hi = vs.back();
    Ints k;
    for (int i : c) if (val[i] >= least) k.push_back(i);
    if ((int)k.size() < o.civs * 3) k = c;
    if (k.size() > 1600 && !w.each) { k = shuffle(w, k); cut(k, 1600); }
    /* after the N places any civ may take come more by the sea, for those that need it */
    const int N = (int)k.size();
    if (need) {
        Mask had(w.n);
        for (int i : k) had[i] = 1;
        Ints more;
        for (int i : c) if (sea[i] && !had[i]) more.push_back(i);
        const size_t step = std::max(1, (int)std::ceil(more.size() / 800.));
        for (size_t q = 0; q < more.size(); q += step) k.push_back(more[q]);
    }
    const int M = (int)k.size();
    std::vector<double> V;
    for (int i : k) V.push_back((val[i] - lo) / (hi - lo + 1e-9));
    const auto dist = [&](int a, int b) { return gap(w, k[a], k[b]); };
    const auto wet = [&](int a) { return (int)sea[k[a]]; };
    const double ideal = 1.25 * std::sqrt((std::string(SCRIPTS[o.script].id) == "terra" ? .68 : 1) * land * 2 / o.civs);
    /* where a world is divided, each part gets its share of the civs */
    Ints part, parts{0};
    for (int i : k) part.push_back(w.region.empty() ? 0 : w.region[i]);
    if (!w.region.empty()) {
        Ints all;
        std::vector<int> once(*std::max_element(part.begin(), part.end()) + 1);
        for (int z : part) if (!once[z]++) all.push_back(z);
        parts = shuffle(w, all);
    }
    const auto share = [&](int z) { return (o.civs + (int)parts.size() - 1 - (int)(std::find(parts.begin(), parts.end(), z) - parts.begin())) / (int)parts.size(); };
    if ((w.own || w.each) && (int)parts.size() < o.civs) throw Fail("no room for the starts");
    Ints best;
    double top = 0, apart = 0;
    for (int trial = 0; trial < 8; trial++) {
        Ints ch{floor_int(w.rand() * N)};
        /* from[a][i]: how far the a-th choice is from each place */
        std::vector<std::vector<double>> from;
        const auto measure = [&](int b) { std::vector<double> d(M); for (int i = 0; i < M; i++) d[i] = dist(i, b); return d; };
        from.push_back(measure(ch[0]));
        Field dm(N);
        for (int i = 0; i < N; i++) dm.set(i, from[0][i]);
        std::vector<int> taken(parts.empty() ? 1 : *std::max_element(parts.begin(), parts.end()) + 1);
        std::vector<char> shut(taken.size());
        while ((int)ch.size() < o.civs) {
            if (!w.region.empty()) {
                std::fill(taken.begin(), taken.end(), 0);
                for (int a : ch) taken[part[a]]++;
                for (int z : parts) shut[z] = taken[z] >= share(z);
            }
            int b = 0;
            double s = -1;
            for (int i = 0; i < N; i++) {
                if (shut[part[i]]) continue;
                const double q = dm[i] * (.75 + .25 * V[i]);
                if (q > s) { s = q; b = i; }
            }
            ch.push_back(b);
            from.push_back(measure(b));
            for (int i = 0; i < N; i++) dm.set(i, std::min(dm[i], from.back()[i]));
        }
        /* how near the nearest choice but the a-th is to each place, at most 99 */
        std::vector<double> d(M);
        const auto others = [&](int a, int n) {
            std::fill(d.begin(), d.end(), 99.);
            for (int z = 0; z < (int)ch.size(); z++) if (z != a) for (int i = 0; i < n; i++) d[i] = std::min(d[i], from[z][i]);
        };
        for (int r = 0; r < 3; r++) for (int a = 0; a < (int)ch.size(); a++) {
            int b = ch[a];
            double s = -1;
            others(a, N);
            for (int i = 0; i < N; i++) {
                if (part[i] != part[ch[a]]) continue;
                const double q = std::min(d[i], ideal) * (.6 + .4 * V[i]);
                if (q > s) { s = q; b = i; }
            }
            if (b != ch[a]) { ch[a] = b; from[a] = measure(b); }
        }
        /* while too few are by the sea, the civ that loses least by it moves there */
        int dry = need;
        for (int a : ch) dry -= wet(a);
        for (; dry > 0; dry--) {
            int who = -1, to = 0;
            double s = 0;
            for (int a = 0; a < (int)ch.size(); a++) {
                if (wet(ch[a])) continue;
                others(a, M);
                for (int i = 0; i < M; i++) {
                    if (!wet(i) || part[i] != part[ch[a]]) continue;
                    const double q = std::min(d[i], ideal) * (.6 + .4 * V[i]);
                    if (who < 0 || q > s) { s = q; who = a; to = i; }
                }
            }
            if (who < 0) break;
            ch[who] = to;
            from[who] = measure(to);
        }
        double md = 99, mv = 1;
        for (size_t z = 0; z < ch.size(); z++) { mv = std::min(mv, V[ch[z]]); for (size_t y = 0; y < z; y++) md = std::min(md, dist(ch[z], ch[y])); }
        const double s = md * (.5 + .5 * mv);
        if (best.empty() || s > top) { top = s; apart = md; best = ch; }
    }
    if (apart < 5) throw Fail("no room for the starts");
    int by_sea = 0;
    for (int a : best) by_sea += wet(a);
    if (by_sea < need && o.again < EASY) throw Fail("no room for the starts");
    w.mindist = apart;
    for (int& a : best) a = k[a];
    w.starts = shuffle(w, best);
    if (w.own) {
        Ints isles;
        for (int i : w.starts) if (!has(isles, areas.of[i])) isles.push_back(areas.of[i]);
        if ((int)isles.size() < o.civs) throw Fail("no room for the starts");
    }
}

/* Each promise is kept on land nearer to that civ than to any other, in steps it can walk.
 * Strategic balance: each resource in o.strategics within three. Legendary start: o.luxuries different kinds, the first
 * within two steps, where the first city can work it, up to the fourth within five, and the rest within eight. Where
 * the land has no place for one, a tile becomes a hill, or woods for a luxury that hills cannot hold. */
int reach_of(int k) { return k == 0 ? 2 : k < 4 ? 5 : 8; }
static Ints strategics(const Options& o) { return o.balance ? o.strategics : Ints{}; }
static std::vector<Reach> promised(const World& w, const Options& o) { return owned(w, o.legendary ? reach_of(o.luxuries - 1) : BALANCE_STEPS); }

/* what flat grass can become to hold a resource: between them these hold every luxury and strategic kind */
const Ints COVER = {HILL, FOR, JUN, MARSH};
Ints luxuries() { Ints k; for (size_t i = 0; i < GOODS.size(); i++) if (GOODS[i].kind == LUXURY) k.push_back((int)i); return k; }

void balance(World& w, const Options& o) {
    struct Want { int good, steps; };               /* good -1: a luxury */
    const Ints kinds = w.pools && o.luxuries <= (int)w.common.size() ? w.common : luxuries();
    for (int round = 0; round < 12; round++) {
        bool changed = false;
        std::fill(w.good.begin(), w.good.end(), -1);
        Mask st(w.n);
        for (int s : w.starts) for (int i : w.images(s)) st[i] = 1;
        const std::vector<Reach> mine = promised(w, o);
        std::vector<Ints> first;
        for (int s : w.starts) first.push_back(works(w, s));
        for (int a = 0; a < (w.sym ? 1 : (int)w.starts.size()); a++) {
            Reach land;
            for (const auto& p : mine[a]) if (!st[p.first]) land.push_back(p);
            const Reach tiles = shuffle(w, land);
            const Ints lux = shuffle(w, kinds);
            Ints used;
            const auto can_be = [&](const Want& n) { if (n.good >= 0) return Ints{n.good}; Ints k; for (int g : lux) if (!has(used, g)) k.push_back(g); return k; };
            const auto free = [&](const Want& n) {
                Ints t;
                for (const auto& [i, d] : tiles) if (d <= n.steps && w.good[i] < 0 && (n.good >= 0 || n.steps > reach_of(0) || has(first[a], i))) t.push_back(i);
                return t;
            };
            const auto can = [&](const Want& n) {
                const Ints k = can_be(n);
                Ints t;
                for (int i : free(n)) if (std::any_of(k.begin(), k.end(), [&](int g) { return allowed(w.kind(i), g); })) t.push_back(i);
                return t;
            };
            std::vector<Want> want;
            for (int g : strategics(o)) want.push_back({g, BALANCE_STEPS});
            if (o.legendary) for (int k = 0; k < o.luxuries; k++) want.push_back({-1, reach_of(k)});
            /* the pickiest first, so that saltpeter does not take the only hill */
            while (!want.empty()) {
                std::vector<std::pair<int, Want>> order;
                for (const Want& n : want) order.push_back({(int)can(n).size(), n});
                std::stable_sort(order.begin(), order.end(), [](const auto& p, const auto& q) { return p.first != q.first ? p.first < q.first : p.second.steps < q.second.steps; });
                want.clear();
                for (const auto& p : order) want.push_back(p.second);
                const Want n = want.front();
                want.erase(want.begin());
                Ints c = can(n);
                const Ints k = can_be(n);
                if (c.empty()) {
                    Ints all, flat;
                    for (int i : free(n)) if (w.hold.empty() || !w.hold[i]) { all.push_back(i); if (w.over[i] != MTN && w.over[i] != HILL && w.base[i] != T) flat.push_back(i); }
                    if (!flat.empty()) all = flat;
                    int cover = -1;
                    for (int v : COVER) if (cover < 0 && std::any_of(k.begin(), k.end(), [&](int g) { return allowed(v, g); })) cover = v;
                    if (all.empty() || cover < 0) throw Fail("no room for the strategic balance");
                    const int t = pick(w, all);
                    for (int z : w.images(t)) { w.over[z] = cover; w.base[z] = G; w.bonus[z] = w.pine[z] = w.snow[z] = 0; }
                    changed = true;
                    c = {t};
                }
                const int i = pick(w, c), g = *std::find_if(k.begin(), k.end(), [&](int g) { return allowed(w.kind(i), g); });
                used.push_back(g);
                for (int z : w.images(i)) w.good[z] = g;
            }
        }
        if (changed) { fix(w); tidy(w); }
        const std::vector<Promise> p = promises(w, o);
        if (std::all_of(p.begin(), p.end(), [](const Promise& q) { return q.ok; })) return;
    }
    throw Fail("the strategic balance did not settle");
}

/* how the finished map keeps the promises, civ by civ */
std::vector<Promise> promises(const World& w, const Options& o) {
    std::vector<Promise> r;
    const std::vector<Reach> mine = promised(w, o);
    for (size_t a = 0; a < mine.size(); a++) {
        Promise p;
        const Ints first = works(w, w.starts[a]);
        bool own = false;
        for (const auto& [i, d] : mine[a]) {
            const int g = w.good[i];
            if (g < 0 || !allowed(w.kind(i), g)) continue;
            const bool lux = GOODS[g].kind == LUXURY;
            auto& to = lux ? p.lux : p.near;
            const auto at = std::find_if(to.begin(), to.end(), [&](const auto& q) { return q.first == g; });
            if (at == to.end()) to.push_back({g, d}); else at->second = std::min(at->second, d);
            if (lux && has(first, i)) own = true;
        }
        p.ok = true;
        for (int g : strategics(o)) p.ok = p.ok && std::any_of(p.near.begin(), p.near.end(), [&](const auto& q) { return q.first == g && q.second <= BALANCE_STEPS; });
        if (o.legendary) {
            Ints l;
            for (const auto& q : p.lux) l.push_back(q.second);
            std::sort(l.begin(), l.end());
            p.ok = p.ok && own && (int)l.size() >= o.luxuries;
            for (int k = 0; k < o.luxuries && p.ok; k++) p.ok = l[k] <= reach_of(k);
        }
        r.push_back(p);
    }
    return r;
}
