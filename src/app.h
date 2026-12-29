/* The windows' contents. The system's side of it, one window and one drawing context for each, is in main.cpp. */
#pragma once
#include <condition_variable>
#include <deque>
#include <memory>
#include <mutex>
#include <thread>

#include "imgui.h"
#include "settings.h"

constexpr const char* TITLE = "Civ 3 Map Maker";

/* makes maps and saves beside the windows, so that they never stand still */
struct Made { World world; int tiles; double seconds; };
class Worker {
public:
    struct Saved { std::string name, error; int civ = 0; double seconds = 0; };
    static constexpr int THUMB = 60;                /* tiles each way of a script's small picture */
    static constexpr int THUMB_W = 196, THUMB_H = 98, THUMB_COLUMNS = 5;

    Worker();
    ~Worker();
    void make(const Options& o, double wait);       /* takes the place of a map not begun yet */
    bool made(std::shared_ptr<const Made>& map, std::string& error);    /* true once for the newest map asked for */
    struct Order { std::shared_ptr<const Made> map; Game game; std::string folder, name; bool own; };
    void save(Order o);
    bool saved(Saved& s);
    bool thumbs(std::vector<uint32_t>& pixels);     /* true once, when the pictures are ready */
private:
    void run();
    std::mutex m;
    std::condition_variable cv;
    bool stop = false, has_job = false, has_result = false, has_order = false, has_saved = false, thumbs_ready = false;
    int asked = 0;
    double due = 0;
    Options job;
    Order order;
    Saved done;
    std::shared_ptr<const Made> result;
    std::string error;
    std::vector<uint32_t> pictures;
    std::thread thread;
};

/* the part of the map a window shows: z times the size that shows all of it, with (x,y) of the map, 0 to 1, in the middle */
struct Eye { double z = 1, x = .5, y = .5; };

class App {
public:
    void start();
    void poll();                                    /* before each frame: takes what the worker finished */
    void draw_main(float k);                        /* k: the scale of the screen the window is on */
    void draw_popout(float k);
    void focused();                                 /* another copy may have changed the presets */
    void close();                                   /* the main window closes: the settings are kept */
    double next_wake() const;                       /* when something changes by itself; a time by platform::now() */
    void browsed(const std::string& p);

    static void style(float k);
    void forget_pictures();                         /* before the main window's drawing context goes */
    Ints& window(bool popout) { return popout ? S.popout_window : S.window; }
    bool popout = false;                            /* the map's own window is wanted */
    bool want_browse = false;
    std::string browse_from() const { return path; }

private:
    /* side panel */
    void side(float width);
    void preset_row();
    void scripts(Group g);
    void promises_box();
    void game_part();
    void map_part();
    void custom_part();
    void rules_part();
    void cheat_part();
    bool slider(const char* label, double& v, double lo, double hi, double step, const std::string& text, bool off = false);
    bool slider(const char* label, int& v, int lo, int hi, const std::string& text, bool off = false);
    bool civ_combo(const char* id, int& v);
    /* main part */
    void stage(Eye& eye, std::string& of, bool show_starts, bool show_resources, bool with_popout, ImVec2 size);
    void info(bool resources);
    void bar();
    void setup();

    const Script& script() const { return SCRIPTS[script_at(S.map.script)]; }
    bool plain_kit() const { return S.kit == Kit{}; }
    void redraw(double wait = .12);
    void store_soon() { store_at = platform::now() + .6; }
    void shape(int k);
    void use_preset(const std::string& name);
    void name_preset();
    std::string suggested(int civ) const;
    void say(const std::string& t, int kind = 0) { message = t; message_kind = kind; }     /* 1 good, 2 bad */
    void make_save();
    void choose_folder();
    bool marked(int good) const { return good < 4 || (S.map.balance && has(S.map.strategics, good)); }

    Store store;
    Settings S;
    Worker worker;
    std::shared_ptr<const Made> map;
    std::string failed, message;
    int message_kind = 0;
    bool fresh = false, busy = false;               /* fresh: the map is the one the settings ask for */
    double stale_since = 0, store_at = 0, save_began = 0, save_seconds = -1, map_seconds = 0;
    Eye eye, popout_eye;
    std::string eye_of, popout_eye_of;
    bool starts = false, resources = false, popout_starts = false, popout_resources = false;
    std::string naming, preset_name, preset_note, save_name;
    double sure_until = 0;
    bool focus_name = false, save_name_active = false, asking = false;
    std::string path, why;
    int number_edit[4] = {0, 0, 0, 0};
    ImTextureData* pictures = nullptr;
    float k = 1;
};
