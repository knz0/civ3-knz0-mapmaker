#include "draw.h"

static constexpr ImU32 rgb(uint32_t v) { return IM_COL32(v >> 16 & 255, v >> 8 & 255, v & 255, 255); }

static const ImU32 COLOR[14] = {rgb(0xe2cc82), rgb(0xc4b25c), rgb(0x689e46), rgb(0xdfe5e4), rgb(0xa9bd58), rgb(0x8c7a4a), rgb(0x6e6460),
                                rgb(0x2c6434), rgb(0x1a7040), rgb(0x5c8064), rgb(0x96442c), rgb(0x58a0c8), rgb(0x3470aa), rgb(0x1a3e78)};
static constexpr ImU32 WHITE = rgb(0xffffff), DARK = rgb(0x222222);
const Mark MARKS[8] = {{rgb(0x7a4a21), "H", WHITE, "H horses"}, {rgb(0x474b52), "I", WHITE, "I iron"}, {rgb(0xefe9d2), "S", DARK, "S saltpeter"}, {rgb(0x111111), "C", WHITE, "C coal"},
                       {rgb(0x2b1d3d), "O", WHITE, "O oil"}, {rgb(0x8a5a2b), "B", WHITE, "B rubber"}, {rgb(0x9fb4c0), "A", DARK, "A aluminum"}, {rgb(0x7fc241), "U", DARK, "U uranium"}};

namespace {
struct Seen { int x0, x1, y0, y1; };                /* the columns and rows that show between a and b */
Seen seen(const World& w, Sheet at, ImVec2 a, ImVec2 b) {
    const auto lim = [](double v, int hi) { return (int)std::max(0., std::min((double)hi, v)); };
    return {lim(std::floor((a.x - at.x) / at.s / 2) - 2, w.C), lim(std::ceil((b.x - at.x) / at.s / 2) + 2, w.C), lim(std::floor((a.y - at.y) * 2 / at.s) - 3, w.H), lim(std::ceil((b.y - at.y) * 2 / at.s) + 3, w.H)};
}
ImVec2 middle(const World& w, Sheet at, int i) { return {(float)(at.x + (w.x[i] + 1) * at.s), (float)(at.y + (w.y[i] + 1) * at.s / 2)}; }
}  // namespace

void draw_ground(ImDrawList* d, const World& w, Sheet at, ImVec2 a, ImVec2 b) {
    const float s = (float)at.s;
    d->AddRectFilled({(float)at.x, (float)at.y}, {(float)(at.x + (w.W + 1) * at.s), (float)(at.y + (w.H + 1) * at.s / 2)}, COLOR[OCEAN]);
    const Seen v = seen(w, at, a, b);
    if (v.x0 >= v.x1) return;
    const ImVec2 white = ImGui::GetFontTexUvWhitePixel();
    /* corners come from one formula, so that neighbors share theirs exactly and leave no gap */
    const auto px = [&](int x) { return (float)(at.x + x * at.s); };
    const auto py = [&](int y) { return (float)(at.y + y * at.s / 2); };
    for (int y = v.y0; y < v.y1; y++) {
        int n = 0;
        for (int c = v.x0; c < v.x1; c++) n += w.kind(y * w.C + c) != OCEAN;
        if (!n) continue;
        d->PrimReserve(6 * n, 4 * n);
        for (int c = v.x0; c < v.x1; c++) {
            const int i = y * w.C + c, k = w.kind(i), x = 2 * c + (y & 1);
            if (k == OCEAN) continue;
            d->PrimQuadUV({px(x + 1), py(y)}, {px(x + 2), py(y + 1)}, {px(x + 1), py(y + 2)}, {px(x), py(y + 1)}, white, white, white, white, COLOR[k]);
        }
    }
    const float wide = std::max(1.f, s / 5), more = wide * .25f;
    for (int y = v.y0; y < v.y1; y++) for (int c = v.x0; c < v.x1; c++) {
        const int i = y * w.C + c, r = w.river[i];
        if (!(r & 10)) continue;
        const ImVec2 m = middle(w, at, i), n{m.x, m.y - s / 2}, e{m.x + s, m.y}, q{m.x, m.y + s / 2};
        /* a little longer than the side, so that a bend has no notch */
        const float dx = more * .894f, dy = more * .447f;
        if (r & 2) d->AddLine({n.x - dx, n.y - dy}, {e.x + dx, e.y + dy}, rgb(0x4aa0ee), wide);
        if (r & 8) d->AddLine({e.x + dx, e.y - dy}, {q.x - dx, q.y + dy}, rgb(0x4aa0ee), wide);
    }
}

void draw_marks(ImDrawList* d, const World& w, Sheet at, ImVec2 a, ImVec2 b, bool starts, bool resources, const bool marked[8]) {
    const float s = (float)at.s;
    const Seen v = seen(w, at, a, b);
    if (resources) {
        ImFont* font = ImGui::GetFont();
        const float size = std::max(2.f, std::round(s * .72f / 2) * 2);     /* few sizes, so that zooming does not draw the letters anew each time */
        for (int y = v.y0; y < v.y1; y++) for (int c = v.x0; c < v.x1; c++) {
            const int i = y * w.C + c, g = w.good[i];
            if (g < 0 || GOODS[g].kind == BONUS || (GOODS[g].kind == STRATEGIC && !marked[g])) continue;
            const Mark lux = has(w.rare, g) ? Mark{rgb(0xd0521f), "R", WHITE, ""} : Mark{rgb(0xa63d8f), "L", WHITE, ""};
            const Mark& m = GOODS[g].kind == LUXURY ? lux : MARKS[g];
            const ImVec2 p = middle(w, at, i);
            d->AddCircleFilled(p, s * .5f, m.back);
            if (s * .72f < 4) continue;
            const ImVec2 t = font->CalcTextSizeA(size, FLT_MAX, 0, m.letter);
            d->AddText(font, size, {p.x - t.x / 2, p.y - t.y / 2}, m.ink, m.letter);
        }
    }
    if (starts) for (int i : w.starts) {
        const ImVec2 p = middle(w, at, i);
        if (p.x < a.x - s || p.x > b.x + s || p.y < a.y - s || p.y > b.y + s) continue;
        d->AddCircleFilled(p, s * .62f, rgb(0xe23b2e));
        d->AddCircle(p, s * .62f, WHITE, 0, std::max(2.f, s / 6));
    }
}

void picture(const World& w, uint32_t* out, int width, int height, int stride) {
    const double sx = (w.W + 1.) / width, sy = (w.H + 1.) / height;
    for (int py = 0; py < height; py++) for (int px = 0; px < width; px++) {
        int r = 0, g = 0, b = 0;
        for (int q = 0; q < 9; q++) {
            /* from the point to the tile whose diamond holds it */
            const double a = (px + (q % 3 + .5) / 3) * sx - 1, c = (py + (q / 3 + .5) / 3) * sy - 1;
            const int u = floor_int((a + c) / 2 + .5), v = floor_int((c - a) / 2 + .5), x = u - v, y = u + v;
            const int i = x < 0 || x >= w.W ? -1 : w.at(x, y);
            const ImU32 k = COLOR[i < 0 ? OCEAN : w.kind(i)];
            r += k & 255;
            g += k >> 8 & 255;
            b += k >> 16 & 255;
        }
        out[py * stride + px] = IM_COL32(r / 9, g / 9, b / 9, 255);
    }
}
