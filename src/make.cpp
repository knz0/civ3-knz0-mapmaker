/* From options to a finished, checked map. */
#include "map.h"

/* The sea at the poles, in rows; two rows make a tile's height. Land keeps POLE rows from the top and the bottom,
 * four tiles, and in a few scattered places comes as near as GAP rows, two tiles. */
static Mask poles(World& w) {
    constexpr int GAP = 4;
    const Field g = w.noise(9, 2);
    const auto far = [&](int i) { return std::min(w.y[i], w.H - 1 - w.y[i]); };
    const auto band = [&](int i) { return far(i) >= GAP && far(i) < POLE; };
    const auto edge = [&](int i) { return far(i) >= POLE && far(i) < POLE + 2; };
    const double open = quant(g, band, .1), jag = quant(g, edge, .6);
    return w.mask([&](int i) { return far(i) < GAP || (band(i) && g[i] <= open) || (edge(i) && g[i] < jag); });
}

/* The game's art has corners only for some terrain mixes: tundra meets only grass and coast; desert, plains, grass and
 * coast never all meet; land meets coast, not sea. What breaks that becomes grass (or coast). */
void fix(World& w) {
    Ints& b = w.base;
    for (int pass = 0; pass < 80; pass++) {
        bool bad = false;
        for (int i = 0; i < w.n; i++) {
            const int q[4] = {i, w.nb[kN][i], w.nb[kNW][i], w.nb[kNE][i]};
            int s = 0;
            for (int j : q) if (j >= 0) s |= 1 << b[j];
            const auto has = [&](int t) { return s >> t & 1; };
            const auto set = [&](int m, int to) { bad = true; for (int j : q) if (j >= 0 && m >> b[j] & 1) { if (!w.sym) b[j] = to; else for (int z : w.images(j)) b[z] = to; } };
            if (has(T) && (has(D) || has(P))) { set(1 << D | 1 << P, G); continue; }
            if (has(D) && has(P) && has(G) && has(COAST)) { set(1 << D, G); continue; }
            if ((s & 15) && (s & (1 << SEA | 1 << OCEAN))) set(1 << SEA | 1 << OCEAN, COAST);
        }
        if (!bad) return;
    }
    throw Fail("terrain did not settle");
}
void tidy(World& w) {
    for (int i = 0; i < w.n; i++) {
        if (w.base[i] != G || w.over[i] >= 0) w.bonus[i] = 0;
        if (w.over[i] == FP && w.base[i] != D) w.over[i] = -1;
        if ((w.over[i] == JUN || w.over[i] == MARSH) && w.base[i] != G) w.over[i] = -1;
    }
}

/* everything the game or the promise to the player depends on, checked on the finished map */
static const char* audit(const World& w, const Options& o) {
    Ints st = w.starts;
    std::sort(st.begin(), st.end());
    if ((int)(std::unique(st.begin(), st.end()) - st.begin()) != o.civs) return "wrong number of starts";
    if (o.again < EASY && !w.sym) {
        const Mask sea = coastal(w);
        int by = 0;
        for (int i : w.starts) by += i != w.mine && sea[i];
        Options q = o;
        if (w.minus) { q.civs--; q.coast -= o.sail; }
        if (by < shores(q)) return "too few starts by the sea";
    }
    for (int s : w.starts) if (!w.is_land(s) || w.good[s] >= 0 || w.over[s] >= 0) return "bad start";
    const Mask sea = workable(w);
    for (int i = 0; i < w.n; i++) {
        if (w.good[i] >= 0 && !w.is_land(i) && !sea[i]) return "sea resource on the wrong ground";
        if (w.good[i] >= 0 && !allowed(w.kind(i), w.good[i])) return "resource on the wrong ground";
        for (int b : {2, 8, 32, 128}) if (w.river[i] & b) { const Across a = across(b); const int q = w.nb[a.way][i]; if (q < 0 || !(w.river[q] & a.bit)) return "broken river"; }
    }
    if (o.balance || o.legendary) for (const Promise& p : promises(w, o)) if (!p.ok) return "strategic balance not met";
    if (!w.source.empty()) for (int i = 0; i < w.n; i++) if (w.source[i] && w.over[i] != MTN) return "river without its mountain";
    if (w.joined) {
        const Ints d = w.dist(w.only(w.starts[0]), 99999, [&](int i) { return w.is_land(i) && w.over[i] != VOLC; });
        for (int s : w.starts) if (d[s] == 9999) return "a start with no way out";
    }
    if (!w.worth.empty()) { const double s = good_share(w); if (s < GOOD_LEAST || s > GOOD_MOST) return "wrong share of good ground"; }
    if (w.pools) for (const Ints& k : nearby(w)) if (std::none_of(w.common.begin(), w.common.end(), [&](int g) { return has(k, g); })) return "a start without a luxury";
    return nullptr;
}

