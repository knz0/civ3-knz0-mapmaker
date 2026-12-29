/* Prints a fingerprint of the map and the save for each line of options it reads, in the order of tests/maps.txt:
 * script width height civs seed land water temp wet tundra isles hills mountains rivers resources flags luxuries middle
 * civ rivals... With --check, a line ends with the fingerprints it should have, and only differences are printed. */
#include <cstdio>
#include <cstring>
#include <iostream>
#include <sstream>

#include "../src/save.h"

static uint32_t mix(uint32_t h, uint32_t v) { for (int k = 0; k < 4; k++) h = (h ^ (v >> 8 * k & 255)) * 16777619u; return h; }

int main(int argc, char** argv) {
    const bool check = argc > 1 && !strcmp(argv[1], "--check");
    std::string line;
    int bad = 0, all = 0;
    while (std::getline(std::cin, line)) {
        std::istringstream in(line);
        std::string id, middle, rest;
        Options o;
        Game g;
        int flags;
        in >> id >> o.width >> o.height >> o.civs >> o.seed >> o.land >> o.water >> o.temp >> o.wet >> o.tundra >> o.isles >> o.hills >> o.mountains >> o.rivers >> o.resources >> flags >> o.luxuries >> middle >> g.civ;
        o.script = script_at(id);
        if (o.script < 0) continue;
        bool* const names[] = {&o.wrap, &o.huts, &o.balance, &o.legendary, &o.split, &o.islands, &o.wonders, &o.volcanoes, &o.sources};
        for (int k = 0; k < 9; k++) *names[k] = flags >> k & 1;
        if (middle != "-") o.middle = middle;
        g.civs = o.civs;
        g.bits = flags >> 9;
        o.coast = seafarers(g);
        o.sail = seafaring(g.civ);
        std::ostringstream out;
        try {
            World w = generate(o);
            uint32_t h = 2166136261u;
            for (const Ints* a : {&w.base, &w.over, &w.good, &w.river, &w.hut, &w.snow, &w.pine, &w.bonus, &w.starts}) for (int v : *a) h = mix(h, (uint32_t)v);
            Random random;
            random.a = 5;
            g.races = players(g, w, random);
            w.starts = seats(w, g, random);
            uint32_t s = 2166136261u;
            for (uint8_t b : write_save(w, g)) s = (s ^ b) * 16777619u;
            char t[40];
            snprintf(t, sizeof t, "%08x %08x %d", h, s, w.tries);
            out << t;
        } catch (const Fail&) { out << "fail"; }
        all++;
        if (!check) { std::cout << out.str() << "\n"; continue; }
        std::string want, part;
        while (in >> part) if (part == "=") break;
        std::getline(in, want);
        if (want != " " + out.str()) { bad++; std::cout << line << "\n   got " << out.str() << "\n"; }
    }
    if (check) std::cout << all - bad << " of " << all << " maps as they should be\n";
    return bad != 0;
}
