/* The map scripts: each makes a height field, land where it is above 0. */
#include "map.h"

static double pw(double x, double y) { return num::pow(x, y); }
static double sq(double x) { return num::pow(x, 2); }
static double ab(double x) { return std::fabs(x); }

/* land gets this share of the whole map, but never more than nine tenths of what the poles leave */
Field level(const World& w, const Field& h, double land) {
    const double open = 1 - (double)count(w.pole) / w.n, q = quant(h, [&](int i) { return !w.pole[i]; }, std::min(.9, land / open));
    return w.field([&](int i) { return h[i] - q; });
}
/* a height field from a mask of land */
Field shaped(const World& w, const Mask& m) { return w.field([&](int i) { return m[i] ? 1 : -1; }); }
/* how many islands there are next to the usual, from the slider's -1 to 1 */
double many(const Options& o) { return o.isles < 0 ? 1 + o.isles : 1 + 2 * o.isles; }

/* the land an ordinary game would have; the next seed's when this one has had SAME tries. The finished map keeps it tile for tile */
constexpr int SAME = 6;
static Mask ordinary(World& w, const Options& o, GameKind kind) {
    w.exact = w.has_land_seed = true;
    w.land_seed = (int)((uint32_t)o.seed + 7919u * (o.again / SAME));
    return game_land(w, w.land_seed, kind, o.water, o.land);
}
template <GameKind K> static Field vanilla(World& w, const Options& o) { return shaped(w, ordinary(w, o, K)); }

/* ---- plus maps: a main land, lands no civ starts on, two or three surprises, and islands near and far ----
 * The game's land stays as it is and the rest comes on top; other main lands leave room for the rest. */
namespace {
struct Plus {
    World& w;
    static constexpr int CRUMB = 45;
    double size, big;
    int isles = 0, lands = 0;
    Mask open, m;
    Field rough;
    Ints sea, shore;                                /* steps to land, and to water */
    double land = 0;

    double roll(double a, double b) { return a + (b - a) * w.rand(); }
    void look() {
        sea = w.dist(m);
        shore = w.dist(w.mask([&](int i) { return !m[i]; }));
    }
    void put(const Ints& t, int v) { for (int i : t) m[i] = (uint8_t)v; look(); }
    template <class F> Ints where(F f) const { Ints c; for (int i = 0; i < w.n; i++) if (open[i] && f(i)) c.push_back(i); return c; }
    /* the tiles of a round, ragged patch about c, as far as ok lets it reach */
    template <class F> Ints patch(int c, double size, F ok) const {
        const double R = std::sqrt(size * 2 / num::PI);
        if (!ok(c)) return {};
        Ints t{c};
        Mask seen(w.n);
        seen[c] = 1;
        for (size_t q = 0; q < t.size(); q++) for (const Ints& b : w.nb) {
            const int j = b[t[q]];
            if (j >= 0 && !seen[j] && gap(w, j, c) < R * (1 + .8 * rough[j]) && ok(j)) { seen[j] = 1; t.push_back(j); }
        }
        return t;
    }
    /* an island of about this size, this many steps from other land */
    Ints rise(double size, double from, double to, double keep = .6) {
        const Ints c = where([&](int i) { return !m[i] && sea[i] >= from && sea[i] <= to; });
        for (int t = 0; t < 40 && !c.empty(); t++) {
            const Ints q = patch(pick(w, c), size, [&](int i) { return open[i] && sea[i] >= 3; });
            if (q.size() >= std::max(4., size * keep)) { put(q, 1); return q; }
        }
        return {};
    }
    /* a crooked strip from one tile to another */
    Ints strip(int a, int b, double wide) {
        const double from = (double)w.x[a] / w.W, X = w.dx(b, from) * w.H, Y = w.y[b] - w.y[a], n = num::hypot(X, Y), bend = roll(-.25, .25) * n;
        Ints t;
        for (int i = 0; i < w.n; i++) {
            if (!open[i]) continue;
            const double x = w.dx(i, from) * w.H, y = w.y[i] - w.y[a], u = (x * X + y * Y) / n / n;
            if (u < -.05 || u > 1) continue;
            const double v = (y * X - x * Y) / n - bend * num::sin(num::PI * u);
            if (ab(v) < wide * (1 + .5 * rough[i])) t.push_back(i);
        }
        return t;
    }
    int pieces() const { int k = 0; for (int v : w.label(m).size) k += v > 2; return k; }

