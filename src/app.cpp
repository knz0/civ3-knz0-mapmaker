#include "app.h"

#include <cstdarg>
#include <cstring>

#include "draw.h"
#include "files.h"
#include "imgui_internal.h"

static constexpr ImU32 rgb(uint32_t v) { return IM_COL32(v >> 16 & 255, v >> 8 & 255, v & 255, 255); }
static constexpr ImU32 BACK = rgb(0x10202b), PANEL = rgb(0x172c39), LINE = rgb(0x2b4656), TEXT = rgb(0xe9e4d4), DIM = rgb(0x9fb2b8), GOLD = rgb(0xdcb35c), FIELD = rgb(0x0f1f29), INK = rgb(0x1c1608),
                       RED = rgb(0xf0a090), BAD = rgb(0xd9705a), GOOD_LINE = rgb(0x7fb069);
static constexpr float LABEL = 122;
static ImVec4 color(ImU32 c) { return ImGui::ColorConvertU32ToFloat4(c); }

static std::string format(const char* f, ...) {
    char t[600];
    va_list a;
    va_start(a, f);
    vsnprintf(t, sizeof t, f, a);
    va_end(a);
    return t;
}
static std::string trim(std::string s) {
    while (!s.empty() && s.back() == ' ') s.pop_back();
    size_t i = 0;
    while (i < s.size() && s[i] == ' ') i++;
    return s.substr(i);
}
static std::string lower(std::string s) { for (char& c : s) if (c >= 'A' && c <= 'Z') c += 32; return s; }

/* ---- pieces the pages are made of ---- */
static void text(const std::string& s, ImU32 c = TEXT) { ImGui::PushStyleColor(ImGuiCol_Text, c); ImGui::PushTextWrapPos(0); ImGui::TextUnformatted(s.c_str(), s.c_str() + s.size()); ImGui::PopTextWrapPos(); ImGui::PopStyleColor(); }
static void note(const std::string& s) { text(s, DIM); }
static void indented(const std::string& s, float by) { ImGui::Indent(by); note(s); ImGui::Unindent(by); }
static void heading(const char* s, float k) { ImGui::Dummy({0, 10 * k}); ImGui::PushFont(nullptr, 18); text(s, GOLD); ImGui::PopFont(); ImGui::Dummy({0, k}); }
static bool gold_button(const char* s, ImVec2 size = {0, 0}) {
    ImGui::PushStyleColor(ImGuiCol_Button, GOLD);
    ImGui::PushStyleColor(ImGuiCol_ButtonHovered, rgb(0xe8c67c));
    ImGui::PushStyleColor(ImGuiCol_ButtonActive, rgb(0xc99f45));
    ImGui::PushStyleColor(ImGuiCol_Text, INK);
    const bool r = ImGui::Button(s, size);
    ImGui::PopStyleColor(4);
    return r;
}
static void label(const char* s, float k) {
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted(s);
    ImGui::SameLine(LABEL * k);
}
static bool input(const char* id, const char* hint, std::string& s, size_t most, ImGuiInputTextFlags flags = 0) {
    char t[1200];
    snprintf(t, sizeof t, "%s", s.c_str());
    const bool r = ImGui::InputTextWithHint(id, hint, t, std::min(most, sizeof t), flags);
    s = t;
    return r;
}
/* a choice by its place in a list; the ones off says no to cannot be picked */
template <class Name, class Off> static bool combo(const char* id, int& v, int n, Name name, Off off) {
    bool r = false;
    if (!ImGui::BeginCombo(id, name(v).c_str(), ImGuiComboFlags_HeightLarge)) return false;
    for (int i = 0; i < n; i++) {
        ImGui::PushID(i);
        if (ImGui::Selectable(name(i).c_str(), i == v, off(i) ? ImGuiSelectableFlags_Disabled : 0) && i != v) { v = i; r = true; }
        if (i == v) ImGui::SetItemDefaultFocus();
        ImGui::PopID();
    }
    ImGui::EndCombo();
    return r;
}
static bool combo(const char* id, int& v, std::initializer_list<const char*> names) {
    return combo(id, v, (int)names.size(), [&](int i) { return std::string(names.begin()[i]); }, [](int) { return false; });
}
static bool check(const char* s, bool& v, bool off = false) {
    ImGui::BeginDisabled(off);
    const bool r = ImGui::Checkbox(s, &v);
    ImGui::EndDisabled();
    return r;
}
static bool check_bit(const char* s, int& bits, int bit) {
    bool on = bits >> bit & 1;
    if (!ImGui::Checkbox(s, &on)) return false;
    bits = on ? bits | 1 << bit : bits & ~(1 << bit);
    return true;
}

void App::style(float k) {
    ImGuiStyle s;
    s.FontSizeBase = 15;
    s.FontScaleDpi = k;
    s.WindowPadding = {18, 14};
    s.FramePadding = {9, 5};
    s.ItemSpacing = {9, 7};
    s.ItemInnerSpacing = {8, 5};
    s.FrameRounding = 4;
    s.PopupRounding = 5;
    s.WindowRounding = 0;
    s.ChildRounding = 0;
    s.GrabRounding = 4;
    s.GrabMinSize = 14;
    s.FrameBorderSize = 1;
    s.WindowBorderSize = 0;
    s.ScrollbarSize = 13;
    s.DisabledAlpha = .5f;
    s.ScaleAllSizes(k);
    s.FrameBorderSize = s.PopupBorderSize = std::max(1.f, std::floor(k));
    ImVec4* c = s.Colors;
    const auto set = [&](std::initializer_list<int> which, ImU32 v) { for (int i : which) c[i] = color(v); };
    set({ImGuiCol_Text}, TEXT);
    set({ImGuiCol_TextDisabled}, DIM);
    set({ImGuiCol_WindowBg}, BACK);
    set({ImGuiCol_ChildBg}, IM_COL32(0, 0, 0, 0));
    set({ImGuiCol_PopupBg}, PANEL);
    set({ImGuiCol_Border, ImGuiCol_Separator, ImGuiCol_ScrollbarGrab}, LINE);
    set({ImGuiCol_FrameBg, ImGuiCol_Button}, FIELD);
    set({ImGuiCol_FrameBgHovered, ImGuiCol_ButtonHovered}, rgb(0x1b3646));
    set({ImGuiCol_FrameBgActive, ImGuiCol_ButtonActive}, rgb(0x234456));
    set({ImGuiCol_Header, ImGuiCol_HeaderHovered, ImGuiCol_HeaderActive}, rgb(0x2b4656));
    set({ImGuiCol_CheckMark, ImGuiCol_SliderGrab}, GOLD);
    set({ImGuiCol_SliderGrabActive}, rgb(0xe8c67c));
    set({ImGuiCol_ScrollbarBg}, IM_COL32(0, 0, 0, 0));
    set({ImGuiCol_ScrollbarGrabHovered, ImGuiCol_ScrollbarGrabActive}, rgb(0x3c6076));
    set({ImGuiCol_NavCursor}, rgb(0xffffff));
    set({ImGuiCol_TextSelectedBg}, rgb(0x3a6078));
    set({ImGuiCol_ModalWindowDimBg}, IM_COL32(0, 0, 0, 150));
    ImGui::GetStyle() = s;
}

