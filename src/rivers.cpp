/* Rivers run along tile sides, from corner to corner. Corner (x,y) is the north corner of tile (x,y). A tile's river
 * marks are NE 2, SE 8, SW 32 and NW 128. */
#include "map.h"

namespace {
/* a set of corners, or a number for each */
struct Corners {
    int W, H;
    bool wrap;
    explicit Corners(const World& w) : W(w.W), H(w.H), wrap(w.wrap) {}
    int X(int x) const { return wrap ? pmod(x, W) : x; }
    int size() const { return (W + 24) * (H + 24); }
    int key(int x, int y) const { return (X(x) + 12) * (H + 24) + y + 12; }
};
struct Point { int x, y; bool operator==(const Point& p) const { return x == p.x && y == p.y; } };
constexpr int STEPS[4][2] = {{1, 1}, {-1, 1}, {1, -1}, {-1, -1}};
struct Side { int tile, bit; };

/* the two tiles along the side that leads from a corner one step this way */
std::array<Side, 2> side(const World& w, int x, int y, int sx, int sy) {
    if (sy < 0) return side(w, x + sx, y - 1, -sx, 1);
    return {{{w.at(x, y), sx > 0 ? 2 : 128}, {w.at(x + sx, y - 1), sx > 0 ? 32 : 8}}};
}
/* the four tiles round a corner: north, east, south, west */
std::array<int, 4> tiles(const World& w, int x, int y) { return {w.at(x, y - 2), w.at(x + 1, y - 1), w.at(x, y), w.at(x - 1, y - 1)}; }

int turned(int bit) { return bit == 2 ? 32 : bit == 32 ? 2 : bit == 8 ? 128 : 8; }
void spread(World& w, int t, int bit) {
    if (!w.sym) { w.river[t] |= bit; return; }
    const std::vector<int> im = w.images(t);
    for (size_t s = 0; s < im.size(); s++) {
        const int b = w.sym.rot && s % 2 ? turned(bit) : bit;
        w.river[im[s]] |= b;
        const Across a = across(b);
        const int o = w.nb[a.way][im[s]];
        if (o >= 0) w.river[o] |= a.bit;
    }
}
void draw(World& w, const Corners& c, Point from, Point to) {
    const int sx = c.X(to.x - from.x) == 1 || to.x - from.x == 1 ? 1 : -1;
    for (const Side& s : side(w, from.x, from.y, sx, to.y - from.y)) spread(w, s.tile, s.bit);
}
}  // namespace

Across across(int bit) {
    switch (bit) {
        case 2: return {kNE, 32};
        case 8: return {kSE, 128};
        case 32: return {kSW, 2};
        default: return {kNW, 8};
    }
}

/* Rivers from high ground down to the sea. */
void rivers(World& w, const Field& ridge, const Options& o, double times) {
    const bool thin = SCRIPTS[o.script].thin;
    const int apart = thin ? 2 : 3;
    const Corners c(w);
    const Mask L = w.land();
    const Ints dc = w.dist(w.mask([&](int i) { return !L[i]; }));
    const Field jit = w.noise(9, 3);
    double lo = 9;
    for (int i = 0; i < w.n; i++) lo = std::min(lo, ridge[i]);
    const Field e = w.field([&](int i) { return L[i] ? std::min(dc[i], 12) * .09 + .45 * (ridge[i] - lo) + .15 * jit[i] : -1; });
    std::vector<double> memo(c.size(), NAN);
    /* a corner's height: under 0 by the sea, 9 at the edge of the map */
    const auto elev = [&](int x, int y) {
        double& r = memo[c.key(x, y)];
        if (!std::isnan(r)) return r;
        double s = 0;
        bool wet = false;
        for (int j : {w.at(x, y - 2), w.at(x - 1, y - 1), w.at(x + 1, y - 1), w.at(x, y)}) {
            if (j < 0) return r = 9;
            if (e[j] < 0) wet = true;
            s += e[j];
        }
        return r = wet ? -1 : s / 4;
    };
    Mask used(c.size()), done(c.size());
    const int copies = w.sym ? (int)w.images(0).size() : 1, want = round_int(count(L) / 55. * (o.rivers * times) / copies);
    int made = 0;
    std::vector<std::pair<double, int>> cand;
    for (int i = 0; i < w.n; i++) if (L[i] && w.canon[i] == i) { const double h = elev(w.x[i], w.y[i]); cand.push_back({h * (.6 + .6 * w.rand()), i}); }
    std::stable_sort(cand.begin(), cand.end(), [](const auto& a, const auto& b) { return a.first > b.first; });
    for (const auto& [_, i] : cand) {
        if (made >= want) break;
        if (!w.dry.empty() && w.dry[i]) continue;
        int x = w.x[i], y = w.y[i];
        if (elev(x, y) <= (thin ? .1 : .3) || elev(x, y) >= 9) continue;
        bool near = false;
        for (int a = -apart; a <= apart && !near; a++) for (int b = -apart; b <= apart; b++) if (used[c.key(x + a, y + b)]) { near = true; break; }
        if (near) continue;
        std::vector<Point> path{{x, y}};
        std::vector<int> seen{c.key(x, y)};
        bool ok = false;
        for (int s = 0; s < 70; s++) {
            double best = HUGE_VAL;
            Point to{};
            for (const auto& [sx, sy] : STEPS) {
                const int qx = c.X(x + sx), qy = y + sy;
                if (has(seen, c.key(qx, qy))) continue;
                const double v = elev(qx, qy);
                const auto two = side(w, x, y, sx, sy);
                if (v >= 9 || two[0].tile < 0 || two[1].tile < 0) continue;
                const double cost = v + .05 * w.rand();
                if (cost < best) { best = cost; to = {qx, qy}; }
            }
            if (best > elev(x, y) + .16) break;
            x = to.x;
            y = to.y;
            path.push_back(to);
            seen.push_back(c.key(x, y));
            if (elev(x, y) < 0 || done[c.key(x, y)]) { ok = true; break; }
        }
        if (!ok || path.size() < (thin ? 3 : 4)) continue;
        made++;
        for (size_t s = 1; s < path.size(); s++) draw(w, c, path[s - 1], path[s]);
        for (const Point& p : path) {
            done[c.key(p.x, p.y)] = used[c.key(p.x, p.y)] = 1;
            if (w.sym) for (int j : w.images(w.at(p.x, p.y))) used[c.key(w.x[j], w.y[j])] = 1;
        }
    }
    w.nrivers = made * copies;
}