    bool inland() {
        const double s = std::max(28., land * roll(.03, .05)), R = std::sqrt(s * 2 / num::PI) * .7;
        for (int t = 0; t < 3; t++) {
            const Ints c = where([&](int i) { return shore[i] >= 2 + R; });
            if (c.empty()) continue;
            const Ints q = patch(pick(w, c), s, [&](int i) { return shore[i] >= 3; });
            if (q.size() < 25) continue;
            put(q, 0);
            return true;
        }
        return false;
    }
    bool lakes() {
        const Ints c = where([&](int i) { return shore[i] >= 4 && !w.off[i]; });
        if (c.empty()) return false;
        const int at = pick(w, c);
        const Mask old = m;
        int k = 0;
        for (int t = 0; t < 9; t++) {
            const Ints s = where([&](int i) { return gap(w, i, at) < 15 && shore[i] >= 3; });
            if (s.empty()) break;
            const int from = pick(w, s);
            const double size = roll(4, 9);
            const Ints q = patch(from, size, [&](int i) { return shore[i] >= 2; });
            if (q.size() > 2) { put(q, 0); k++; }
        }
        if (k < 4) { m = old; look(); return false; }
        return true;
    }
    /* a long peninsula, or a gulf as deep */
    bool reach() {
        const bool out = w.rand() < .5;
        const Ints far = out ? sea : shore, near = out ? shore : sea;
        const Ints a = where([&](int i) { return near[i] == 1 && !w.off[i]; }), b = where([&](int i) { return far[i] >= (out ? 5 : 4); });
        if (a.empty() || b.empty()) return false;
        for (int k = 0; k < 60; k++) {
            const int p = pick(w, a), q = pick(w, b);
            const double d = gap(w, p, q);
            if (d < 13 || d > 26) continue;
            Ints t;
            for (int i : strip(p, q, out ? 1.9 : 1.7)) if ((bool)m[i] != out) t.push_back(i);
            const int was = pieces();
            if (t.size() < 14 || std::any_of(t.begin(), t.end(), [&](int i) { return far[i] > 14 || w.off[i]; })) continue;
            const Mask old = m;
            put(t, out ? 1 : 0);
            if (pieces() == was && (out || std::all_of(t.begin(), t.end(), [&](int i) { return sea[i] > 0; }))) return true;
            m = old;
            look();
        }
        return false;
    }
    bool bridge() {
        const Areas a = w.label(m);
        Mask from = w.mask([&](int i) { return a.of[i] == 1; });
        int mine = 1;
        if (!w.lands.empty()) { from.assign(w.n, 0); for (int i : w.lands[0]) from[i] = 1; mine = a.of[w.lands[0][0]]; }
        if (a.size.size() < 2) return false;
        Ints prev(w.n, -1), q;
        Mask seen = from;
        for (int i = 0; i < w.n; i++) if (from[i]) q.push_back(i);
        int end = -1;
        for (size_t h = 0; h < q.size() && end < 0; h++) for (const Ints& b : w.nb) {
            const int j = b[q[h]];
            if (j < 0 || seen[j] || !open[j]) continue;
            seen[j] = 1;
            prev[j] = q[h];
            if (!m[j]) q.push_back(j);
            else if (a.of[j] != mine && a.size[a.of[j]] >= CRUMB) { end = j; break; }
        }
        Ints t;
        if (end >= 0) for (int i = prev[end]; i >= 0 && !from[i]; i = prev[i]) t.push_back(i);
        if (t.size() < 2 || t.size() > 16) return false;
        /* a ragged edge, so that tiles that only touch at corners join along a side */
        const Ints path = t;
        for (int i : path) { const int j = w.nb[w.rand() < .5 ? kNE : kSE][i]; if (j >= 0 && open[j] && !m[j]) t.push_back(j); }
        put(t, 1);
        for (int i : t) w.off[i] = 1;
        return true;
    }
    bool volcanoes() {
        for (int t = 0; t < 40; t++) {
            const Ints c = where([&](int i) { return !m[i] && sea[i] >= 4; });
            if (c.empty()) continue;
            int i = pick(w, c);
            double a = roll(0, 2 * num::PI);
            const double turn = roll(-.35, .35);
            const Mask old = m;
            Ints cones;
            for (int k = 0; k < 6 && i >= 0 && open[i] && sea[i] >= 4; k++) {
                const Ints q = patch(i, roll(4, 9), [&](int j) { return open[j] && sea[j] >= 3; });
                if (q.size() < 4) break;
                put(q, 1);
                cones.push_back(i);
                a += turn;
                int x = round_int(w.x[i] + 9 * num::cos(a));
                const int y = round_int(w.y[i] + 9 * num::sin(a));
                if ((x + y) % 2) x++;
                i = w.at(x, y);
            }
            if (cones.size() < 4) { m = old; look(); continue; }
            w.cones = cones;
            return true;
        }
        return false;
    }
    bool make_valley() {
        for (double R : {9., 7.5, 6.}) {
            const Ints c = where([&](int i) { return shore[i] >= R * .7 + 1 && !w.off[i]; });
            if (c.empty()) continue;
            w.valley.c = pick(w, c);
            w.valley.R = R;
            w.valley.way = roll(0, 2 * num::PI);
            return true;
        }
        return false;
    }
    bool surprise(const std::string& k) {
        return k == "inland" ? inland() : k == "lakes" ? lakes() : k == "reach" ? reach() : k == "bridge" ? bridge() : k == "volcanoes" ? volcanoes() : make_valley();
    }