/* ---- what the settings do ---- */
void App::start() {
    S = store.load();
    if (S.folder.empty() || !platform::is_folder(S.folder)) { path = S.folder.empty() ? guess_saves() : S.folder; S.folder.clear(); asking = true; }
    redraw(0);
}
void App::redraw(double wait) {
    if (fresh || !stale_since) stale_since = platform::now();
    fresh = false;
    worker.make(options(S), wait);
    store_soon();
}
/* plus maps come with rare luxuries on islands and natural wonders; leaving them puts those two back as they were */
void App::shape(int to) {
    const Script &was = script(), &now = SCRIPTS[to];
    if (now.plus && !was.plus) {
        S.has_before = true;
        S.before_islands = S.map.islands;
        S.before_wonders = S.map.wonders;
        S.map.islands = S.map.split;
        S.map.wonders = true;
    } else if (was.plus && !now.plus) {
        S.map.islands = S.has_before && S.before_islands;
        S.map.wonders = S.has_before && S.before_wonders;
        S.has_before = false;
    }
    S.map.script = now.id;
    S.map.land = now.land;
    if (now.game) S.map.water = 1;
    redraw(0);
}
void App::use_preset(const std::string& name) {
    const Preset* p = find_preset(store.presets, name);
    if (name != VANILLA_PRESET && !p) return;
    S.preset = name;
    S.map = name == VANILLA_PRESET ? VANILLA_MAP : p->map;
    S.has_before = script().plus;
    S.before_islands = S.before_wonders = false;
    naming.clear();
    redraw(0);
}
void App::name_preset() {
    const std::string n = trim(preset_name), old = naming == "rename" ? S.preset : "";
    preset_note = n.empty() ? "Type a name for the preset." : "";
    if (n.empty()) return;
    store.change(S, [&](std::vector<Preset>& p) {
        bool taken = lower(n) == "vanilla" || lower(n) == "none";
        for (const Preset& q : p) taken = taken || (q.name != old && lower(q.name) == lower(n));
        if (taken) preset_note = "There is already a preset with that name.";
        else if (p.size() >= 100 && old.empty()) preset_note = "That is as many presets as fit. Delete one first.";
        if (!preset_note.empty()) return;
        const auto at = std::find_if(p.begin(), p.end(), [&](const Preset& q) { return q.name == old; });
        if (!old.empty() && at != p.end()) at->name = n; else p.push_back({n, S.map});
        std::stable_sort(p.begin(), p.end(), [](const Preset& a, const Preset& b) { return lower(a.name) < lower(b.name); });
        S.preset = n;
    });
    if (preset_note.empty()) naming.clear();
}
std::string App::suggested(int civ) const { return std::string(script().name) + " - " + (civ ? race(civ).leader : "Random civ") + ", 4000 BC"; }
void App::choose_folder() {
    const std::string p = find_saves(trim(path));
    if (p.empty()) { why = "That folder was not found. Choose the Saves folder inside Civilization III's Conquests folder."; return; }
    if (!platform::writable(p)) { why = "Windows does not allow writing to that folder."; return; }
    S.folder = p;
    why.clear();
    asking = false;
    say("");
    store.save(S);
}
void App::browsed(const std::string& p) { if (!p.empty()) path = p; }
void App::make_save() {
    if (!map || !fresh || busy) return;
    if (S.folder.empty()) { path = guess_saves(); asking = true; return; }
    busy = true;
    save_began = platform::now();
    store.save(S);
    store_at = 0;
    say("Writing the save…");
    worker.save({map, game(S), S.folder, S.name.empty() ? suggested(S.civ) : S.name, S.own_folder});
}
void App::poll() {
    std::shared_ptr<const Made> m;
    std::string e;
    if (worker.made(m, e)) {
        map = m;
        failed = e;
        fresh = true;
        stale_since = 0;
        save_seconds = -1;
        map_seconds = m ? m->seconds : 0;
        if (!busy) say("");
    }
    Worker::Saved s;
    if (worker.saved(s)) {
        busy = false;
        save_seconds = platform::now() - save_began;
        if (s.name.empty()) say(s.error, 2);
        else say("Saved as \"" + s.name + "\"" + (S.own_folder ? " in the map-maker folder" : "") + ". Start Civ 3, choose Load Game, and pick it. You are " + race(s.civ).leader + " of " + race(s.civ).name
            + (plain_kit() ? "" : ", with your cheat start") + ".", 1);
    }
    const double now = platform::now();
    if (store_at && now >= store_at) { store_at = 0; store.save(S); }
    if (sure_until && now >= sure_until) sure_until = 0;
}
double App::next_wake() const {
    double t = 1e18;
    if (store_at) t = std::min(t, store_at);
    if (sure_until) t = std::min(t, sure_until);
    if (stale_since) t = std::min(t, stale_since + .25);
    return t;
}
void App::focused() { if (!store_at) store.read_presets(); }
void App::close() { store_at = 0; store.save(S); }

