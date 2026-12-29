#include "map.h"

static const int DIRS[8][2] = {{0, -2}, {1, -1}, {2, 0}, {1, 1}, {0, 2}, {-1, 1}, {-2, 0}, {-1, -1}};

/* Tile i is row y = i / C, x = 2 * (i % C) + (y odd). Its sides touch its NE, SE, SW and NW tiles. */
World::World(int W, int H, int seed, bool wrap, Symmetry sym) : W(W), H(H), C(W / 2), n(W / 2 * H), seed(seed), wrap(wrap), sym(sym) {
    rand.a = (uint32_t)seed;
    x.resize(n);
    y.resize(n);
    for (int i = 0; i < n; i++) { y[i] = i / C; x[i] = 2 * (i % C) + (y[i] & 1); }
    for (int k = 0; k < 8; k++) {
        nb[k].resize(n);
        for (int i = 0; i < n; i++) nb[k][i] = at(x[i] + DIRS[k][0], y[i] + DIRS[k][1]);
    }
    base.assign(n, OCEAN);
    over.assign(n, -1);
    good.assign(n, -1);
    for (Ints* a : {&river, &hut, &snow, &pine, &bonus}) a->assign(n, 0);
    canon.resize(n);
    for (int i = 0; i < n; i++) {
        canon[i] = i;
        if (sym) for (int j : images(i)) canon[i] = std::min(canon[i], j);
    }
}

/* the copies of a tile on a mirrored map: shifted by whole sectors, and turned half round */
std::vector<int> World::images(int i) const {
    if (!sym) return {i};
    std::vector<int> o;
    const int p = W / sym.k;
    for (int s = 0; s < sym.k; s++) {
        const int a = x[i] + s * p, b = y[i];
        o.push_back(at(a, b));
        if (sym.rot) o.push_back(at(-1 - a, H - 1 - b));
    }
    return o;
}

Field World::random() {
    Field a(n);
    for (int i = 0; i < n; i++) a.set(i, rand());
    if (sym) for (int i = 0; i < n; i++) a.set(i, a[canon[i]]);
    return a;
}

/* fractal gradient noise, seamless east-west; freq = features across the map's height */
Field World::noise(double freq, int oct, double gain, bool ridged) {
    Field out(n);
    const int K = sym ? sym.k : 1;
    double amp = 1, tot = 0;
    std::vector<double> A, B;
    for (int o = 0; o < oct; o++) {
        const double f = freq * (1 << o);
        const int nx = std::max(sym ? 1 : 2, round_int(f * W / H / K)), ny = (int)std::ceil(f) + 2;
        A.clear();
        B.clear();
        for (int q = 0; q < (ny + 1) * nx; q++) { const double t = rand() * 2 * num::PI; A.push_back(num::cos(t)); B.push_back(num::sin(t)); }
        const double ox = rand(), oy = rand();
        const auto smooth = [](double t) { return t * t * t * (t * (t * 6 - 15) + 10); };
        for (int r = 0; r < H; r++) {
            const double v = (double)r / H * f + oy, b = std::floor(v), fv = v - b, V = smooth(fv);
            const double *A0 = &A[(int)b * nx], *A1 = A0 + nx, *B0 = &B[(int)b * nx], *B1 = B0 + nx;
            for (int c = 0; c < C; c++) {
                const double u = ((double)(2 * c + (r & 1)) / W * K + ox) * nx, a = std::floor(u), fu = u - a, U = smooth(fu);
                const int l = (int)a % nx, m = ((int)a + 1) % nx;
                const double z = ((A0[l] * fu + B0[l] * fv) * (1 - U) + (A0[m] * (fu - 1) + B0[m] * fv) * U) * (1 - V)
                               + ((A1[l] * fu + B1[l] * (fv - 1)) * (1 - U) + (A1[m] * (fu - 1) + B1[m] * (fv - 1)) * U) * V;
                const int i = r * C + c;
                out.set(i, out[i] + amp * (ridged ? 1 - 2.8 * std::fabs(z) : z * 1.4));
            }
        }
        tot += amp;
        amp *= gain;
    }
    for (int i = 0; i < n; i++) out.set(i, out[i] / tot);
    if (sym && sym.rot) {
        Field r(n);
        for (int i = 0; i < n; i++) r.set(i, (out[i] + out[at(-1 - x[i], H - 1 - y[i])]) * (ridged ? .5 : .707));
        return r;
    }
    return out;
}

double World::dx(int i, double f) const {
    double d = (double)x[i] / W - f;
    if (wrap) d = pmod(d + .5, 1.) - .5;
    return d * W / H;
}

/* -1 to 1 over the part of the map that has land; past that in the sea at the poles */
double World::yy(int i) const { return (2 * (y[i] + .5) / H - 1) / (1 - 2. * POLE / H); }

/* As the game has it, land also joins at corners; water only along sides. A water of 20 tiles or fewer is a fresh
 * water lake, which gives more food. */
Areas World::label(const Mask& m, bool sides) const {
    Ints l(n, -1), c, q;
    for (int s = 0; s < n; s++) {
        if (!m[s] || l[s] >= 0) continue;
        q.assign(1, s);
        l[s] = (int)c.size();
        for (size_t h = 0; h < q.size(); h++)
            for (int k = sides ? 1 : 0; k < 8; k += sides ? 2 : 1) {
                const int j = nb[k][q[h]];
                if (j >= 0 && m[j] && l[j] < 0) { l[j] = (int)c.size(); q.push_back(j); }
            }
        c.push_back((int)q.size());
    }
    Ints o(c.size()), to(c.size());
    std::iota(o.begin(), o.end(), 0);
    std::stable_sort(o.begin(), o.end(), [&](int a, int b) { return c[a] > c[b]; });
    Areas r;
    for (size_t i = 0; i < o.size(); i++) { to[o[i]] = (int)i; r.size.push_back(c[o[i]]); }
    for (int& v : l) if (v >= 0) v = to[v];
    r.of = std::move(l);
    return r;
}

double gap(const World& w, int i, int j) {
    int d = std::abs(w.x[i] - w.x[j]);
    if (w.wrap) d = std::min(d, w.W - d);
    return num::hypot(d, w.y[i] - w.y[j]);
}
