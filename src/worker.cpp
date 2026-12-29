#include <chrono>

#include "app.h"
#include "draw.h"
#include "files.h"

Worker::Worker() { thread = std::thread([this] { run(); }); }
Worker::~Worker() {
    { std::lock_guard<std::mutex> l(m); stop = true; }
    cv.notify_all();
    thread.join();
}
void Worker::make(const Options& o, double wait) {
    { std::lock_guard<std::mutex> l(m); job = o; has_job = true; has_result = false; asked++; due = platform::now() + wait; }
    cv.notify_all();
}
bool Worker::made(std::shared_ptr<const Made>& map, std::string& e) {
    std::lock_guard<std::mutex> l(m);
    if (!has_result) return false;
    has_result = false;
    map = result;
    e = error;
    result.reset();
    return true;
}
void Worker::save(Order o) {
    { std::lock_guard<std::mutex> l(m); order = std::move(o); has_order = true; }
    cv.notify_all();
}
bool Worker::saved(Saved& s) {
    std::lock_guard<std::mutex> l(m);
    if (!has_saved) return false;
    has_saved = false;
    s = done;
    return true;
}
bool Worker::thumbs(std::vector<uint32_t>& pixels) {
    std::lock_guard<std::mutex> l(m);
    if (!thumbs_ready) return false;
    thumbs_ready = false;
    pixels = std::move(pictures);
    return true;
}

static std::shared_ptr<const Made> make_map(const Options& o) {
    const double t = platform::now();
    World w = generate(o);
    const int tiles = count(w.land());
    return std::make_shared<const Made>(Made{std::move(w), tiles, platform::now() - t});
}
static Worker::Saved write(const Worker::Order& o) {
    Worker::Saved r;
    try {
        World w = o.map->world;
        Game g = o.game;
        Random random;
        random.a = platform::random_seed();
        g.races = players(g, w, random);
        w.starts = seats(w, g, random);
        const std::vector<uint8_t> b = write_save(w, g);
        r.civ = g.races[0];
        std::string name = o.name;
        const std::string any = "Random civ";
        const size_t at = name.find(any);
        if (!g.civ && at != std::string::npos) name.replace(at, any.size(), race(r.civ).leader);
        r.name = keep_save(o.folder, o.own, name, b, r.error);
    } catch (const std::exception& e) { r.error = e.what(); }
    return r;
}

void Worker::run() {
    size_t thumb = 0;
    std::vector<uint32_t> pixels((size_t)THUMB_W * THUMB_COLUMNS * THUMB_H * ((SCRIPTS.size() + THUMB_COLUMNS - 1) / THUMB_COLUMNS));
    std::unique_lock<std::mutex> l(m);
    while (!stop) {
        if (has_order) {
            const Order o = std::move(order);
            has_order = false;
            l.unlock();
            const Saved s = write(o);
            l.lock();
            done = s;
            has_saved = true;
            platform::wake();
            continue;
        }
        if (has_job) {
            const double wait = due - platform::now();
            if (wait > 0) { cv.wait_for(l, std::chrono::duration<double>(wait)); continue; }
            const Options o = job;
            const int id = asked;
            has_job = false;
            l.unlock();
            std::shared_ptr<const Made> r;
            std::string e;
            try { r = make_map(o); } catch (const std::exception& x) { e = x.what(); }
            l.lock();
            if (id != asked) continue;              /* the settings have changed since */
            result = r;
            error = e;
            has_result = true;
            platform::wake();
            continue;
        }
        if (thumb < SCRIPTS.size()) {
            l.unlock();
            Options o;
            o.script = (int)thumb;
            o.width = o.height = THUMB;
            o.civs = 4;
            o.land = SCRIPTS[thumb].land;
            o.water = 1;
            o.huts = o.balance = o.islands = false;
            o.sources = true;
            o.seed = 41;
            try { picture(generate(o), &pixels[(thumb / THUMB_COLUMNS * THUMB_H * THUMB_COLUMNS + thumb % THUMB_COLUMNS) * THUMB_W], THUMB_W, THUMB_H, THUMB_W * THUMB_COLUMNS); }
            catch (const std::exception&) {}
            thumb++;
            l.lock();
            if (thumb == SCRIPTS.size()) { pictures = std::move(pixels); thumbs_ready = true; platform::wake(); }
            continue;
        }
        cv.wait(l);
    }
}