/* ---- side panel ---- */
bool App::slider(const char* name, double& v, double lo, double hi, double step, const std::string& shown, bool off) {
    const float end = ImGui::GetContentRegionMax().x;
    ImGui::PushID(name);
    label(name, k);
    ImGui::SetNextItemWidth(end - (LABEL + 66) * k);
    ImGui::BeginDisabled(off);
    float at = (float)v;
    const bool moved = ImGui::SliderFloat("##v", &at, (float)lo, (float)hi, "", ImGuiSliderFlags_NoInput);
    ImGui::EndDisabled();
    ImGui::SameLine(end - ImGui::CalcTextSize(shown.c_str()).x);
    ImGui::PushStyleColor(ImGuiCol_Text, DIM);
    ImGui::TextUnformatted(shown.c_str());
    ImGui::PopStyleColor();
    ImGui::PopID();
    const double to = std::max(lo, std::min(hi, lo + std::floor((at - lo) / step + .5) * step));
    if (!moved || to == v) return false;
    v = to;
    return true;
}
bool App::slider(const char* name, int& v, int lo, int hi, const std::string& shown, bool off) {
    double d = v;
    if (!slider(name, d, lo, hi, 1, shown, off)) return false;
    v = (int)d;
    return true;
}
/* a civ can only be in the game once */
bool App::civ_combo(const char* id, int& v) {
    static const Ints order = [] {
        Ints o{0};
        for (const Race& r : RACES) o.push_back(r.id);
        std::sort(o.begin() + 1, o.end(), [](int a, int b) { return strcmp(race(a).name, race(b).name) < 0; });
        return o;
    }();
    int at = (int)(std::find(order.begin(), order.end(), v) - order.begin());
    const auto name = [&](int i) { return order[i] ? std::string(race(order[i]).name) + " (" + race(order[i]).leader + ")" : std::string("Random"); };
    const auto taken = [&](int i) {
        const int c = order[i];
        if (!c || c == v) return false;
        for (int r = 0; r < S.map.civs - 1 && r < (int)S.rivals.size(); r++) if (S.rivals[r] == c) return true;
        return S.civ == c;
    };
    if (!combo(id, at, (int)order.size(), name, taken)) return false;
    v = order[at];
    return true;
}

void App::preset_row() {
    const Preset* p = find_preset(store.presets, S.preset);
    const bool stock = S.preset == VANILLA_PRESET, mine = p && !stock;
    if (!mine && !stock) S.preset.clear();
    const bool off = (mine && p->map != S.map) || (stock && VANILLA_MAP != S.map);
    label("Preset", k);
    ImGui::SetNextItemWidth(-FLT_MIN);
    const std::string shown = S.preset.empty() ? "None" : S.preset + (off ? " (changed)" : "");
    if (ImGui::BeginCombo("##preset", shown.c_str(), ImGuiComboFlags_HeightLarge)) {
        std::string pick;
        if (ImGui::Selectable(VANILLA_PRESET, stock)) pick = VANILLA_PRESET;
        for (const Preset& q : store.presets) if (ImGui::Selectable(q.name.c_str(), q.name == S.preset)) pick = q.name;
        ImGui::EndCombo();
        if (!pick.empty()) use_preset(pick);
    }
    const auto ask = [&](const char* what) { naming = what; preset_name = naming == "rename" ? S.preset : ""; preset_note.clear(); focus_name = true; };
    if (ImGui::Button("Save as…##preset")) ask("new");
    ImGui::SameLine();
    ImGui::BeginDisabled(!mine || !off);
    if (ImGui::Button("Update")) store.change(S, [&](std::vector<Preset>& all) { for (Preset& q : all) if (q.name == S.preset) q.map = S.map; });
    ImGui::EndDisabled();
    ImGui::SameLine();
    ImGui::BeginDisabled(!mine);
    if (ImGui::Button("Rename")) ask("rename");
    ImGui::SameLine();
    if (ImGui::Button(sure_until ? "Really delete?###delete" : "Delete###delete")) {
        if (!sure_until) sure_until = platform::now() + 4;
        else {
            sure_until = 0;
            const std::string gone = S.preset;
            S.preset.clear();
            naming.clear();
            store.change(S, [&](std::vector<Preset>& all) { all.erase(std::remove_if(all.begin(), all.end(), [&](const Preset& q) { return q.name == gone; }), all.end()); });
        }
    }
    ImGui::EndDisabled();
    if (naming.empty()) return;
    if (focus_name) { ImGui::SetKeyboardFocusHere(); focus_name = false; }
    ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x - 150 * k);
    const bool enter = input("##presetname", "Preset name", preset_name, 41, ImGuiInputTextFlags_EnterReturnsTrue | ImGuiInputTextFlags_AutoSelectAll);
    const bool escape = ImGui::IsItemDeactivated() && ImGui::IsKeyPressed(ImGuiKey_Escape);
    ImGui::SameLine();
    const bool go = gold_button("Save##presetname");
    ImGui::SameLine();
    if (ImGui::Button("Cancel") || escape) { naming.clear(); preset_note.clear(); }
    else if (enter || go) { name_preset(); if (!naming.empty()) focus_name = true; }
    if (!preset_note.empty()) note(preset_note);
}

void App::scripts(Group g) {
    const float gap = 8 * k, wide = std::floor((ImGui::GetContentRegionAvail().x - 3 * gap) / 4), high = std::floor(wide / 2);
    ImGui::PushFont(nullptr, 12.5f);
    const float line = ImGui::GetFontSize(), tall = high + 2 * line + 8 * k;
    int n = 0;
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, {gap, gap});
    for (int i = 0; i < (int)SCRIPTS.size(); i++) {
        const Script& s = SCRIPTS[i];
        if (s.group != g) continue;
        if (n++ % 4) ImGui::SameLine();
        ImGui::PushID(i);
        const ImVec2 a = ImGui::GetCursorScreenPos(), b{a.x + wide, a.y + tall};
        const bool on = S.map.script == s.id;
        if (ImGui::InvisibleButton("##script", {wide, tall}, ImGuiButtonFlags_EnableNav) && !on) shape(i);
        const bool hot = ImGui::IsItemHovered();
        ImDrawList* d = ImGui::GetWindowDrawList();
        d->AddRectFilled(a, b, hot ? rgb(0x1b3646) : FIELD, 5 * k);
        if (pictures) {
            const float cols = Worker::THUMB_COLUMNS, rows = (float)((SCRIPTS.size() + Worker::THUMB_COLUMNS - 1) / Worker::THUMB_COLUMNS);
            const float u = (float)(i % Worker::THUMB_COLUMNS), v = (float)(i / Worker::THUMB_COLUMNS);
            d->AddImageRounded(pictures->GetTexRef(), a, {b.x, a.y + high}, {u / cols, v / rows}, {(u + 1) / cols, (v + 1) / rows}, ImGui::GetColorU32(ImVec4(1, 1, 1, 1)), 5 * k, ImDrawFlags_RoundCornersTop);
        } else d->AddRectFilled(a, {b.x, a.y + high}, rgb(0x1a3e78), 5 * k, ImDrawFlags_RoundCornersTop);
        d->AddRect(a, b, on ? GOLD : LINE, 5 * k, 0, on ? 2 * k : std::max(1.f, std::floor(k)));
        /* the name, on one line or two, in the middle */
        std::string first = s.name, second;
        if (ImGui::CalcTextSize(s.name).x > wide - 4 * k) { const size_t at = first.rfind(' '); if (at != std::string::npos) { second = first.substr(at + 1); first.resize(at); } }
        const float y = a.y + high + (second.empty() ? line / 2 : 0) + 3 * k;
        d->AddText({a.x + (wide - ImGui::CalcTextSize(first.c_str()).x) / 2, y}, ImGui::GetColorU32(color(on ? GOLD : TEXT)), first.c_str());
        if (!second.empty()) d->AddText({a.x + (wide - ImGui::CalcTextSize(second.c_str()).x) / 2, y + line}, ImGui::GetColorU32(color(on ? GOLD : TEXT)), second.c_str());
        ImGui::PopID();
    }
    ImGui::PopStyleVar();
    ImGui::PopFont();
}

