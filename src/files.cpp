#include "files.h"

#include <cstring>

#include "platform.h"

using platform::join;

std::string find_saves(const std::string& asked) {
    std::string p = platform::absolute(asked);
    if (p.empty() || !platform::is_folder(p)) return "";
    for (const char* in : {"Conquests", "Saves"}) if (platform::is_folder(join(p, in)) && (strcmp(in, "Saves") == 0 || platform::is_folder(join(join(p, in), "Saves")))) p = join(p, in);
    return p;
}
std::string guess_saves() {
    for (const std::string& p : platform::likely_saves()) if (platform::is_folder(p)) return p;
    return "";
}
std::string legal_name(const std::string& t) {
    std::string o;
    for (size_t i = 0; i < t.size();) {
        const unsigned char c = (unsigned char)t[i];
        if (c < 0x80) { if (c >= 32 && c != 127 && !strchr("\\/:*?\"<>|", c)) o += (char)c; i++; continue; }
        const size_t n = c >= 0xF0 ? 4 : c >= 0xE0 ? 3 : 2;
        if ((c == 0xC2 || c == 0xC3) && i + 1 < t.size() && (c == 0xC3 || (unsigned char)t[i + 1] >= 0xA0)) o += t.substr(i, 2);
        i += n;
    }
    return o;
}
std::string keep_save(const std::string& folder, bool own, const std::string& name, const std::vector<uint8_t>& save, std::string& error) {
    static const std::string YEAR = ", 4000 BC";
    std::string clean = legal_name(name), tail, dir = folder;
    while (!clean.empty() && (clean.back() == ' ' || clean.back() == '.')) clean.pop_back();
    if (clean.empty()) { error = "The save needs a name."; return ""; }
    if (clean.size() > YEAR.size() && !clean.compare(clean.size() - YEAR.size(), YEAR.size(), YEAR)) { clean.resize(clean.size() - YEAR.size()); tail = YEAR; }    /* the number goes before the year */
    if (!platform::is_folder(dir)) { error = "The save folder is gone. Choose it again under Save folder."; return ""; }
    if (own) {
        dir = join(dir, "map-maker");
        if (!platform::is_folder(dir) && !platform::make_folder(dir)) { error = "The map-maker folder could not be made in the save folder."; return ""; }
    }
    for (int i = 1; i < 1000; i++) {
        const std::string file = clean + (i == 1 ? "" : " " + std::to_string(i)) + tail;
        const platform::Put r = platform::write_new(join(dir, file + ".SAV"), save.data(), save.size());
        if (r == platform::Put::DONE) return file;
        if (r == platform::Put::FAILED) break;
    }
    error = "The save could not be written. Windows may not allow that name or writing to the save folder, or the disk is full.";
    return "";
}