/* Rivers the ordinary game's way round: from a mouth on the coast inland, now and then with a fork, and each far end
 * becomes a mountain. An arm of ARM sides or fewer is not kept. w.source marks those mountains, w.hold what must stay as it is.
 * On maps whose script is marked thin, with small or narrow lands, there are twice as many: smaller lands get some, and
 * shorter ones count. */
void rivers_from_mountains(World& w, const Field& ridge, const Field& temp, const Options& o, double times) {
    constexpr int ARM_MOST = 20, LAND_PER_RIVER = 110;
    const bool thin = SCRIPTS[o.script].thin;
    const int ARM = thin ? 3 : 4, apart = thin ? 3 : 4, least = thin ? 14 : 37, per = w.sym ? (int)w.images(0).size() : 1;
    const Mask L = w.land(), held = w.hold;
    const Areas lands = w.label(L);
    const Ints shore = w.dist(w.mask([&](int i) { return !L[i]; }));
    w.source.assign(w.n, 0);
    if (w.hold.empty()) w.hold.assign(w.n, 0);
    w.nrivers = 0;
    const double much = o.rivers * times;
    if (!much || !count(L)) return;
    const Corners c(w);
    const auto copies = [&](Point p) {
        if (!w.sym) return std::vector<Point>{p};
        std::vector<Point> r;
        const int wide = w.W / w.sym.k;
        for (int s = 0; s < w.sym.k; s++) { r.push_back({c.X(p.x + s * wide), p.y}); if (w.sym.rot) r.push_back({c.X(-1 - p.x - s * wide), w.H + 1 - p.y}); }
        return r;
    };
    /* corners at a river or one side away from it */
    Mask taken(c.size());
    const auto block = [&](Point p) {
        for (const Point& q : copies(p)) { taken[c.key(q.x, q.y)] = 1; for (const auto& [a, b] : STEPS) taken[c.key(q.x + a, q.y + b)] = 1; }
    };
    struct Mouth { double score; Point at; int land; };
    std::vector<Mouth> mouths;
    for (int i = 0; i < w.n; i++) {
        if (w.canon[i] != i) continue;
        const int x = w.x[i], y = w.y[i];
        const auto t = tiles(w, x, y);
        if (*std::min_element(t.begin(), t.end()) < 0 || std::count_if(t.begin(), t.end(), [&](int j) { return !L[j]; }) != 2) continue;
        double s = 6 * w.rand();
        for (int a = -5; a <= 5; a++) for (int b = -5; b <= 5; b++) {
            const int j = w.at(x + a - b, y + a + b);
            if (j >= 0 && L[j]) s += w.over[j] == JUN || w.over[j] == MARSH ? 2 : 1;
        }
        mouths.push_back({s, {x, y}, lands.of[*std::find_if(t.begin(), t.end(), [&](int j) { return L[j]; })]});
    }
    std::stable_sort(mouths.begin(), mouths.end(), [](const Mouth& a, const Mouth& b) { return a.score > b.score; });
    Ints want, made(lands.size.size());
    for (int s : lands.size) want.push_back(s < least ? 0 : std::max(1, round_int((double)s / LAND_PER_RIVER * much * (thin ? 2 : 1))));
    std::vector<Point> at;
    using Arm = std::vector<Point>;
    /* own holds the corners of the river so far */
    Mask own(c.size());
    Ints marked;
    const auto mark = [&](int k) { own[k] = 1; marked.push_back(k); };
    /* grows one arm from this corner inland */
    const auto grow = [&](Point from, int far) {
        Arm path{from};
        while ((int)path.size() <= far) {
            const Point p = path.back();
            const bool on = path.size() > 1;
            const Point last = on ? path[path.size() - 2] : Point{};
            double best = 0;
            Point to{};
            bool found = false;
            for (const auto& [a, b] : STEPS) {
                const Point q{c.X(p.x + a), p.y + b};
                const auto t = tiles(w, q.x, q.y);
                if (std::any_of(t.begin(), t.end(), [&](int j) { return j < 0 || !L[j] || (!w.dry.empty() && w.dry[j]); })) continue;
                if (taken[c.key(q.x, q.y)] || own[c.key(q.x, q.y)]) continue;
                const auto two = side(w, p.x, p.y, a, b);
                if (two[0].tile < 0 || !L[two[0].tile] || two[1].tile < 0 || !L[two[1].tile]) continue;
                /* no loops: the new corner may touch the river only where it comes from */
                bool loop = false;
                for (const auto& [e, f] : STEPS) { const int k = c.key(q.x + e, q.y + f); loop = loop || (k != c.key(p.x, p.y) && own[k]); }
                if (loop) continue;
                double s = 0;
                for (int j : t) s = s + std::min(shore[j], 6) * .06 + .2 * ridge[j];
                s = s + 1.1 * w.rand() + (on && c.X(last.x + 2 * a) == q.x && last.y + 2 * b == q.y ? .12 : 0);
                if (!found || s > best) { found = true; best = s; to = q; }
            }
            if (!found) break;
            path.push_back(to);
            mark(c.key(to.x, to.y));
        }
        return path;
    };
    /* the tile at an arm's end that becomes its mountain: one that is high already, or the highest beyond the end */
    const auto spring = [&](const Arm& path) {
        const Point e = path.back(), b = path[path.size() - 2];
        const auto beside = side(w, b.x, b.y, c.X(e.x - b.x) == 1 || e.x - b.x == 1 ? 1 : -1, e.y - b.y);
        int best = -1;
        double top = 0;
        for (int j : tiles(w, e.x, e.y)) {
            if (!held.empty() && held[j]) continue;
            const double r = (w.over[j] == MTN ? 30 : w.over[j] == VOLC ? 20 : w.over[j] == HILL ? 10 : 0) + (beside[0].tile == j || beside[1].tile == j ? 0 : 5) + ridge[j];
            if (best < 0 || r > top) { best = j; top = r; }
        }
        return best;
    };
    for (const Mouth& mouth : mouths) {
        const Point p = mouth.at;
        if (made[mouth.land] * per >= want[mouth.land]) continue;
        if (std::any_of(at.begin(), at.end(), [&](const Point& a) { return num::hypot(w.wrap ? pmod(p.x - a.x + w.W / 2., (double)w.W) - w.W / 2. : p.x - a.x, p.y - a.y) < apart; })) continue;
        if (taken[c.key(p.x, p.y)]) continue;
        for (int k : marked) own[k] = 0;
        marked.clear();
        mark(c.key(p.x, p.y));
        const auto length = [&](int most) { return ARM + floor_int((most - ARM + 1) * w.rand()); };
        std::vector<Arm> arms{grow(p, length(ARM_MOST))};
        const Arm main = arms[0];
        if ((int)main.size() <= ARM) continue;
        for (size_t s = 2; s + 1 < main.size(); s++) {
            if (w.rand() >= .09) continue;
            const Arm fork = grow(main[s], length(12));
            if ((int)fork.size() > ARM) arms.push_back(fork);
            else for (size_t k = 1; k < fork.size(); k++) own[c.key(fork[k].x, fork[k].y)] = 0;
        }
        Ints ends;
        for (const Arm& a : arms) ends.push_back(spring(a));
        if (has(ends, -1)) continue;
        /* on a mirrored map a river may not run into its own copies */
        if (w.sym) {
            Ints near, mine;
            for (const Arm& arm : arms) for (const Point& a : arm) {
                mine.push_back(c.key(a.x, a.y));
                const std::vector<Point> all = copies(a);
                for (size_t k = 1; k < all.size(); k++) { near.push_back(c.key(all[k].x, all[k].y)); for (const auto& [e, f] : STEPS) near.push_back(c.key(all[k].x + e, all[k].y + f)); }
            }
            std::sort(near.begin(), near.end());
            if (std::any_of(mine.begin(), mine.end(), [&](int k) { return std::binary_search(near.begin(), near.end(), k); })) continue;
        }
        made[mouth.land]++;
        w.nrivers += per;
        for (const Point& q : copies(p)) at.push_back(q);
        for (const Arm& a : arms) {
            for (size_t s = 1; s < a.size(); s++) draw(w, c, a[s - 1], a[s]);
            for (const Point& q : a) block(q);
        }
        for (int j : ends) for (int z : w.images(j)) {
            w.source[z] = w.hold[z] = 1;
            w.base[z] = G;
            if (w.over[z] != MTN) { w.over[z] = MTN; w.snow[z] = temp[z] < .45; }
            w.pine[z] = w.bonus[z] = 0;
        }
    }
    fix(w);
    tidy(w);
}