void App::promises_box() {
    const float wide = ImGui::GetContentRegionAvail().x;
    MapSettings& m = S.map;
    ImGui::PushStyleColor(ImGuiCol_Border, GOLD);
    ImGui::PushStyleVar(ImGuiStyleVar_ChildRounding, 6 * k);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, {12 * k, 10 * k});
    ImGui::BeginChild("promises", {wide, 0}, ImGuiChildFlags_Borders | ImGuiChildFlags_AutoResizeY);
    ImGui::PopStyleVar(2);
    ImGui::PopStyleColor();
    const float in = 26 * k;
    if (check("Strategic balance", m.balance)) redraw(0);
    indented("Every civ gets the resources you tick within 3 tiles of its start, on land it can walk to.", in);
    ImGui::Indent(in);
    ImGui::BeginDisabled(!m.balance);
    const float half = ImGui::GetCursorPosX() + ImGui::GetContentRegionAvail().x / 2;
    for (int g = 0; g < 8; g++) {
        if (g % 2) ImGui::SameLine(half);
        bool on = has(m.strategics, g);
        if (!ImGui::Checkbox(GOODS[g].name, &on)) continue;
        if (on) m.strategics.push_back(g); else m.strategics.erase(std::find(m.strategics.begin(), m.strategics.end(), g));
        std::sort(m.strategics.begin(), m.strategics.end());
        redraw(0);
    }
    ImGui::EndDisabled();
    ImGui::Unindent(in);
    ImGui::Dummy({0, 4 * k});
    if (check("Legendary start", m.legendary)) redraw(0);
    const int n = m.luxuries;
    std::string t = n == 1 ? "Every civ gets a luxury within 2 tiles of its start." : "Every civ gets " + std::to_string(n) + " different luxuries: one within 2 tiles of its start"
        + (n > 4 ? ", three more within 5, and the rest within 8." : n > 2 ? ", the others within 5." : ", another within 5.");
    if (n == 8) t += " With all eight at home, there is little left to trade or explore for."; else if (n > 4 && m.split) t += " This takes some of the rare kinds too.";
    indented(t, in);
    ImGui::Indent(in);
    ImGui::BeginDisabled(!m.legendary);
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted("Luxuries");
    ImGui::SameLine(110 * k);
    ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x - 26 * k);
    if (ImGui::SliderInt("##luxuries", &m.luxuries, 1, 8, "", ImGuiSliderFlags_NoInput)) redraw();
    ImGui::SameLine();
    note(std::to_string(m.luxuries));
    ImGui::EndDisabled();
    ImGui::Unindent(in);
    ImGui::EndChild();
}

void App::game_part() {
    heading("Your game", k);
    label("Your civ", k);
    ImGui::SetNextItemWidth(-FLT_MIN);
    if (civ_combo("##civ", S.civ)) redraw();
    label("Difficulty", k);
    ImGui::SetNextItemWidth(-FLT_MIN);
    if (combo("##difficulty", S.difficulty, (int)DIFFICULTIES.size(), [](int i) { return std::string(DIFFICULTIES[i]); }, [](int) { return false; })) store_soon();
    label("AI aggression", k);
    ImGui::SetNextItemWidth(-FLT_MIN);
    if (combo("##aggression", S.aggression, {"Least", "Less", "Normal", "More", "Most"})) store_soon();
    label("Barbarians", k);
    ImGui::SetNextItemWidth(-FLT_MIN);
    int b = S.barbarians + 1;
    if (combo("##barbarians", b, {"None", "Sedentary", "Roaming", "Restless", "Raging"})) { S.barbarians = b - 1; store_soon(); }
    if (slider("Civs in the game", S.map.civs, 2, 31, std::to_string(S.map.civs))) redraw();
    if (map) {
        /* a hidden map goes by the land that was asked for, and a hidden Shuffle, where nobody asks, by what it has */
        const World& w = map->world;
        const auto a = advice(w.W, w.H, S.hide && !script().rolls ? w.W * w.H / 2 * S.map.land / 100. : map->tiles);
        note(format("Recommended for this map: %d to %d civs in total, including you.", a[0], a[1]));
    }
    heading("Rivals", k);
    const float half = (ImGui::GetContentRegionAvail().x - 6 * k) / 2;
    if ((int)S.rivals.size() < S.map.civs - 1) S.rivals.resize(S.map.civs - 1);
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, {6 * k, 6 * k});
    for (int i = 0; i < S.map.civs - 1; i++) {
        if (i % 2) ImGui::SameLine();
        ImGui::PushID(i);
        ImGui::SetNextItemWidth(half);
        if (civ_combo("##rival", S.rivals[i])) redraw();
        ImGui::PopID();
    }
    ImGui::PopStyleVar();
}

