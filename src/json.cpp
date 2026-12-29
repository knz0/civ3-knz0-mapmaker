#include "json.h"

#include <cmath>
#include <cstdio>
#include <cstdlib>

const Json* Json::get(const char* key) const {
    for (const auto& p : object) if (p.first == key) return &p.second;
    return nullptr;
}
void Json::read(const char* key, bool& v) const { const Json* j = get(key); if (j && j->type == BOOL) v = j->yes; }
void Json::read(const char* key, double& v) const { const Json* j = get(key); if (j && j->type == NUMBER && std::isfinite(j->number)) v = j->number; }
void Json::read(const char* key, int& v) const { double d = v; read(key, d); if (std::fabs(d) < 2147483000.) v = (int)std::floor(d + .5); }
void Json::read(const char* key, std::string& v) const { const Json* j = get(key); if (j && j->type == TEXT) v = j->text; }
void Json::read(const char* key, std::vector<int>& v) const {
    const Json* j = get(key);
    if (!j || j->type != LIST) return;
    v.clear();
    for (const Json& q : j->list) if (q.type == NUMBER && std::fabs(q.number) < 1e6) v.push_back((int)q.number); else v.push_back(0);
}
Json numbers(const std::vector<int>& v) { Json j; j.type = Json::LIST; for (int x : v) j.add(x); return j; }

static void quote(std::string& o, const std::string& s) {
    o += '"';
    for (unsigned char c : s) {
        if (c == '"' || c == '\\') { o += '\\'; o += (char)c; }
        else if (c < 32) { char t[8]; snprintf(t, sizeof t, "\\u%04x", c); o += t; }
        else o += (char)c;
    }
    o += '"';
}
static void put(std::string& o, const Json& j) {
    char t[40];
    const char* sep = "";
    switch (j.type) {
        case Json::NONE: o += "null"; break;
        case Json::BOOL: o += j.yes ? "true" : "false"; break;
        case Json::NUMBER: snprintf(t, sizeof t, "%.10g", j.number); o += t; break;
        case Json::TEXT: quote(o, j.text); break;
        case Json::LIST: o += '['; for (const Json& q : j.list) { o += sep; sep = ","; put(o, q); } o += ']'; break;
        case Json::OBJECT: o += '{'; for (const auto& p : j.object) { o += sep; sep = ","; quote(o, p.first); o += ':'; put(o, p.second); } o += '}'; break;
    }
}
std::string Json::write() const { std::string o; put(o, *this); return o; }

namespace {
struct Parser {
    const char *p, *end;
    void space() { while (p < end && (*p == ' ' || *p == '\n' || *p == '\r' || *p == '\t')) p++; }
    bool word(const char* w) { const char* q = p; while (*w) if (q >= end || *q++ != *w++) return false; p = q; return true; }
    static void utf8(std::string& o, unsigned c) {
        if (c < 0x80) o += (char)c;
        else if (c < 0x800) { o += (char)(0xC0 | c >> 6); o += (char)(0x80 | (c & 63)); }
        else if (c < 0x10000) { o += (char)(0xE0 | c >> 12); o += (char)(0x80 | (c >> 6 & 63)); o += (char)(0x80 | (c & 63)); }
        else { o += (char)(0xF0 | c >> 18); o += (char)(0x80 | (c >> 12 & 63)); o += (char)(0x80 | (c >> 6 & 63)); o += (char)(0x80 | (c & 63)); }
    }
    bool hex(unsigned& c) {
        if (end - p < 4) return false;
        c = 0;
        for (int i = 0; i < 4; i++) {
            const char h = *p++;
            const int d = h >= '0' && h <= '9' ? h - '0' : h >= 'a' && h <= 'f' ? h - 'a' + 10 : h >= 'A' && h <= 'F' ? h - 'A' + 10 : -1;
            if (d < 0) return false;
            c = c * 16 + (unsigned)d;
        }
        return true;
    }
    bool string(std::string& o) {
        if (p >= end || *p++ != '"') return false;
        while (p < end && *p != '"') {
            if (*p != '\\') { o += *p++; continue; }
            if (++p >= end) return false;
            const char c = *p++;
            unsigned u, v;
            switch (c) {
                case 'n': o += '\n'; break;
                case 't': o += '\t'; break;
                case 'r': o += '\r'; break;
                case 'b': o += '\b'; break;
                case 'f': o += '\f'; break;
                case 'u':
                    if (!hex(u)) return false;
                    if (u >= 0xD800 && u < 0xDC00 && word("\\u") && hex(v)) u = 0x10000 + ((u - 0xD800) << 10) + (v - 0xDC00);
                    utf8(o, u);
                    break;
                default: o += c;
            }
        }
        return p < end && *p++ == '"';
    }
    bool value(Json& j, int depth) {
        space();
        if (p >= end || depth > 20) return false;
        if (word("true")) { j = Json(true); return true; }
        if (word("false")) { j = Json(false); return true; }
        if (word("null")) { j = Json(); return true; }
        if (*p == '"') { j.type = Json::TEXT; return string(j.text); }
        if (*p == '[' || *p == '{') {
            const bool list = *p++ == '[';
            j.type = list ? Json::LIST : Json::OBJECT;
            space();
            if (p < end && *p == (list ? ']' : '}')) { p++; return true; }
            for (;;) {
                std::string key;
                if (!list) { space(); if (!string(key)) return false; space(); if (p >= end || *p++ != ':') return false; }
                Json v;
                if (!value(v, depth + 1)) return false;
                if (list) j.list.push_back(std::move(v)); else j.object.emplace_back(std::move(key), std::move(v));
                space();
                if (p >= end) return false;
                const char c = *p++;
                if (c == (list ? ']' : '}')) return true;
                if (c != ',') return false;
            }
        }
        std::string t;
        while (p < end && ((*p >= '0' && *p <= '9') || *p == '-' || *p == '+' || *p == '.' || *p == 'e' || *p == 'E')) t += *p++;
        if (t.empty()) return false;
        j = Json(strtod(t.c_str(), nullptr));
        return true;
    }
};
}  // namespace
bool Json::parse(const std::string& s, Json& out) {
    Parser q{s.data(), s.data() + s.size()};
    out = Json();
    if (!q.value(out, 0)) return false;
    q.space();
    return q.p == q.end;
}
