/* Snake: lands of very different size, kept apart by sea, then joined by bridges one tile wide. */
#include <unordered_map>

#include "map.h"

static constexpr int BRIDGE_REACH = 9, BRIDGE_LOOP = 6;

Field snake(World& w, const Options& o) {
    const int n = w.n, W = w.W, H = w.H, many = std::max(6, round_int(n / 114.));
    const auto wide = [&](double a, double b) { double d = b - a; if (w.wrap) d = pmod(d + W / 2., (double)W) - W / 2.; return d; };
    const Field n1 = w.noise(3.2, 6, .6), n2 = w.noise(8, 4, .6), bx = w.noise(5, 4, .6), by = w.noise(5, 4, .6), big = w.noise(1.6, 2);
    const double room = std::sqrt((double)W * H / many);
    struct Centre { double x, y, size; };
    std::vector<Centre> c;
    for (int t = 0; (int)c.size() < many && t < 20000; t++) {
        Centre p;
        p.x = w.rand() * W;
        p.y = 5 + w.rand() * (H - 10);
        p.size = .55 + 1.1 * num::pow(w.rand(), 1.6);
        if (std::all_of(c.begin(), c.end(), [&](const Centre& q) { return num::hypot(wide(p.x, q.x), p.y - q.y) > room * (.8 - .00003 * t) * (p.size + q.size) / 2; })) c.push_back(p);
    }
    Ints whose(n);
    const auto edge = [&](int i) { const int r = std::min(w.y[i], H - 1 - w.y[i]); return w.wrap ? std::min(r, 99) : std::min({r, w.x[i], W - 1 - w.x[i]}); };
    const Mask open = w.mask([&](int i) { return !w.pole[i] && edge(i) >= 3; });
    const Field h = w.field([&](int i) {
        const double X = w.x[i] + 26 * bx[i], Y = w.y[i] + 26 * by[i];
        double a = 99, b = 99;
        for (int j = 0; j < (int)c.size(); j++) {
            const double d = num::hypot(wide(X, c[j].x), Y - c[j].y) / c[j].size;
            if (d < a) { b = a; a = d; whose[i] = j; } else if (d < b) b = d;
        }
        return open[i] ? 1.9 * n1[i] + 1.1 * n2[i] + .5 * big[i] + .085 * std::min(b - a, 7.) - .022 * a - .12 * pos(8 - edge(i)) : -9;
    });
    /* no two lands touch; the cut is the height that leaves the land asked for */
    Mask m(n);
    const auto cut = [&](double v) {
        int k = 0;
        for (int i = 0; i < n; i++) m[i] = h[i] > v;
        for (int i = 0; i < n; i++) {
            if (m[i] && std::any_of(w.nb.begin(), w.nb.end(), [&](const Ints& b) { return b[i] >= 0 && m[b[i]] && whose[b[i]] != whose[i]; })) m[i] = 0;
            k += m[i];
        }
        return (double)k / n;
    };
    double lo = -3, hi = 3;
    for (int q = 0; q < 18; q++) { const double v = (lo + hi) / 2; if (cut(v) > o.land) lo = v; else hi = v; }
    cut(hi);
    for (int i = 0; i < n; i++) if (m[i] && std::count_if(w.nb.begin(), w.nb.end(), [&](const Ints& b) { return b[i] >= 0 && m[b[i]]; }) < 2) m[i] = 0;
    {   /* specks of water inside one land */
        const Areas a = w.label(w.mask([&](int i) { return !m[i]; }), true);
        for (int i = 0; i < n; i++) {
            if (m[i] || a.size[a.of[i]] >= 3) continue;
            int own = -1;
            bool one = true;
            for (const Ints& b : w.nb) if (b[i] >= 0 && m[b[i]]) { if (own >= 0 && whose[b[i]] != own) one = false; own = whose[b[i]]; }
            if (one && own >= 0) { m[i] = 1; whose[i] = own; }
        }
    }
    {
        const Areas a = w.label(m);
        for (int i = 0; i < n; i++) if (m[i] && a.size[a.of[i]] < 9) m[i] = 0;
    }
    const Areas lands = w.label(m);
    const Ints &land = lands.of, &size = lands.size;
    const int many_lands = (int)size.size();
    Mask bridge(n);
    /* the way between two tiles in steps to the southeast and the southwest */
    const auto steps = [&](int i, int j) { const int x = (int)wide(w.x[i], w.x[j]), y = w.y[j] - w.y[i]; return std::array<int, 2>{(x + y) / 2, (y - x) / 2}; };
    const auto length = [&](int i, int j) { const auto s = steps(i, j); return std::max(std::abs(s[0]), std::abs(s[1])); };
    /* the narrowest place between each two lands */
    struct Way { double d; int i, j; };
    std::vector<Way> ways;
    std::unordered_map<int64_t, size_t> place;
    for (int i = 0; i < n; i++) {
        if (!m[i] || std::none_of(w.nb.begin(), w.nb.end(), [&](const Ints& b) { return b[i] >= 0 && !m[b[i]]; })) continue;
        for (int u = -BRIDGE_REACH; u <= BRIDGE_REACH; u++) for (int v = -BRIDGE_REACH; v <= BRIDGE_REACH; v++) {
            const int j = w.at(w.x[i] + u - v, w.y[i] + u + v);
            if (j < 0 || land[j] <= land[i]) continue;
            const double d = std::max(std::abs(u), std::abs(v)) + .5 * w.rand();
            const auto [at, fresh] = place.try_emplace((int64_t)land[i] * many_lands + land[j], ways.size());
            if (fresh) ways.push_back({d, i, j});
            else if (d < ways[at->second].d) ways[at->second] = {d, i, j};
        }
    }
    std::stable_sort(ways.begin(), ways.end(), [](const Way& a, const Way& b) { return a.d < b.d; });
    const auto line = [&](int i, int j) {
        const auto [u, v] = steps(i, j);
        const int d = length(i, j);
        Ints t;
        for (int k = 1; k <= d; k++) { const int p = round_int((double)(u * k) / d), q = round_int((double)(v * k) / d); t.push_back(w.at(w.x[i] + p - q, w.y[i] + p + q)); }
        return t;
    };
    /* each water beside the bridge has to stay larger than a lake */
    const auto seas = [&](const Ints& t) {
        Mask done(n);
        for (int z : t) for (const Ints& b : w.nb) {
            const int s = b[z];
            if (s < 0 || m[s] || bridge[s] || done[s]) continue;
            Ints q{s};
            Mask seen(n);
            seen[s] = 1;
            for (size_t h = 0; h < q.size() && q.size() <= 40; h++) for (int k : {kNE, kSE, kSW, kNW}) {
                const int j = w.nb[k][q[h]];
                if (j >= 0 && !m[j] && !bridge[j] && !seen[j]) { seen[j] = 1; q.push_back(j); }
            }
            if (q.size() <= 20) return false;
            for (int a : q) done[a] = 1;
        }
        return true;
    };
    Ints mids, doors(many_lands);
    const auto lay = [&](const Way& way) {
        const int i = way.i, j = way.j, d = length(i, j);
        const double x = wide(w.x[i], w.x[j]), y = w.y[j] - w.y[i], far = num::hypot(x, y);
        std::vector<Ints> routes;
        if (d >= 4) for (int q = 0; q < 6; q++) {
            const double f = .3 + .4 * w.rand();
            const int hand = w.rand() < .5 ? -1 : 1;
            const double off = hand * (1 + .35 * d * w.rand());
            const int X = round_int(w.x[i] + x * f - y / far * off);
            int Y = round_int(w.y[i] + y * f + x / far * off);
            if ((X + Y) & 1) Y++;
            const int mid = w.at(X, Y);
            if (mid < 0) continue;
            Ints r = line(i, mid);
            for (int z : line(mid, j)) r.push_back(z);
            routes.push_back(r);
        }
        routes.push_back(line(i, j));
        for (const Ints& r : routes) {
            Ints t;
            for (int z : r) if (z != j && !has(t, z)) t.push_back(z);
            bool ok = !t.empty();
            for (size_t k = 0; k < t.size() && ok; k++) {
                const int z = t[k];
                if (z < 0 || !open[z] || m[z] || bridge[z]) { ok = false; break; }
                int beside = 0;
                for (const Ints& b : w.nb) {
                    const int q = b[z];
                    if (q < 0) continue;
                    if (bridge[q] || (m[q] && ((k > 0 && k < t.size() - 1) || (land[q] != land[i] && land[q] != land[j])))) ok = false;
                    beside += has(t, q);
                }
                if (beside > 2) ok = false;
            }
            if (!ok) continue;
            for (int z : t) bridge[z] = 1;
            if (!seas(t)) { for (int z : t) bridge[z] = 0; continue; }
            mids.push_back(t[t.size() >> 1]);
            doors[land[i]]++;
            doors[land[j]]++;
            return true;
        }
        return false;
    };
    /* first one chain through all the lands, then bridges that close loops, so that ships cannot sail round */
    Ints root(many_lands);
    std::iota(root.begin(), root.end(), 0);
    const auto find = [&](int k) { while (root[k] != k) k = root[k] = root[root[k]]; return k; };
    std::vector<Way> rest;
    for (const Way& v : ways) {
        const int a = find(land[v.i]), b = find(land[v.j]);
        if (a != b && lay(v)) root[a] = b; else rest.push_back(v);
    }
    for (const Way& v : rest) {
        if (v.d > BRIDGE_LOOP) continue;
        const int mid = line(v.i, v.j)[length(v.i, v.j) >> 1];
        if (mid >= 0 && std::none_of(mids.begin(), mids.end(), [&](int z) { return gap(w, z, mid) < 5; })) lay(v);
    }
    for (int i = 0; i < n; i++) if (bridge[i]) m[i] = 1;
    const Areas a = w.label(m);
    for (int i = 0; i < n; i++) if (a.of[i] > 0) { if (a.size[a.of[i]] >= 40) throw Fail("no room for the bridges"); m[i] = 0; }
    /* civs start on the larger lands, with two ways out where there are enough of those */
    const double least = std::min(45., .25 * o.land * n / o.civs);
    const int ways_out = o.again > 5 ? 1 : 2;
    w.off = w.mask([&](int i) { return bridge[i] || (m[i] && (size[land[i]] < least || doors[land[i]] < ways_out)); });
    w.exact = w.joined = true;
    w.hold = w.bridge = bridge;
    return shaped(w, m);
}

Climate snake_climate(World& w) {
    Climate c;
    c.paint = [&w] {
        for (int i = 0; i < w.n; i++) {
            if (w.over[i] == VOLC && std::any_of(w.nb.begin(), w.nb.end(), [&](const Ints& b) { return b[i] >= 0 && !w.is_land(b[i]); })) w.over[i] = MTN;
            if (w.bridge[i]) { w.over[i] = -1; w.snow[i] = w.pine[i] = 0; }
        }
    };
    return c;
}