void App::map_part() {
    MapSettings& m = S.map;
    const Script& s = script();
    heading("Map", k);
    label("Size", k);
    ImGui::SetNextItemWidth(-FLT_MIN);
    const int sizes = (int)SIZES.size();
    if (combo("##size", m.size, sizes + 1, [&](int i) { return i < sizes ? std::string(SIZES[i].name) + format(" (%d×%d)", SIZES[i].w, SIZES[i].h) : std::string("Custom"); }, [](int) { return false; })) {
        if (m.size < sizes) { m.width = SIZES[m.size].w; m.height = SIZES[m.size].h; m.civs = SIZES[m.size].civs; }
        redraw(0);
    }
    if (m.size >= sizes) {
        label("Width × height", k);
        const float half = (ImGui::GetContentRegionAvail().x - 26 * k) / 2;
        int* const v[2] = {&m.width, &m.height};
        for (int i = 0; i < 2; i++) {
            if (i) { ImGui::SameLine(); ImGui::TextUnformatted("×"); ImGui::SameLine(); }
            ImGui::PushID(i);
            ImGui::SetNextItemWidth(half);
            ImGui::InputInt("##n", &number_edit[i], 0);
            if (ImGui::IsItemDeactivatedAfterEdit()) {
                *v[i] = std::max(40, std::min(362, number_edit[i])) / 2 * 2;
                if (m.width * m.height > 131000) *v[i] = 131000 / *v[1 - i] / 2 * 2;
                redraw();
            }
            if (!ImGui::IsItemActive()) number_edit[i] = *v[i];
            ImGui::PopID();
        }
    }
    if (s.game) {
        label("Water", k);
        ImGui::SetNextItemWidth(-FLT_MIN);
        int w = m.water < 0 ? 3 : m.water;
        if (combo("##water", w, {"80%", "70% (normal)", "60%", "By the land slider"})) { m.water = w == 3 ? -1 : w; if (w < 3) m.land = WATERS[w].land; redraw(0); }
    }
    const bool r = s.rolls;                         /* what the seed decides cannot be set */
    const auto shown = [&](const std::string& t) { return r ? std::string("Random") : t; };
    const auto either = [&](double v, const char* less, const char* more) { return shown(v < 0 ? less : v > 0 ? more : "Normal"); };
    const auto times = [&](double v) { return shown(v ? format("×%g", v) : "None"); };
    if (slider("Land", m.land, 15, s.most ? s.most : 85, shown(format("%d%%", m.land)), r)) { if (s.game) m.water = -1; redraw(); }
    if (s.isles && slider("Islands", m.isles, -1, 1, .25, either(m.isles, "Fewer", "More"), r)) redraw();
    if (slider("Temperature", m.temp, -1, 1, .25, either(m.temp, "Cooler", "Warmer"), r)) redraw();
    if (slider("Tundra", m.tundra, -1, 1, .25, either(m.tundra, "Less", "More"), r)) redraw();
    if (slider("Rainfall", m.wet, -1, 1, .25, either(m.wet, "Drier", "Wetter"), r)) redraw();
    if (slider("Hills", m.hills, 0, 2, .25, times(m.hills), r)) redraw();
    if (slider("Mountains", m.mountains, 0, 2, .25, times(m.mountains), r)) redraw();
    if (slider("Rivers", m.rivers, 0, 2.5, .25, times(m.rivers), r)) redraw();
    label("Resources", k);
    ImGui::SetNextItemWidth(-FLT_MIN);
    if (combo("##resources", m.resources, {"Sparse", "Normal", "Rich", "Absurd"})) redraw();
    if (check("Wraps east to west", m.wrap, s.sym)) redraw(0);
    ImGui::SameLine(ImGui::GetCursorPosX() + ImGui::GetContentRegionAvail().x / 2);
    if (check("Goody huts", m.huts)) redraw(0);
}

void App::custom_part() {
    MapSettings& m = S.map;
    const bool sym = script().sym;
    heading("Custom settings", k);
    bool on = !m.volcanoes;
    if (check("No volcanoes", on)) { m.volcanoes = !on; redraw(0); }
    note("Every volcano becomes an ordinary mountain.");
    on = !m.sources;
    if (check("Rivers can start anywhere", on)) { m.sources = !on; redraw(0); }
    note("When off, rivers start in mountains, as in the ordinary game: fewer and longer, each with a mountain at its source.");
    if (check("Common and rare luxuries", m.split, sym)) { if (!m.split) m.islands = false; redraw(0); }
    note("Four kinds are near many civs, and four near only a few. When off, luxuries lie in clumps, as in the ordinary game.");
    if (check("Rare luxuries on islands", m.islands, sym || !m.split)) redraw(0);
    note("About one small island in four holds a luxury that few civs start near. The other small islands hold none. Needs common and rare luxuries.");
    if (check("Natural wonders", m.wonders, sym)) redraw(0);
    note("A few rich spots away from every start, for whoever settles there first.");
    ImGui::Dummy({0, 2 * k});
    label("OCN", k);
    ImGui::SetNextItemWidth(-FLT_MIN);
    int by = m.by_map_size;
    if (combo("##ocn", by, {"From land and civs", "From map size"})) { m.by_map_size = by; store_soon(); }
    if (map) {
        const World& w = map->world;
        const Size& z = SIZES[size_for(m.by_map_size, w.W, w.H, S.hide && !script().rolls ? w.W * w.H / 2 * m.land / 100. : map->tiles, (int)w.starts.size())];
        note(format("The optimal number of cities, which decides how fast corruption grows. Here it is %d, as in an ordinary %s game. Research costs go with it.", z.ocn, z.name));
    }
}

void App::rules_part() {
    heading("Victory and rules", k);
    const float half = ImGui::GetCursorPosX() + ImGui::GetContentRegionAvail().x / 2;
    for (size_t i = 0; i < RULES.size(); i++) {
        if (i % 2) ImGui::SameLine(half);
        if (check_bit(RULES[i].name, S.bits, RULES[i].bit)) store_soon();
    }
    if (check_bit("Culturally linked starts", S.bits, 6)) store_soon();
    note("Civs of the same culture group start near each other. Recommended: keep this off.");
    heading("Save folder", k);
    note(S.folder);
    if (ImGui::Button("Change…")) { path = S.folder; why.clear(); asking = true; }
    if (check("Put saves in their own folder (map-maker)", S.own_folder)) store_soon();
    note("A folder inside the save folder. Load Game lists it next to Auto.");
}

