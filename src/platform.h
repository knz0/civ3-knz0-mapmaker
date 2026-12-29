/* What the program asks of the system. All paths and names are UTF-8. */
#pragma once
#include <cstdint>
#include <memory>
#include <string>
#include <vector>

namespace platform {
std::string program_folder();
std::string settings_folder();                      /* the program's own folder, or the user's where that cannot be written */
std::string join(const std::string& a, const std::string& b);
bool is_folder(const std::string& p);
bool make_folder(const std::string& p);
bool writable(const std::string& folder);
bool read(const std::string& p, std::string& out);
bool replace(const std::string& p, const std::string& text);    /* whole or not at all */
enum class Put { DONE, EXISTS, FAILED };
Put write_new(const std::string& p, const void* b, size_t n);   /* never over another file */
/* Held by one copy of the program at a time; others wait for it, at most two seconds. */
struct Lock { virtual ~Lock() = default; };
std::unique_ptr<Lock> lock(const std::string& p);

std::string absolute(const std::string& p);         /* empty if p is not a full path */
std::vector<std::string> likely_saves();            /* where the game's save folder may be */
std::string browse(const std::string& from);        /* the system's own folder window; empty if it was closed */

double now();                                       /* seconds */
uint32_t random_seed();
void wake();                                        /* makes the windows draw again; from any thread */
}  // namespace platform
