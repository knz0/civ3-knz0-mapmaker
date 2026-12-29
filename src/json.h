/* Just enough JSON for the settings file. */
#pragma once
#include <string>
#include <utility>
#include <vector>

struct Json {
    enum Type { NONE, BOOL, NUMBER, TEXT, LIST, OBJECT } type = NONE;
    bool yes = false;
    double number = 0;
    std::string text;
    std::vector<Json> list;
    std::vector<std::pair<std::string, Json>> object;

    Json() = default;
    Json(bool v) : type(BOOL), yes(v) {}
    Json(int v) : type(NUMBER), number(v) {}
    Json(double v) : type(NUMBER), number(v) {}
    Json(const std::string& v) : type(TEXT), text(v) {}
    Json(const char* v) : type(TEXT), text(v) {}

    const Json* get(const char* key) const;         /* null if it is not there */
    Json& set(const char* key, Json v) { type = OBJECT; object.emplace_back(key, std::move(v)); return *this; }
    void add(Json v) { type = LIST; list.push_back(std::move(v)); }

    /* each leaves its target alone where the key is missing or of another type */
    void read(const char* key, bool& v) const;
    void read(const char* key, int& v) const;
    void read(const char* key, double& v) const;
    void read(const char* key, std::string& v) const;
    void read(const char* key, std::vector<int>& v) const;

    std::string write() const;
    static bool parse(const std::string& s, Json& out);
};
Json numbers(const std::vector<int>& v);