void App::cheat_part() {
    heading("Cheat start", k);
    note("What you begin with. A normal start is one settler, one worker and 10 gold.");
    Kit& c = S.kit;
    if (slider("Settlers", c.settlers, 1, 8, std::to_string(c.settlers))) store_soon();
    if (slider("Workers", c.workers, 1, 8, std::to_string(c.workers))) store_soon();
    if (slider("Explorers", c.explorers, 0, 8, std::to_string(c.explorers))) store_soon();
    if (slider("Modern armor", c.armor, 0, 8, std::to_string(c.armor))) store_soon();
    label("Gold", k);
    ImGui::SetNextItemWidth(-FLT_MIN);
    ImGui::InputInt("##gold", &number_edit[2], 0);
    if (ImGui::IsItemDeactivatedAfterEdit()) { c.gold = std::max(0, std::min(100000, number_edit[2])); store_soon(); }
    if (!ImGui::IsItemActive()) number_edit[2] = c.gold;
    if (check("AI civs get the same", S.kit_for_all)) store_soon();
    ImGui::BeginDisabled(plain_kit());
    if (ImGui::Button("Back to a normal start")) { c = Kit{}; store_soon(); }
    ImGui::EndDisabled();
    heading("About", k);
    note("Made by knz0. Contact: @neurokirurgi on Discord.");
    note("Vibe coded af using Claude Opus 5.6, for all the AI screechers out there.");
}

void App::side(float width) {
    ImGui::PushStyleColor(ImGuiCol_ChildBg, PANEL);
    ImGui::BeginChild("side", {width, 0}, ImGuiChildFlags_AlwaysUseWindowPadding);
    ImGui::PopStyleColor();
    ImGui::PushFont(nullptr, 23);
    text(TITLE, GOLD);
    ImGui::PopFont();
    ImGui::Dummy({0, 2 * k});
    ImGui::BeginDisabled(busy);
    preset_row();
    static const char* const NAMES[] = {"Vanilla", "Custom shapes", "Climates"};
    for (int g = 0; g < 3; g++) { ImGui::Dummy({0, 2 * k}); note(NAMES[g]); scripts((Group)g); }
    const float y = ImGui::GetCursorPosY();
    note(script().blurb);
    ImGui::SetCursorPosY(std::max(ImGui::GetCursorPosY(), y + 2 * ImGui::GetTextLineHeight() + ImGui::GetStyle().ItemSpacing.y));
    ImGui::Dummy({0, 0});
    if (S.map.script == "donut") {
        label("The middle", k);
        ImGui::SetNextItemWidth(-FLT_MIN);
        int at = 0;
        for (size_t i = 0; i < MIDDLES.size(); i++) if (S.map.middle == MIDDLES[i][0]) at = (int)i + 1;
        if (combo("##middle", at, (int)MIDDLES.size() + 1, [](int i) { return std::string(i ? MIDDLES[i - 1][1] : "Random"); }, [](int) { return false; })) { S.map.middle = at ? MIDDLES[at - 1][0] : "random"; redraw(0); }
    }
    ImGui::Dummy({0, 4 * k});
    promises_box();
    game_part();
    map_part();
    custom_part();
    rules_part();
    cheat_part();
    ImGui::EndDisabled();
    ImGui::Dummy({0, 10 * k});
    ImGui::EndChild();
}

/* ---- the map ---- */
void App::stage(Eye& eye, std::string& of, bool show_starts, bool show_resources, bool with_popout, ImVec2 size) {
    const ImVec2 a = ImGui::GetCursorScreenPos(), b{a.x + size.x, a.y + size.y};
    ImDrawList* d = ImGui::GetWindowDrawList();
    const bool shown = map && !S.hide && failed.empty() && size.x > 10 && size.y > 10;
    ImGui::SetNextItemAllowOverlap();
    ImGui::InvisibleButton("##map", {std::max(1.f, size.x), std::max(1.f, size.y)});
    if (!shown) {
        const std::string t = !failed.empty() ? failed : S.hide ? "The map is hidden. You will see it when you play." : "";
        if (t.empty()) return;
        ImFont* font = ImGui::GetFont();
        const float f = 18 * k, wrap = std::min(size.x - 40 * k, 520 * k);
        const ImVec2 z = font->CalcTextSizeA(f, FLT_MAX, wrap, t.c_str());
        d->AddText(font, f, {a.x + (size.x - z.x) / 2, a.y + (size.y - z.y) / 2}, failed.empty() ? DIM : RED, t.c_str(), nullptr, wrap);
        return;
    }
    const World& w = map->world;
    const std::string key = format("%d,%d,%d,%d", w.opt.script, w.W, w.H, w.opt.seed);
    if (key != of) { of = key; eye = Eye(); }
    const double mw = w.W + 1, mh = (w.H + 1) / 2., pad = 16 * k, fit = std::max(.05, std::min((size.x - 2 * pad) / mw, (size.y - 2 * pad) / mh)), most = std::max(1., 64 * k / fit);
    const auto lens = [&] {
        eye.z = std::min(most, std::max(1., eye.z));
        const double s = fit * eye.z;
        const auto hold = [&](double v, double all, double room) { return all * s <= room ? .5 : std::min(1 - room / 2 / s / all, std::max(room / 2 / s / all, v)); };
        eye.x = hold(eye.x, mw, size.x);
        eye.y = hold(eye.y, mh, size.y);
        return Sheet{s, a.x + size.x / 2 - eye.x * mw * s, a.y + size.y / 2 - eye.y * mh * s};
    };
    /* zooms by a factor and keeps what is under the point where it is */
    const auto zoom = [&](double by, ImVec2 p) {
        const Sheet was = lens();
        const double u = (p.x - was.x) / was.s / mw, v = (p.y - was.y) / was.s / mh;
        eye.z *= by;
        const double s = lens().s;
        eye.x = u - (p.x - a.x - size.x / 2) / s / mw;
        eye.y = v - (p.y - a.y - size.y / 2) / s / mh;
    };
    const ImGuiIO& io = ImGui::GetIO();
    const bool hot = ImGui::IsItemHovered(), held = ImGui::IsItemActive();
    if (hot && io.MouseWheel) zoom(std::exp(std::max(-3.f, std::min(3.f, io.MouseWheel)) * .22), io.MousePos);
    if (held && eye.z > 1) { const Sheet l = lens(); eye.x -= io.MouseDelta.x / l.s / mw; eye.y -= io.MouseDelta.y / l.s / mh; }
    if (hot && ImGui::IsMouseDoubleClicked(ImGuiMouseButton_Left)) eye = Eye();
    if ((hot || held) && eye.z > 1) ImGui::SetMouseCursor(held ? ImGuiMouseCursor_ResizeAll : ImGuiMouseCursor_Hand);

    const Sheet l = lens();
    bool marks[8];
    for (int g = 0; g < 8; g++) marks[g] = marked(g);
    d->PushClipRect(a, b, true);
    draw_ground(d, w, l, a, b);
    draw_marks(d, w, l, a, b, show_starts, show_resources, marks);
    if (!fresh && stale_since && platform::now() - stale_since > .2) d->AddRectFilled(a, b, (BACK & 0xffffff) | 0x8c000000);
    d->PopClipRect();

    /* the buttons in the corner */
    const ImVec2 next = ImGui::GetCursorScreenPos();
    const float one = ImGui::GetFrameHeight() * 1.1f, sp = 6 * k, fw = ImGui::CalcTextSize("Fit").x + 20 * k, pw = with_popout ? ImGui::CalcTextSize("Pop out").x + 20 * k + sp : 0;
    ImGui::SetCursorScreenPos({b.x - 14 * k - 2 * one - fw - 2 * sp - pw, a.y + 14 * k});
    ImGui::PushStyleVar(ImGuiStyleVar_ItemSpacing, {sp, sp});
    const ImVec2 middle{a.x + size.x / 2, a.y + size.y / 2};
    ImGui::BeginDisabled(eye.z >= most - 1e-6);
    if (ImGui::Button("+", {one, 0})) zoom(1.6, middle);
    ImGui::EndDisabled();
    ImGui::SetItemTooltip("Zoom in");
    ImGui::SameLine();
    ImGui::BeginDisabled(eye.z <= 1);
    if (ImGui::Button("−", {one, 0})) zoom(1 / 1.6, middle);
    ImGui::SetItemTooltip("Zoom out");
    ImGui::SameLine();
    if (ImGui::Button("Fit", {fw, 0})) eye = Eye();
    ImGui::EndDisabled();
    ImGui::SetItemTooltip("Show the whole map");
    if (with_popout) {
        ImGui::SameLine();
        if (ImGui::Button("Pop out", {pw - sp, 0})) { popout = true; platform::wake(); }
        ImGui::SetItemTooltip("Open the map in its own window, for a second screen. It shows the map as it is in 4000 BC.");
    }
    ImGui::PopStyleVar();
    ImGui::SetCursorScreenPos(next);
}