static World attempt(Options o, int seed) {
    const Script& S = SCRIPTS[o.script];
    if (S.most) o.land = std::min(o.land, (double)S.most);
    if (S.rolls) { o.tundra = o.temp = o.wet = 0; o.hills = o.mountains = o.rivers = 1; }
    const int asked = o.width;
    int W = asked;
    bool wrap = o.wrap;
    Symmetry sym;
    if (S.sym) {
        wrap = true;
        const int c = o.civs;
        sym.rot = c >= 4;
        sym.k = sym.rot ? (c + 1) / 2 : std::max(c, 2);
        W = std::max(1, round_int((double)W / (2 * sym.k))) * 2 * sym.k;
    }
    World w(W, o.height, seed, wrap, sym);
    const int n = w.n;
    w.pole = poles(w);
    Options part = o;
    part.land = o.land / 100;
    Field h = S.make(w, part);
    const Climate K = S.climate ? S.climate(w) : Climate{};
    const auto add = [](const Field& f, int i) { return f.empty() ? 0. : f[i]; };
    for (int i = 0; i < n; i++) if ((w.pole[i] && !w.exact) || (!wrap && (w.x[i] < 2 || w.x[i] >= W - 2))) h.set(i, -1);
    Mask L = w.mask([&](int i) { return h[i] > 0; });
    if (!w.exact) for (int v : {1, 0}) {
        const Areas a = w.label(w.mask([&](int i) { return L[i] == v; }));
        for (int i = 0; i < n; i++) if (a.of[i] >= 0 && a.size[a.of[i]] < 3) L[i] = !v;
    }
    const auto on = [&](int i) { return L[i] != 0; };

    /* warmth, rain and height */
    const Field lat = K.lat.empty() ? w.field([&](int i) { return w.lat(i); }) : K.lat;
    const Ints dc = w.dist(w.mask([&](int i) { return !L[i]; }));
    const Field tn = w.noise(4, 4);
    const auto warmth = [&](int i, double shift) { return 1 - num::pow(lat[i], 1.25) * 1.05 + .16 * tn[i] + .17 * shift + add(K.temp, i); };
    const Field temp = w.field([&](int i) { return warmth(i, o.temp); }), cold = w.field([&](int i) { return warmth(i, 0); });
    /* tundra from less to more, -1 to 1, whatever the temperature; at more, even the hottest map gets some */
    double frost = .2 + .3 * o.tundra;
    if (o.tundra > 0) frost = std::max(frost, -quant(w.field([&](int i) { return -cold[i]; }), on, .12 * o.tundra));
    const Field r1 = w.noise(3.4, 5, .55, true), r2 = w.noise(7, 3), r3 = w.noise(12, 3);
    const Field ridge = w.field([&](int i) { return r1[i] + .35 * r2[i] + .02 * std::min(dc[i], 5) + add(K.high, i); });
    const double qm = quant(ridge, on, .075 * o.mountains * K.peaks);
    const Mask mt = w.mask([&](int i) { return L[i] && ridge[i] > qm; });
    const Field rough = w.field([&](int i) { return ridge[i] + .55 * r3[i]; });
    const double qh = quant(rough, [&](int i) { return L[i] && !mt[i]; }, .17 * o.hills * K.hills);
    const Mask hl = w.mask([&](int i) { return L[i] && !mt[i] && rough[i] > qh; });
    const Field w1 = w.noise(3.6, 5), pa = w.noise(9, 3);
    const auto sq = [](double v) { return num::pow(v, 2); };
    const Field moist = w.field([&](int i) {
        return .62 * w1[i] + .30 * num::exp(-sq(lat[i] / .17)) - .36 * num::exp(-sq((lat[i] - .36) / .13)) - .03 * std::min(dc[i], 9) + .12 + .16 * o.wet + add(K.moist, i);
    });
    const Field j = w.noise(10, 2);
    const Ints dl = w.dist(L);
    for (int i = 0; i < n; i++) {
        if (L[i]) {
            int b = cold[i] < frost ? T : moist[i] < -.26 && temp[i] > .42 ? D : moist[i] < -.02 ? P : G;
            if (b == G && pa[i] > .3) b = P; else if (b == P && pa[i] < -.38) b = G;
            w.base[i] = b;
        } else w.base[i] = dl[i] <= 1 || (dl[i] == 2 && j[i] > .12) ? COAST : dl[i] <= 2 || (dl[i] == 3 && j[i] > -.1) ? SEA : OCEAN;
    }
    {
        const Areas a = w.label(w.mask([&](int i) { return !L[i]; }), true);
        for (int i = 0; i < n; i++) if (a.of[i] >= 0 && a.size[a.of[i]] <= 20) w.base[i] = COAST;
    }
    for (int i = 0; i < n; i++) if (mt[i] || hl[i]) { w.over[i] = mt[i] ? MTN : HILL; w.base[i] = G; }
    fix(w);

    /* what grows on it */
    const Field u1 = w.random(), u2 = w.random(), u3 = w.random(), f1 = w.noise(8, 4), f2 = w.noise(16, 2);
    for (int i = 0; i < n; i++) {
        if (mt[i] && u1[i] < .07) w.over[i] = VOLC;
        if (w.over[i] == MTN && temp[i] < .45 && u2[i] < .7) w.snow[i] = 1;
        if (!L[i] || w.over[i] >= 0) continue;
        const int b = w.base[i];
        const double f = .8 * f1[i] + .5 * f2[i] + add(K.trees, i), jt = o.wet * .08;
        if (b == G && temp[i] > .8 && moist[i] > .1 && f > -.10 - jt) w.over[i] = JUN;
        else if (b == G && moist[i] > .12 && f < -.24) w.over[i] = MARSH;
        /* tundra has pines only: without the mark the game draws leafy trees there */
        else if ((b == G && f > .14) || (b == P && f > .24) || (b == T && f > 0)) { w.over[i] = FOR; if (b == T || u2[i] < .35) w.pine[i] = 1; }
        else if (b == G && u3[i] < .27) w.bonus[i] = 1;
    }
    if (K.paint) { K.paint(); fix(w); tidy(w); }
    /* where every civ has an island of its own, one that is all hills or desert leaves its civ nowhere to start */
    if (w.own && o.again > 2) { for (int i : w.homes) { w.base[i] = G; w.over[i] = -1; w.snow[i] = w.pine[i] = 0; } fix(w); tidy(w); }
    if (o.sources) rivers_from_mountains(w, ridge, temp, o, K.rivers);
    else rivers(w, ridge, o, K.rivers * (S.thin ? 2 : 1));
    for (int i = 0; i < n; i++) if (w.river[i] && w.base[i] == D && w.over[i] < 0) w.over[i] = FP;

    if (w.minus) {
        Options rest = o;
        rest.civs--;
        rest.coast -= o.sail;
        starts(w, rest);
        exile(w, o);
    } else starts(w, o);
    if (!w.sym && o.split) {
        const Ints k = shuffle(w, luxuries());
        w.pools = true;
        w.common.assign(k.begin(), k.begin() + k.size() / 2);
        w.rare.assign(k.begin() + k.size() / 2, k.end());
    }
    const bool rich = o.wonders && !w.sym;
    if (rich) place_wonders(w);
    if (o.balance || o.legendary) balance(w, o);
    if (rich) enrich(w);
    if (!w.worth.empty()) harden(w);
    resources(w, o);
    if (o.huts) huts(w);
    if (const char* bad = audit(w, o)) throw Fail(bad);
    /* last of all, so that a seed gives the same map with and without them */
    if (!o.volcanoes) for (int& v : w.over) if (v == VOLC) v = MTN;
    if (W != asked) w.notes.push_back("Mirror needs a width it can divide evenly, so this map is " + std::to_string(W) + " wide.");
    if (w.spare) w.notes.push_back(std::to_string(o.civs) + " civs is an odd number, so one of the " + std::to_string(o.civs + w.spare) + " equal pieces has no owner.");
    w.opt = o;
    return w;
}

World generate(const Options& o) {
    std::string last;
    for (int t = 0; t < 12; t++) try {
        Options q = o;
        q.again = t;
        World w = attempt(q, (int)((uint32_t)o.seed + 7919u * t));
        w.tries = t + 1;
        return w;
    } catch (const Fail& e) { last = e.what(); }
    for (const char* part : {"room", "start", "balance"}) if (last.find(part) != std::string::npos)
        throw Fail("There is not enough good land for " + std::to_string(o.civs) + " civs on this map. Use a bigger map, " + (SCRIPTS[o.script].rolls ? "another seed" : "more land") + " or fewer civs.");
    throw Fail(last);
}