    Field make(const Options& o, const std::function<Field(double)>& main, const std::vector<std::string>& pool) {
        const auto some = [](const Ints& t) { return !t.empty(); };
        size = w.n / 5000.;
        lands = size < .5 ? 1 : 1 + floor_int(w.rand() * 3);
        isles = round_int(std::max(6., num::round(15 * size)) * many(o));
        big = std::min(1.4, std::max(.7, std::sqrt(size)));
        open = w.mask([&](int i) { return !w.pole[i] && (w.wrap || (w.x[i] > 3 && w.x[i] < w.W - 4)); });
        rough = w.noise(8, 4, .6);
        const Field h = main(std::max(.08, o.land - (lands * 75 * big + isles * 11) / w.n));
        const Areas a = w.label(w.mask([&](int i) { return h[i] > 0; }));
        m = w.mask([&](int i) { return a.of[i] >= 0 && (w.exact || (a.size[a.of[i]] >= CRUMB && open[i])); });
        look();
        w.plus = true;
        w.off.assign(w.n, 0);
        for (int k = 0; k < lands; k++) {
            const double s = roll(48, 100) * big, R = std::sqrt(s * 2 / num::PI) * .6;
            Ints t = rise(s, 3 + R, 999);
            if (t.empty()) t = rise(s, 3, 999, .5);
            if (t.empty()) t = rise(45 * big, 3, 999, .5);
            if (t.empty()) continue;
            for (int i : t) w.off[i] = 1;
            w.lands.push_back(t);
        }
        land = count(m);
        const size_t want = 2 + (w.rand() < .5 ? 1 : 0);
        for (const std::string& k : shuffle(w, pool)) {
            if (w.surprises.size() >= want) break;
            if (surprise(k)) w.surprises.push_back(k);
        }
        for (int k = 0; k < isles; k++) {
            if (k % 2) { if (!some(rise(roll(6, 30), 8, 999))) rise(roll(5, 14), 4, 999); }
            else if (!some(rise(roll(4, 14), 4, 5))) rise(roll(4, 10), 3, 7, .4);
        }
        return shaped(w, m);
    }
};
}  // namespace

static Field plus(World& w, const Options& o, const std::function<Field(double)>& main, const std::vector<std::string>& pool) {
    Plus p{w, 0, 0, 0, 0, {}, {}, {}, {}, {}, 0};
    return p.make(o, main, pool);
}
/* what the surprises need of the ground: the valley's ring of mountains with one or two ways in, and the volcanoes */
static Climate sights(World& w) {
    Climate c;
    c.paint = [&w] {
        const Field u = w.random(), v = w.random();
        const auto put = [&](int i, int over) { w.base[i] = G; w.over[i] = over; w.snow[i] = w.pine[i] = w.bonus[i] = 0; };
        if (w.valley.c >= 0) {
            const int c = w.valley.c;
            const double way = w.valley.way;
            std::vector<double> ways{way};
            if (w.seed % 2 == 0) ways.push_back(way + 2.6);
            for (int i = 0; i < w.n; i++) {
                const double d = gap(w, i, c) / w.valley.R;
                if (d >= 1 || !w.is_land(i)) continue;
                const double t = num::atan2(w.y[i] - w.y[c], w.dx(i, (double)w.x[c] / w.W) * w.H);
                const bool pass = std::any_of(ways.begin(), ways.end(), [&](double a) { return ab(pmod(t - a + num::PI, 2 * num::PI) - num::PI) < .32; });
                if (d < .62) {
                    put(i, u[i] < .15 ? FOR : -1);
                    if (w.over[i] < 0 && v[i] < .6) w.bonus[i] = 1;
                } else put(i, pass ? -1 : u[i] < .85 ? MTN : HILL);
            }
        }
        for (int i : w.cones) if (w.is_land(i)) put(i, VOLC);
    };
    return c;
}
template <GameKind K> static Field game_plus(World& w, const Options& o) {
    return plus(w, o, [&](double) { return shaped(w, ordinary(w, o, K)); }, K == ARCHIPELAGO ? std::vector<std::string>{"bridge", "volcanoes", "valley", "lakes", "reach"}
        : std::vector<std::string>{"inland", "bridge", "valley", "volcanoes", "lakes", "reach"});
}
static Field oval(World& w, const Options& o) {
    return plus(w, o, [&](double land) {
        const Field n = w.noise(4, 6, .55);
        const double a = (double)w.W / w.H;
        const int k = 6 + floor_int(w.rand() * 4);
        const double t0 = w.rand();
        struct Bay { double u, to, wide; };
        std::vector<Bay> bays;
        for (int j = 0; j < k; j++) {
            const double r1 = w.rand(), r2 = w.rand(), r3 = w.rand();
            bays.push_back({2 * num::PI * (t0 + (j + .5 * r1) / k), .42 + .25 * r2, .07 + .07 * r3});
        }
        return level(w, w.field([&](int i) {
            const double X = w.dx(i, .5) / a / .47, Y = w.yy(i) / .97, r = num::hypot(X, Y), t = num::atan2(Y, X);
            double cut = 0;
            for (const Bay& b : bays) {
                const double d = ab(pmod(t - b.u + num::PI, 2 * num::PI) - num::PI) * r;
                if (r > b.to) cut = std::max(cut, pos(1 - d / (b.wide * (.4 + 1.6 * (r - b.to)) / .6)));
            }
            return .9 - r + .2 * n[i] - 1.2 * cut;
        }), land);
    }, {"inland", "bridge", "valley", "volcanoes", "lakes"});
}

