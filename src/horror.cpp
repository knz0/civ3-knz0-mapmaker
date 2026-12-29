/* Horror: bad ground, with good land round the capitals and in a few pockets between them. */
#include "map.h"

static constexpr int HOME_STEPS = 3, EXILE = 6;

Field harsh(World& w, const Options& o) {
    w.civs = o.civs;
    w.frost = .52 - .3 * o.tundra;
    w.minus = SCRIPTS[o.script].minus;
    const Field n = w.noise(3, 6, .58), m = w.noise(1.5, 2);
    return level(w, w.field([&](int i) { return n[i] + .4 * m[i] - 2.5 * pos(w.lat(i) - .86); }), o.land);
}

bool is_bad(const World& w, int i) {
    return w.over[i] == MTN || w.over[i] == VOLC || ((w.base[i] == D || w.base[i] == T) && w.over[i] != FP);
}

static void paint(World& w, const Field& cold, const Field& good, const Field& ridge, const Field& hill, const Field& u, const Field& v) {
    const Mask L = w.land();
    const Areas a = w.label(L);
    const Ints shore = w.dist(w.mask([&](int i) { return !L[i]; }));
    const int land = count(L);
    Ints fit;
    for (int i = 0; i < w.n; i++)
        if (L[i] && shore[i] >= 2 && a.size[a.of[i]] >= std::max(60., .25 * land / w.civs) && w.y[i] > 5 && w.y[i] < w.H - 6) fit.push_back(i);
    if ((int)fit.size() < w.civs) throw Fail("no room for the starts");
    /* homes far apart: each as far as can be from the ones before it, best of a few beginnings */
    Ints homes;
    double most = -1;
    for (int t = 0; t < 6; t++) {
        Ints s{pick(w, fit)};
        Field near = w.field([&](int i) { return gap(w, i, s[0]); });
        double least = 99;
        while ((int)s.size() < w.civs) {
            int b = fit[0];
            double d = -1;
            for (int i : fit) { const double q = near[i] * (.85 + .15 * u[i]); if (q > d) { d = q; b = i; } }
            least = std::min(least, near[b]);
            s.push_back(b);
            for (int i : fit) near.set(i, std::min(near[i], gap(w, i, b)));
        }
        if (least > most) { most = least; homes = s; }
    }
    /* on Horror- one of the loneliest homes is the player's, and nothing good grows near it */
    if (w.minus) {
        std::vector<std::pair<double, int>> alone;
        for (size_t k = 0; k < homes.size(); k++) {
            double d = 999;
            for (size_t q = 0; q < homes.size(); q++) if (q != k) d = std::min(d, gap(w, homes[k], homes[q]));
            alone.push_back({d, (int)k});
        }
        std::stable_sort(alone.begin(), alone.end(), [](const auto& a, const auto& b) { return a.first > b.first; });
        const int k = alone[floor_int(w.rand() * std::ceil(alone.size() / 3.))].second;
        w.exile = homes[k];
        homes.erase(homes.begin() + k);
        w.dry = w.mask([&](int i) { return gap(w, i, w.exile) < 11; });
    }
    Field home(w.n, 99);
    w.region.assign(w.n, 0);
    for (size_t k = 0; k < homes.size(); k++) for (int i = 0; i < w.n; i++) {
        const double d = gap(w, i, homes[k]);
        if (d < home[i]) { home.set(i, d); w.region[i] = (int)k; }
    }
    w.each = true;
    w.old = w.mask([&](int i) { return home[i] <= 2.3; });
    w.hold = w.mask([&](int i) { return home[i] <= 3; });
    const auto dry = [&](int i) { return !w.dry.empty() && w.dry[i]; };
    const Mask out = w.mask([&](int i) { return L[i] && home[i] > 5 && !dry(i); });
    const Field warm = w.field([&](int i) { return w.lat(i) + .35 * cold[i]; });
    const double q = quant(good, [&](int i) { return out[i]; }, .2), high = quant(ridge, [&](int i) { return out[i]; }, .3);
    const auto near = [&](int i) { return home[i] < 4.4 + .8 * hill[i]; };
    const auto rise = [&](int i) { w.base[i] = G; w.over[i] = u[i] < .2 ? VOLC : MTN; w.pine[i] = w.bonus[i] = 0; };
    for (int i = 0; i < w.n; i++) {
        if (!L[i]) continue;
        w.snow[i] = w.pine[i] = w.bonus[i] = 0;
        w.over[i] = -1;
        if (near(i) || (good[i] > q && !dry(i))) {
            w.base[i] = v[i] < .3 ? P : G;
            if (home[i] > 1.5) {
                if (hill[i] > .22) w.over[i] = HILL;
                else if (hill[i] < -.2) w.over[i] = FOR;
                else if (u[i] < .3 && w.base[i] == G) w.bonus[i] = 1;
            }
            continue;
        }
        w.base[i] = warm[i] > w.frost ? T : D;
        /* cold and hot ground cannot touch: mountains stand between them */
        if (ridge[i] > high || std::fabs(warm[i] - w.frost) < .035) { rise(i); if (w.over[i] == MTN && warm[i] > w.frost - .07) w.snow[i] = 1; }
        else if (w.base[i] == T && hill[i] > .2) { w.over[i] = FOR; w.pine[i] = 1; }
    }
    fix(w);
    tidy(w);
    /* and where that still turned the ground to grass, a mountain takes its place */
    for (int i = 0; i < w.n; i++) if (L[i] && !near(i) && (good[i] <= q || dry(i)) && !is_bad(w, i)) rise(i);
}
Climate horror(World& w) {
    const Field cold = w.noise(2.4, 3), good = w.noise(6, 5, .6), ridge = w.noise(4.5, 5, .55, true), hill = w.noise(9, 3), u = w.random(), v = w.random();
    w.worth = good;
    Climate c;
    c.rivers = .6;
    c.paint = [=, &w] { paint(w, cold, good, ridge, hill, u, v); };
    return c;
}