/* a hidden map gives nothing away: not its picture, nor how it turned out */
void App::info(bool legend) {
    if (!map) return;
    const World& w = map->world;
    std::string t;
    if (S.hide) t = format(" · %d civs", (int)w.starts.size());
    else {
        t = format(" · %d%% land · %d civs, nearest starts about %d tiles apart", round_int(100. * map->tiles / w.n), (int)w.starts.size(), floor_int(w.mindist / 2));
        for (size_t i = 0; i < w.notes.size(); i++) t += (i ? " " : " · ") + w.notes[i];
    }
    ImGui::TextUnformatted(format("%s, %d×%d", SCRIPTS[w.opt.script].name, w.W, w.H).c_str());
    ImGui::SameLine(0, 0);
    /* the rest goes on under the name */
    ImGui::PushStyleColor(ImGuiCol_Text, DIM);
    ImGui::TextWrapped("%s", t.c_str());
    if (legend && !S.hide) {
        std::string l;
        for (int g = 0; g < 8; g++) if (marked(g)) l += std::string(l.empty() ? "" : ", ") + MARKS[g].name;
        l += ", L luxury";
        if (!w.rare.empty()) l += ", R rare luxury";
        ImGui::TextWrapped("%s", l.c_str());
    }
    ImGui::PopStyleColor();
}

void App::bar() {
    info(resources);
    ImGui::BeginDisabled(busy);
    if (ImGui::Checkbox("Hide map", &S.hide)) store_soon();
    ImGui::BeginDisabled(S.hide);
    ImGui::SameLine(0, 16 * k);
    ImGui::Checkbox("Starts", &starts);
    ImGui::SameLine(0, 16 * k);
    ImGui::Checkbox("Resources", &resources);
    ImGui::EndDisabled();
    ImGui::SameLine(0, 18 * k);
    ImGui::TextUnformatted("Seed");
    ImGui::SameLine();
    ImGui::SetNextItemWidth(112 * k);
    ImGui::InputInt("##seed", &number_edit[3], 0);
    if (ImGui::IsItemDeactivatedAfterEdit()) { S.seed = std::max(0, number_edit[3]); redraw(); }
    if (!ImGui::IsItemActive()) number_edit[3] = S.seed;
    ImGui::SameLine();
    if (ImGui::Button("New map")) { S.seed = (int)(platform::random_seed() % 1000000000u); redraw(0); }
    ImGui::SameLine(0, 18 * k);
    if (ImGui::GetContentRegionAvail().x < 380 * k) ImGui::NewLine();
    ImGui::AlignTextToFramePadding();
    ImGui::TextUnformatted("Save as");
    ImGui::SameLine();
    const float bw = ImGui::CalcTextSize("Make save").x + 30 * k;
    ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x - bw - ImGui::GetStyle().ItemSpacing.x);
    if (!save_name_active) save_name = S.name.empty() ? suggested(S.civ) : S.name;
    if (input("##savename", "", save_name, 71)) {
        const std::string t = trim(legal_name(save_name));
        S.name = t == suggested(S.civ) ? "" : t;
        store_soon();
    }
    save_name_active = ImGui::IsItemActive();
    if (ImGui::IsItemDeactivated()) {
        if (S.name.size() > 4 && lower(S.name.substr(S.name.size() - 4)) == ".sav") S.name.resize(S.name.size() - 4);
        while (!S.name.empty() && (S.name.back() == ' ' || S.name.back() == '.')) S.name.pop_back();
    }
    ImGui::SameLine();
    ImGui::BeginDisabled(!map || !fresh);
    if (gold_button("Make save", {bw, 0})) make_save();
    ImGui::EndDisabled();
    ImGui::EndDisabled();
    ImGui::PushFont(nullptr, 12.5f);
    note(!map || !fresh ? " " : format("Map %.2f s", map_seconds) + (save_seconds < 0 ? "" : format(" · Save %.2f s", save_seconds)));
    ImGui::PopFont();
}