static Field terra(World& w, const Options& o) {
    const Field n = w.noise(3, 6, .6), m = w.noise(2.1, 3), e = w.noise(6, 3);
    const int s = w.seed % 7;
    const double a = (double)w.W / w.H, f = o.land;
    w.old = w.mask([&](int i) { return ab(w.dx(i, .3)) < .335 * a; });
    const Field h = w.field([&](int i) {
        const double yy = w.yy(i);
        return w.old[i] ? 1.7 * n[i] + .5 * m[i] - 1.3 * pw(ab(w.dx(i, .3) / (.33 * a)), 3) - 1.2 * pw(ab(yy), 4)
            : 1.7 * n[i] - 1.5 * pw(ab((w.dx(i, .8) / a + .16 * m[i] + .05 * num::sin(yy * 3 + s)) / .17), 2.5) - 1.1 * pw(ab(yy), 5);
    });
    const int A = count(w.old);
    const double qo = quant(h, [&](int i) { return w.old[i]; }, std::min(.85, f * .68 * w.n / A)), qn = quant(h, [&](int i) { return !w.old[i]; }, std::min(.85, f * .32 * w.n / (w.n - A)));
    return w.field([&](int i) {
        const double gap = ab(ab(w.dx(i, .3) / a) - .335);
        return gap < .025 ? -1 : h[i] - (w.old[i] ? qo : qn) - pos(.09 + .05 * e[i] - gap) * 14;
    });
}
static Field inland_sea(World& w, const Options& o) {
    const Field n = w.noise(3, 6, .55);
    const double a = (double)w.W / w.H;
    return level(w, w.field([&](int i) {
        const double yy = w.yy(i);
        return 1.3 * n[i] + std::min(num::hypot(w.dx(i, .5) / a / .36, yy / .72) - 1, .5) - (w.wrap ? 1.4 * pos(.035 - ab(w.dx(i, 0) / a)) / .035 : 0);
    }), o.land);
}
static Field fractal(World& w, const Options& o) {
    const Field n = w.noise(2.2, 7, .62);
    return level(w, w.field([&](int i) { return n[i] - 2.5 * pos(w.lat(i) - .82); }), o.land);
}
static Field lakes(World& w, const Options& o) {
    const Field n = w.noise(9, 4, .55), m = w.noise(3, 3);
    return level(w, w.field([&](int i) { return -std::max(n[i] * 1.25, n[i] + .45 * m[i]); }), o.land);
}
/* the nearest of these tiles, measured in R */
static Field nearest(const World& w, const Ints& c, double R) {
    return w.field([&](int i) { double d = HUGE_VAL; for (int j : c) d = std::min(d, gap(w, i, j) / R); return d; });
}
/* one home island a civ, spread out, then chains between them */
static Field islands(World& w, const Options& o) {
    const double fine = std::sqrt(std::max(1. / 3, many(o)));
    const Field n = w.noise(8 * fine, 4, .6), r = w.noise(3.2 * fine, 3, .5, true);
    const double home = std::min(o.land * w.n * .55 / o.civs, 110.), R = std::sqrt(home / num::PI * 2);
    Ints c;
    for (int t = 0; (int)c.size() < o.civs; t++) {
        const int i = floor_int(w.rand() * w.n);
        if (w.lat(i) > .74) continue;
        const double far = t < 4000 ? 1.45 * std::sqrt(w.n * 2 * .74 / o.civs) * .62 * (1 - t / 5000.) : 0;
        if (std::all_of(c.begin(), c.end(), [&](int j) { return gap(w, i, j) >= far; })) c.push_back(i);
    }
    const Field ds = nearest(w, c, R);
    w.homes = c;
    const Field s = w.field([&](int i) { return .9 * r[i] + .9 * n[i] - 3 * pos(w.lat(i) - .84) - 1.3 * pos(1 - ab(ds[i] - 1.45) / .35); });
    const double q = quant(s, [&](int i) { return ds[i] > 1.2; }, std::max(.02, (o.land * w.n - home * o.civs) / w.n));
    return w.field([&](int i) { return ds[i] < 1.15 ? 1.02 + .38 * n[i] - ds[i] : s[i] - q; });
}
static Field mirror(World& w, const Options& o) {
    const Field n = w.noise(3.2, 6, .58), m = w.noise(1.7, 2);
    return level(w, w.field([&](int i) { return n[i] + .5 * m[i] - 1.3 * pos(w.lat(i) - .8) * 4; }), o.land);
}
static Field small_continents(World& w, const Options& o) {
    const int k = std::max(4, round_int(o.civs * .8));
    const double room = std::sqrt(w.W * w.H * .8 / k);
    const Field n = w.noise(5, 5, .58);
    Ints c;
    for (int t = 0; (int)c.size() < k; t++) {
        const int i = floor_int(w.rand() * w.n);
        if (w.lat(i) < .8 && std::all_of(c.begin(), c.end(), [&](int j) { return gap(w, i, j) >= room * .85 * (1 - t / 3000.); })) c.push_back(i);
    }
    std::vector<double> size;
    for (int q = 0; q < k; q++) size.push_back(.8 + .45 * w.rand());
    return level(w, w.field([&](int i) {
        double a = 9, b = 9;
        for (int q = 0; q < k; q++) { const double d = gap(w, i, c[q]) / room / size[q]; if (d < a) { b = a; a = d; } else if (d < b) b = d; }
        return 1.1 * n[i] + 1 - 1.7 * a - 1.8 * pos(.24 - (b - a)) / .24 - 2 * pos(w.lat(i) - .85) * 5;
    }), o.land);
}
static Field hemispheres(World& w, const Options& o) {
    const Field n = w.noise(3.2, 6, .58), isl = w.noise(9, 3);
    const double a = (double)w.W / w.H, off = w.wrap ? w.rand() : .25;
    const auto far = [&](int i) { return std::min(ab(w.dx(i, off)), ab(w.dx(i, pmod(off + .5, 1.)))) / a; };
    const Field h = w.field([&](int i) { return 1.15 * n[i] - 1.5 * pw(far(i) / .185, 3) - 1.6 * pw(w.lat(i), 6); });
    const Mask west = w.mask([&](int i) { return ab(w.dx(i, off)) / a < .25; });
    const double half = w.n * o.land * .47;
    w.region.assign(west.begin(), west.end());
    double q[2];
    for (int z = 0; z < 2; z++) q[z] = quant(h, [&](int i) { return west[i] == z; }, half / (z ? count(west) : w.n - count(west)));
    const Field l = w.field([&](int i) { return far(i) > .222 ? -1 : h[i] - q[west[i]]; });
    const Ints d = w.dist(w.mask([&](int i) { return l[i] > 0; }));
    const double more = .05 * many(o), e = more ? quant(isl, [&](int i) { return d[i] >= 3; }, more) : 9;
    return w.field([&](int i) { return l[i] > 0 ? l[i] : d[i] >= 3 && isl[i] > e ? .05 : std::min(l[i], -.01); });
}
static Field ring(World& w, const Options& o) {
    const int k = std::max(3, std::min(o.civs, 12));
    const Field n = w.noise(5, 5, .55);
    const double ph = w.rand() * 2 * num::PI, a = (double)w.W / w.H;
    const Field X = w.field([&](int i) { return w.dx(i, .5) / a / .5; }), Y = w.field([&](int i) { return w.yy(i); }), r = w.field([&](int i) { return num::hypot(X[i], Y[i]); });
    const auto no = [&](int i) { return r[i] < .26 || ab(X[i]) > .95; };
    const Field h = w.field([&](int i) { return no(i) ? -9 : .42 * n[i] + .21 + .085 * num::cos(k * num::atan2(Y[i], X[i]) + ph) - ab(r[i] - .66); });
    const double q = quant(h, [](int) { return true; }, o.land);
    return w.field([&](int i) { return no(i) ? -1 : std::max(h[i] - q, .035 - ab(r[i] - .66 - .05 * n[i])); });
}