/* The player's start on Horror-: bad ground all round, and a good pocket EXILE steps or more away that no other civ is
 * nearer to. A seafaring civ's is by the sea. */
void exile(World& w, const Options& o) {
    const Mask sea = o.sail ? coastal(w) : Mask(w.n);
    const bool must = o.sail && o.again < EASY;
    const Areas a = w.label(w.land());
    const auto walk = [&](int i) { return w.is_land(i) && w.over[i] != VOLC; };
    const Ints others = w.dist(w.start_mask()), theirs = w.dist(w.start_mask(), 999, walk);
    Ints spots;
    for (int i = 0; i < w.n; i++)
        if ((w.base[i] == D || w.base[i] == T) && w.over[i] < 0 && !w.river[i] && gap(w, i, w.exile) < 7 && a.size[a.of[i]] >= 60 && others[i] >= 9 && w.y[i] > 5 && w.y[i] < w.H - 6) spots.push_back(i);
    Ints order = shuffle(w, spots);
    if (must && std::none_of(spots.begin(), spots.end(), [&](int i) { return sea[i]; })) throw Fail("no room for the starts");
    std::stable_sort(order.begin(), order.end(), [&](int a, int b) { return sea[a] > sea[b]; });
    cut(order, 30);
    for (int s : order) {
        if (around(w, s).size() < 16) continue;
        const Ints d = w.dist(w.only(s), 12, walk), near = w.dist(w.only(s), EXILE - 1);
        Ints mids;
        for (int i = 0; i < w.n; i++) if (d[i] > EXILE && d[i] <= EXILE + 4 && near[i] > EXILE && theirs[i] > d[i] + 2 && w.is_land(i)) mids.push_back(i);
        if (mids.empty()) continue;
        const int mid = pick(w, mids);
        const Ints round = w.dist(w.only(mid), 2);
        const Field u = w.random();
        const Mask pocket = w.mask([&](int i) { return round[i] <= 2 && near[i] >= EXILE && w.is_land(i) && theirs[i] > d[i] && !(!w.source.empty() && w.source[i]); });
        if (count(pocket) < 8) continue;
        for (int i = 0; i < w.n; i++) {
            if (!w.is_land(i)) continue;
            if (pocket[i]) {
                if (!is_bad(w, i)) continue;
                w.base[i] = G;
                w.over[i] = u[i] < .25 ? HILL : u[i] < .4 ? FOR : -1;
                w.bonus[i] = u[i] > .7;
                w.snow[i] = w.pine[i] = 0;
            } else if (near[i] < EXILE && !is_bad(w, i)) { w.base[i] = G; w.over[i] = MTN; w.snow[i] = w.pine[i] = w.bonus[i] = 0; }
        }
        w.pocket = pocket;
        w.mine = s;
        fix(w);
        tidy(w);
        if (w.base[s] != D && w.base[s] != T) continue;
        if (must && !sea[s]) break;
        for (int i : w.starts) w.mindist = std::min(w.mindist, gap(w, i, s));
        w.starts.push_back(s);
        return;
    }
    throw Fail("no room for the starts");
}

/* how much of the land more than HOME_STEPS from every start is good */
struct Share { double good; int all; Ints steps; };
static Share share(const World& w) {
    Share s{0, 0, w.dist(w.start_mask(), HOME_STEPS + 1)};
    int good = 0;
    for (int i = 0; i < w.n; i++) if (w.is_land(i) && s.steps[i] > HOME_STEPS) { s.all++; good += !is_bad(w, i); }
    s.good = (double)good / s.all;
    return s;
}
double good_share(const World& w) { return share(w).good; }

/* after rivers and promises have changed the ground, the best bad ground turns good or the poorest good ground bad until the share is right */
void harden(World& w) {
    const Ints mine = w.mine < 0 ? Ints(w.n, 9999) : w.dist(w.only(w.mine), EXILE - 1);
    for (int t = 0; t < 8; t++) {
        const Share s = share(w);
        const int k = round_int((s.good - (GOOD_LEAST + GOOD_MOST) / 2) * s.all);
        if (std::abs(k) <= s.all * .006) break;
        Ints c;
        for (int i = 0; i < w.n; i++)
            if (w.is_land(i) && s.steps[i] > HOME_STEPS && is_bad(w, i) == (k < 0) && w.good[i] < 0 && !(!w.hold.empty() && w.hold[i]) && !(!w.pocket.empty() && w.pocket[i]) && mine[i] >= EXILE && w.over[i] != VOLC) c.push_back(i);
        std::stable_sort(c.begin(), c.end(), [&](int a, int b) { return k > 0 ? w.worth[a] < w.worth[b] : w.worth[b] < w.worth[a]; });
        cut(c, std::abs(k));
        for (int i : c) {
            if (k > 0) w.over[i] = MTN;
            else w.over[i] = w.over[i] == MTN ? HILL : w.over[i] == FOR ? FOR : w.river[i] && w.base[i] == D ? FP : -1;
            if (w.over[i] != FP) w.base[i] = G;
            w.snow[i] = w.pine[i] = w.bonus[i] = 0;
        }
        fix(w);
        tidy(w);
    }
}