/* ---- the save folder, asked for once ---- */
void App::setup() {
    const char* id = "Where are your Civ 3 saves?";
    if (asking && !ImGui::IsPopupOpen(id)) ImGui::OpenPopup(id);
    const ImVec2 room = ImGui::GetMainViewport()->Size;
    ImGui::SetNextWindowPos({room.x / 2, room.y / 2}, ImGuiCond_Always, {.5f, .5f});
    ImGui::SetNextWindowSize({std::min(620 * k, room.x - 30 * k), 0});
    if (!ImGui::BeginPopupModal(id, nullptr, ImGuiWindowFlags_NoTitleBar | ImGuiWindowFlags_NoResize | ImGuiWindowFlags_NoMove)) return;
    ImGui::PushFont(nullptr, 20);
    text(id, GOLD);
    ImGui::PopFont();
    text("Choose the Saves folder inside Civilization III's Conquests folder. New saves go there, and you won't be asked again.");
    const float bw = ImGui::CalcTextSize("Browse…").x + 24 * k;
    ImGui::SetNextItemWidth(ImGui::GetContentRegionAvail().x - bw - ImGui::GetStyle().ItemSpacing.x);
    const bool enter = input("##path", "…\\Conquests\\Saves", path, 1000, ImGuiInputTextFlags_EnterReturnsTrue);
    ImGui::SameLine();
    if (ImGui::Button("Browse…", {bw, 0})) { want_browse = true; why.clear(); }
    text(why.empty() ? " " : why, RED);
    const float cw = ImGui::CalcTextSize("Cancel").x + 24 * k, uw = ImGui::CalcTextSize("Use this folder").x + 24 * k;
    ImGui::SetCursorPosX(ImGui::GetCursorPosX() + ImGui::GetContentRegionAvail().x - uw - (S.folder.empty() ? 0 : cw + ImGui::GetStyle().ItemSpacing.x));
    if (!S.folder.empty()) { if (ImGui::Button("Cancel", {cw, 0})) asking = false; ImGui::SameLine(); }
    if (gold_button("Use this folder", {uw, 0}) || enter) choose_folder();
    if (!asking) ImGui::CloseCurrentPopup();
    ImGui::EndPopup();
}

/* ---- the windows ---- */
void App::forget_pictures() {
    if (!pictures) return;
    ImGui::UnregisterUserTexture(pictures);
    IM_DELETE(pictures);
    pictures = nullptr;
}
static bool page(const char* id) {
    const ImGuiViewport* v = ImGui::GetMainViewport();
    ImGui::SetNextWindowPos(v->Pos);
    ImGui::SetNextWindowSize(v->Size);
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, {0, 0});
    const bool r = ImGui::Begin(id, nullptr, ImGuiWindowFlags_NoDecoration | ImGuiWindowFlags_NoMove | ImGuiWindowFlags_NoSavedSettings | ImGuiWindowFlags_NoBringToFrontOnFocus | ImGuiWindowFlags_NoScrollWithMouse);
    ImGui::PopStyleVar();
    return r;
}
void App::draw_main(float scale) {
    k = scale;
    if (!pictures) {
        std::vector<uint32_t> p;
        if (worker.thumbs(p)) {
            pictures = IM_NEW(ImTextureData)();
            pictures->Create(ImTextureFormat_RGBA32, Worker::THUMB_W * Worker::THUMB_COLUMNS, (int)p.size() / (Worker::THUMB_W * Worker::THUMB_COLUMNS));
            memcpy(pictures->GetPixels(), p.data(), p.size() * 4);
            pictures->SetStatus(ImTextureStatus_WantCreate);
            ImGui::RegisterUserTexture(pictures);
        }
    }
    page("main");
    const ImVec2 room = ImGui::GetContentRegionAvail();
    const float wide = std::max(380 * k, std::min(430 * k, room.x * .33f));
    side(wide);
    ImGui::SameLine(0, 0);
    /* the bar's height depends on what it says; it is known from the frame before */
    static float below = 0;
    const float width = room.x - wide;
    const ImVec2 a = ImGui::GetCursorScreenPos();
    if (!below) below = 130 * k;
    ImGui::BeginGroup();
    stage(eye, eye_of, starts, resources, true, {width, std::max(40.f, room.y - below)});
    ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, {18 * k, 10 * k});
    ImGui::SetCursorScreenPos({a.x, a.y + std::max(40.f, room.y - below)});
    ImGui::BeginChild("bar", {width, 0}, ImGuiChildFlags_AlwaysUseWindowPadding | ImGuiChildFlags_AutoResizeY);
    ImGui::PopStyleVar();
    if (!message.empty()) {
        ImGui::PushStyleColor(ImGuiCol_Border, message_kind == 1 ? GOOD_LINE : message_kind == 2 ? BAD : LINE);
        ImGui::PushStyleColor(ImGuiCol_ChildBg, FIELD);
        ImGui::PushStyleVar(ImGuiStyleVar_ChildRounding, 5 * k);
        ImGui::PushStyleVar(ImGuiStyleVar_WindowPadding, {13 * k, 9 * k});
        ImGui::BeginChild("message", {0, 0}, ImGuiChildFlags_Borders | ImGuiChildFlags_AutoResizeY | ImGuiChildFlags_AlwaysUseWindowPadding);
        ImGui::PopStyleVar(2);
        ImGui::PopStyleColor(2);
        text(message);
        ImGui::EndChild();
    }
    bar();
    ImGui::EndChild();
    const float now = ImGui::GetItemRectSize().y;
    if (std::fabs(now - below) > .5f) { below = now; platform::wake(); }
    ImGui::EndGroup();
    ImDrawList* d = ImGui::GetWindowDrawList();
    d->AddLine({a.x, a.y}, {a.x, a.y + room.y}, LINE);
    d->AddLine({a.x, a.y + room.y - below}, {a.x + width, a.y + room.y - below}, LINE);
    setup();
    ImGui::End();
}
void App::draw_popout(float scale) {
    k = scale;
    page("popout");
    const ImVec2 room = ImGui::GetContentRegionAvail();
    const float row = ImGui::GetFrameHeight() + 14 * k;
    stage(popout_eye, popout_eye_of, popout_starts, popout_resources, false, {room.x, room.y - row});
    ImGui::SetCursorPos({12 * k, room.y - row + 7 * k});
    ImGui::BeginDisabled(S.hide);
    ImGui::Checkbox("Starts", &popout_starts);
    ImGui::SameLine(0, 16 * k);
    ImGui::Checkbox("Resources", &popout_resources);
    ImGui::EndDisabled();
    if (popout_resources && map && !S.hide) {
        std::string l;
        for (int g = 0; g < 8; g++) if (marked(g)) l += std::string(MARKS[g].name) + ", ";
        l += map->world.rare.empty() ? "L luxury" : "L luxury, R rare luxury";
        ImGui::SameLine(0, 16 * k);
        ImGui::PushStyleColor(ImGuiCol_Text, DIM);
        ImGui::TextUnformatted(l.c_str());
        ImGui::PopStyleColor();
    }
    ImGui::End();
}