const std::vector<std::array<const char*, 2>> MIDDLES = {{"sea", "Sea"}, {"tundra", "Tundra"}, {"mountains", "Mountains"}, {"desert", "Desert"}, {"gold", "Gold rush"}};
static Field donut(World& w, const Options& o) {
    const Field n = w.noise(3.5, 6, .55);
    const double a = (double)w.W / w.H;
    const Field r = w.field([&](int i) { return num::hypot(w.dx(i, .5) / a / .5, w.yy(i)) + .12 * n[i]; });
    w.middle = MIDDLES[floor_int(w.rand() * MIDDLES.size())][0];
    for (const auto& m : MIDDLES) if (o.middle == m[0]) w.middle = m[0];
    w.heart = r;
    w.off = w.mask([&](int i) { return r[i] < .4; });
    return level(w, w.field([&](int i) { return w.middle == "sea" && r[i] < .36 ? -9 : .95 - r[i] + .35 * n[i] * pos(r[i] - .45); }), o.land);
}
static Climate donut_climate(World& w) {
    Climate c;
    c.lat = w.field([&](int i) { return .02 + .75 * w.lat(i); });
    c.moist = Field(w.n, .24);
    c.paint = [&w] {
        const Field u = w.random(), v = w.random();
        const std::string& m = w.middle;
        const auto high = [](int over) { return over == HILL || over == MTN || over == VOLC; };
        const auto put = [&](int i, int base, int over) { w.base[i] = high(over) ? G : base; w.over[i] = over; w.snow[i] = w.pine[i] = w.bonus[i] = 0; };
        for (int i = 0; i < w.n; i++) {
            const double r = w.heart[i];
            if (!w.is_land(i) || r >= .36) continue;
            if (m == "mountains") {
                if (r < .28) put(i, G, u[i] < .72 ? MTN : u[i] < .76 ? VOLC : HILL);
                else if (u[i] < .6) put(i, G, HILL);
            } else if (m == "gold") {
                put(i, G, u[i] < .45 ? HILL : -1);
                if (w.over[i] < 0 && v[i] < .6) w.bonus[i] = 1;
            } else if (!high(w.over[i])) {
                if (m == "desert") put(i, D, -1);
                if (m == "tundra") { put(i, T, u[i] < .25 ? FOR : -1); if (u[i] < .25) w.pine[i] = 1; }
            }
        }
    };
    return c;
}
static Field four_corners(World& w, const Options& o) {
    const Field n = w.noise(4, 6, .55), e = w.noise(5, 3);
    const double a = (double)w.W / w.H;
    const Field X = w.field([&](int i) { return w.dx(i, .5) / a / .5 + .05 * e[i]; }), Y = w.field([&](int i) { return w.yy(i) + .08 * e[i]; });
    double at[4];
    for (double& v : at) v = .4 + .2 * w.rand();
    w.region.assign(w.n, 0);
    for (int i = 0; i < w.n; i++) w.region[i] = (X[i] > 0 ? 1 : 0) + (Y[i] > 0 ? 2 : 0);
    const auto bridge = [&](int i) {
        return (ab(X[i]) < .16 && ab(ab(Y[i]) - at[Y[i] > 0 ? 1 : 0]) < .045) || (ab(Y[i]) < .16 && ab(ab(X[i]) - at[X[i] > 0 ? 3 : 2]) < .035);
    };
    const Field h = w.field([&](int i) {
        return .6 * n[i] + .35 - 3 * pos(.13 - std::min(ab(X[i]), ab(Y[i]))) / .12 - 1.2 * pos(.42 - num::hypot(X[i], Y[i])) - 3 * pos(ab(X[i]) - .86) / .1 - 2 * pos(ab(Y[i]) - .9) / .1;
    });
    const double q = quant(h, [](int) { return true; }, o.land);
    return w.field([&](int i) { return bridge(i) ? std::max(.05, h[i] - q) : std::min(ab(X[i]), ab(Y[i])) < .05 ? -1 : h[i] - q; });
}
static Field north_south(World& w, const Options& o) {
    const Field n = w.noise(3.2, 6, .57), b = w.noise(2.5, 4);
    const double a = (double)w.W / w.H;
    w.belt = w.field([&](int i) { return (w.yy(i) + .3 * b[i]) / .17; });
    w.off = w.mask([&](int i) { return ab(w.belt[i]) < 1.25; });
    w.region.assign(w.n, 0);
    for (int i = 0; i < w.n; i++) w.region[i] = w.belt[i] > 0;
    return level(w, w.field([&](int i) {
        return 1.1 * n[i] - 1.5 * pw(ab(w.dx(i, .5) / a / .47), 3.5) - 1.1 * pw(w.lat(i), 7) + (ab(w.belt[i]) < 1.3 ? .7 : 0) * pos(1 - pw(w.dx(i, .5) / a / .45, 4));
    }), o.land);
}
static Climate north_south_climate(World& w) {
    const Field p = w.noise(5, 2);
    Climate c;
    c.lat = w.field([&](int i) { return .1 + .85 * w.lat(i); });
    c.moist = w.field([&](int i) { return ab(w.belt[i]) < 1 ? p[i] > .3 ? .3 : -1 : .2; });
    c.high = w.field([&](int i) { return ab(w.belt[i]) < .55 ? p[i] > .3 ? -.8 : .65 : -.1; });
    return c;
}
static Field tiny_islands(World& w, const Options& o) {
    const Field n = w.noise(13 * std::sqrt(std::max(1. / 3, many(o))), 3, .6);
    const double R = std::sqrt(34 / num::PI * 2);
    Ints c;
    for (int t = 0; (int)c.size() < o.civs; t++) {
        const int i = floor_int(w.rand() * w.n);
        if (w.lat(i) < .78 && std::all_of(c.begin(), c.end(), [&](int j) { return gap(w, i, j) >= 1.2 * std::sqrt(w.n * 1.5 / o.civs) * (1 - t / 5000.); })) c.push_back(i);
    }
    w.homes = c;
    w.own = true;
    const Field d = nearest(w, c, R);
    w.region.assign(w.n, 0);
    for (int i = 0; i < w.n; i++) for (int z = 0; z < (int)c.size(); z++) if (gap(w, i, c[z]) < gap(w, i, c[w.region[i]])) w.region[i] = z;
    const double moat = o.again > 2 ? 1.3 + 3 / R : 1.6;
    const Mask sea = w.mask([&](int i) { return d[i] > moat && !w.pole[i] && w.lat(i) <= .93; });
    const double q = quant(n, [&](int i) { return sea[i]; }, std::max(.03, (o.land * w.n - 34 * o.civs) / count(sea)));
    /* where the others keep growing into the home islands, the sea round those gets wider and the civs keep to them */
    if (o.again > 2) w.off = w.mask([&](int i) { return d[i] >= 1.3; });
    return w.field([&](int i) { return d[i] < 1.3 ? 1 + .45 * n[i] - d[i] : d[i] < moat || w.lat(i) > .93 ? -1 : n[i] - q; });
}
static Field highlands(World& w, const Options& o) {
    const Field n = w.noise(5, 4, .55), m = w.noise(2.5, 3);
    return level(w, w.field([&](int i) { return -n[i] - .7 * m[i] - 1.5 * pos(w.lat(i) - .9) * 4; }), o.land);
}
static Climate highlands_climate(World& w) {
    const Field r = w.noise(5, 4, .5, true);
    Climate c;
    c.high = w.field([&](int i) { return .9 * r[i]; });
    c.moist = Field(w.n, .14);
    c.peaks = 2.3;
    c.hills = 1.7;
    return c;
}
static Field great_plains(World& w, const Options& o) {
    const Field n = w.noise(3, 6, .55), b = w.noise(3, 3);
    const double a = (double)w.W / w.H;
    w.east = w.field([&](int i) { return w.dx(i, .5) / a + .5 + .16 * b[i]; });
    return level(w, w.field([&](int i) { return .95 * n[i] - 1.4 * pw(ab(w.dx(i, .5) / a / .48), 5) - 1.1 * pw(w.lat(i), 6); }), o.land);
}
static Climate great_plains_climate(World& w) {
    const Field& e = w.east;
    Climate c;
    c.lat = w.field([&](int i) { return .52 + .3 * w.lat(i); });
    c.temp = Field(w.n, .05);
    c.moist = w.field([&](int i) { return e[i] < .3 ? .12 : e[i] < .7 ? -.02 : .42; });
    c.high = w.field([&](int i) { return e[i] < .24 ? 1 : e[i] < .3 ? .3 : -.35; });
    c.peaks = .75;
    c.trees = w.field([&](int i) { return e[i] > .72 ? .3 : e[i] > .3 ? -.2 : .1; });
    return c;
}
static Field sandstorm(World& w, const Options& o) {
    const Field n = w.noise(3, 6, .57);
    return level(w, w.field([&](int i) { return n[i] - 2.5 * pos(w.lat(i) - .84); }), o.land);
}
static Climate sandstorm_climate(World& w) {
    const Field g = w.noise(6, 3);
    const double q = quant(g, [](int) { return true; }, .36);
    Climate c;
    c.lat = w.field([&](int i) { return .1 + .5 * w.lat(i); });
    c.moist = w.field([&](int i) { return g[i] > q ? .3 : -1; });
    c.rivers = 1.5;
    return c;
}
static Field rainforest(World& w, const Options& o) {
    const Field n = w.noise(3.2, 6, .57);
    return level(w, w.field([&](int i) { return n[i] - 2.5 * pos(w.lat(i) - .84); }), o.land);
}
static Climate rainforest_climate(World& w) {
    Climate c;
    c.lat = w.field([&](int i) { return .4 * w.lat(i); });
    c.temp = Field(w.n, .16);
    c.moist = Field(w.n, .42);
    c.trees = Field(w.n, .12);
    c.rivers = 2;
    return c;
}
static Field ice_age(World& w, const Options& o) {
    const Field n = w.noise(3, 6, .6);
    return level(w, w.field([&](int i) { return 1.2 * n[i] - 1.5 * pos(w.lat(i) - .88) * 4 + .25 * num::exp(-sq(w.lat(i) / .3)); }), o.land);
}
static Climate ice_age_climate(World& w) {
    Climate c;
    c.lat = w.field([&](int i) { return std::min(1., .3 + 1.4 * w.lat(i)); });
    c.moist = Field(w.n, .2);
    c.trees = Field(w.n, -.04);
    return c;
}
static Field tilted_axis(World& w, const Options& o) {
    const Field n = w.noise(2.8, 6, .6);
    return level(w, w.field([&](int i) { return n[i] - 2.5 * pos(w.lat(i) - .85); }), o.land);
}
static Climate tilted_axis_climate(World& w) {
    Climate c;
    c.lat = w.field([&](int i) { return pos(.5 - .5 * w.yy(i)); });
    return c;
}
/* broad land in some parts of the world and broken land in others, with lumps that raise or sink it */
static Field shuffled(World& w, const Options&) {
    const auto roll = [&](double a, double b) { return a + (b - a) * w.rand(); };
    const double a = (double)w.W / w.H, land = roll(.22, .62);
    const double f1 = roll(1.6, 4), g1 = roll(.5, .65);
    const Field broad = w.noise(f1, 6, g1);
    const double f2 = roll(5, 11);
    const Field fine = w.noise(f2, 4, .6), where = w.noise(1.5, 2);
    const double f3 = roll(2, 4);
    const Field chain = w.noise(f3, 4, .5, true);
    const double split = roll(-.25, .35), chains = w.rand() < .35 ? roll(.25, .6) : 0, pull = roll(.2, 1.1);
    struct Lump { double x, y, r, wide; int up; };
    std::vector<Lump> lumps(floor_int(w.rand() * 8));
    for (Lump& l : lumps) { l.x = w.rand(); l.y = roll(-.75, .75); l.r = roll(.12, .45); l.wide = roll(.5, 1.5); l.up = w.rand() < .3 ? -1 : 1; }
    w.roll.odd = w.rand() < .5;
    w.roll.mid = roll(-.3, .3);
    w.roll.temp = roll(-.18, .18);
    w.roll.wet = roll(-.25, .25);
    w.roll.peaks = roll(.3, 2);
    w.roll.hills = roll(.4, 1.8);
    w.roll.rivers = roll(.4, 2);
    return level(w, w.field([&](int i) {
        const double Y = w.yy(i), t = 1 / (1 + num::exp(-9 * (where[i] - split)));
        double v = 1.3 * (broad[i] * (1 - t) + fine[i] * t) + chains * chain[i];
        for (const Lump& l : lumps) v += l.up * pull * num::exp(-((sq(w.dx(i, l.x) / a * 2 * l.wide) + sq((Y - l.y) / l.wide)) / 4 / sq(l.r)));
        return v - 10 * pos(w.lat(i) - .88);
    }), land);
}
static Climate shuffled_climate(World& w) {
    const Roll& r = w.roll;
    const Field n = w.noise(1.4, 2);
    Climate c;
    c.lat = w.field([&](int i) { return r.odd ? std::min(1., ab(.7 * w.yy(i) + 1.3 * n[i] + r.mid)) : w.lat(i); });
    c.temp = Field(w.n, r.temp);
    c.moist = Field(w.n, r.wet);
    c.peaks = r.peaks;
    c.hills = r.hills;
    c.rivers = r.rivers;
    return c;
}

/* in the order the page lists them: the ordinary game's own, then each group by the alphabet */
const std::vector<Script> SCRIPTS = {
    {"vanilla_pangaea", "Pangaea", VANILLA, 26, "One great landmass, drawn by the rules of the ordinary game.", vanilla<PANGAEA>, nullptr, 0, true},
    {"vanilla_continents", "Continents", VANILLA, 26, "Usually two continents with ocean between them, drawn by the rules of the ordinary game.", vanilla<CONTINENTS>, nullptr, 0, true},
    {"vanilla_archipelago", "Archipelago", VANILLA, 26, "Islands of all sizes, drawn by the rules of the ordinary game.", vanilla<ARCHIPELAGO>, nullptr, 0, true},
    {"archipelago", "Archipelago+", SHAPES, 26, "The islands of an ordinary Archipelago, and more besides. Some of the best lie empty. No two maps hold the same surprises.", game_plus<ARCHIPELAGO>, sights, 0, true, true, true, true},
    {"continents", "Continents+", SHAPES, 26, "The land of ordinary Continents, with unclaimed lands and islands across the water. No two hold the same surprises.", game_plus<CONTINENTS>, sights, 0, true, true, true},
    {"donut", "Donut", SHAPES, 50, "One round continent with nobody in the middle. Choose below what lies there.", donut, donut_climate},
    {"four_corners", "Four Corners", SHAPES, 50, "Four lands divided by arms of the sea, with a land bridge from each to the next. The civs are shared out evenly.", four_corners, nullptr},
    {"fractal", "Fractal", SHAPES, 33, "Unplanned shapes: could be snaking continents, could be one twisted mass.", fractal, nullptr},
    {"hemispheres", "Hemispheres", SHAPES, 36, "Two great continents of the same size, wide ocean between, and half the civs on each.", hemispheres, nullptr, 0, false, false, true},
    {"inland_sea", "Inland Sea", SHAPES, 42, "Land all round one great sea. Coasts face each other across the middle.", inland_sea, nullptr},
    {"islands", "Island Chains", SHAPES, 26, "Long arcs of islands, each civ on a home island. Everything goes by sea.", islands, nullptr, 0, false, false, true, true},
    {"lakes", "Lakes", SHAPES, 74, "Nearly all land, broken by many lakes. Little use for navies.", lakes, nullptr},
    {"mirror", "Mirror", SHAPES, 40, "Fair starts: the world is one piece repeated, so every civ gets exactly the same land.", mirror, nullptr, 0, false, false, false, false, true},
    {"north_south", "North vs South", SHAPES, 60, "One broad continent cut in two by a belt of desert and mountains with a few green passes. Half the civs live on each side.", north_south, north_south_climate},
    {"oval", "Oval+", SHAPES, 40, "One compact continent with deep bays, and more to find across the water. No two hold the same surprises.", oval, sights, 0, false, true, true},
    {"pangaea", "Pangaea+", SHAPES, 26, "The land of an ordinary Pangaea, with unclaimed lands and islands out at sea. No two hold the same surprises.", game_plus<PANGAEA>, sights, 0, true, true, true},
    {"ring", "Ring", SHAPES, 34, "A chain of lands joined end to end around a central sea. Two neighbours each, and a sea route to everyone.", ring, nullptr},
    {"shuffle", "Shuffle", SHAPES, 40, "No plan at all. The seed makes up the land, the climate, the hills, the mountains and the rivers.", shuffled, shuffled_climate, 0, false, false, false, false, false, false, 0, true},
    {"small_continents", "Small Continents", SHAPES, 31, "Many middling landmasses, each with room for a civ or two. Ships matter early.", small_continents, nullptr, 0, false, false, false, true},
    {"snake", "Snake", SHAPES, 33, "Lands of every size on one long chain, joined by bridges of land one tile wide. Hold a bridge, or build a city there and sail through.", snake, snake_climate, 46, false, false, false, true, false, false, 0.75},
    {"terra", "Terra", SHAPES, 34, "Everyone starts in the Old World. A New World lies empty across the ocean.", terra, nullptr},
    {"tiny_islands", "Tiny Islands", SHAPES, 20, "Hundreds of specks in a wide sea. Every civ has one small island and must sail for the rest.", tiny_islands, nullptr, 40, false, false, true, true},
    {"great_plains", "Great Plains", CLIMATES, 72, "Open grain and cattle country. Mountains wall off the west, and woods close in the east.", great_plains, great_plains_climate},
    {"highlands", "Highlands", CLIMATES, 76, "Mountain ranges in every direction, with settled valleys between them. Little sea.", highlands, highlands_climate},
    {"horror", "Horror", CLIMATES, 44, "Tundra, desert, mountains and volcanoes. Every capital has good land around it, and little of the rest is worth having.", harsh, horror},
    {"horror_minus", "Horror-", CLIMATES, 44, "The same bad world, and the other civs start on its good land. You don't.", harsh, horror, 0, false, false, false, false, false, true},
    {"ice_age", "Ice Age", CLIMATES, 44, "Ice has taken all but the middle of the world. Good land is a narrow belt, and everyone wants it.", ice_age, ice_age_climate},
    {"rainforest", "Rainforest", CLIMATES, 58, "Hot, wet and overgrown. Jungle covers most of the land, and great rivers run through it.", rainforest, rainforest_climate},
    {"sandstorm", "Sandstorm", CLIMATES, 64, "A desert world. Life gathers in green pockets and along the rivers, with sand between neighbours.", sandstorm, sandstorm_climate},
    {"tilted_axis", "Tilted Axis", CLIMATES, 36, "The world lies on its side: tundra in the far north, heat and jungle in the far south.", tilted_axis, tilted_axis_climate},
};

int script_at(const std::string& id) {
    for (size_t i = 0; i < SCRIPTS.size(); i++) if (id == SCRIPTS[i].id) return (int)i;
    return -1;
}
