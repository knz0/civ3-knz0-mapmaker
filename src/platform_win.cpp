/* What the program asks of Windows. */
#define WIN32_LEAN_AND_MEAN
#define UNICODE
#include <windows.h>
#include <ntsecapi.h>
#include <shlobj.h>
#include <shobjidl.h>

#include "platform.h"

HWND wake_window();                                 /* main.cpp */
HWND owner_window();

namespace {
std::wstring wide(const std::string& s) {
    std::wstring o((size_t)MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), nullptr, 0), 0);
    MultiByteToWideChar(CP_UTF8, 0, s.data(), (int)s.size(), &o[0], (int)o.size());
    return o;
}
std::string narrow(const std::wstring& s) {
    std::string o((size_t)WideCharToMultiByte(CP_UTF8, 0, s.data(), (int)s.size(), nullptr, 0, nullptr, nullptr), 0);
    WideCharToMultiByte(CP_UTF8, 0, s.data(), (int)s.size(), &o[0], (int)o.size(), nullptr, nullptr);
    return o;
}
bool put(const std::wstring& p, const void* b, size_t n, DWORD how) {
    const HANDLE h = CreateFileW(p.c_str(), GENERIC_WRITE, 0, nullptr, how, 0, nullptr);
    if (h == INVALID_HANDLE_VALUE) return false;
    DWORD done = 0;
    bool ok = !n || (WriteFile(h, b, (DWORD)n, &done, nullptr) && done == n);
    if (!CloseHandle(h)) ok = false;
    if (!ok) DeleteFileW(p.c_str());
    return ok;
}
std::wstring unique(const wchar_t* tail) { return L"." + std::to_wstring(GetCurrentProcessId()) + tail; }
std::wstring variable(const wchar_t* name) { wchar_t t[1000]; const DWORD n = GetEnvironmentVariableW(name, t, 1000); return n && n < 1000 ? std::wstring(t, n) : L""; }
struct FileLock : platform::Lock {
    HANDLE h;
    explicit FileLock(HANDLE h) : h(h) {}
    ~FileLock() override { CloseHandle(h); }
};
}  // namespace

namespace platform {
std::string join(const std::string& a, const std::string& b) { return a + (a.empty() || a.back() == '\\' ? "" : "\\") + b; }
bool is_folder(const std::string& p) { const DWORD a = GetFileAttributesW(wide(p).c_str()); return !p.empty() && a != INVALID_FILE_ATTRIBUTES && a & FILE_ATTRIBUTE_DIRECTORY; }
bool make_folder(const std::string& p) { return CreateDirectoryW(wide(p).c_str(), nullptr); }
bool writable(const std::string& folder) {
    const std::wstring p = wide(join(folder, "civ3-map-maker")) + unique(L".test");
    if (!put(p, "x", 1, CREATE_ALWAYS)) return false;
    DeleteFileW(p.c_str());
    return true;
}
std::string program_folder() {
    wchar_t t[2000];
    const DWORD n = GetModuleFileNameW(nullptr, t, 2000);
    const std::wstring p(t, n);
    return narrow(p.substr(0, p.rfind(L'\\')));
}
std::string settings_folder() {
    static const std::string folder = [] {
        const std::string here = program_folder(), base = narrow(variable(L"APPDATA"));
        if (writable(here) || base.empty()) return here;
        const std::string p = join(base, "civ3-map-maker");
        return is_folder(p) || make_folder(p) ? p : here;
    }();
    return folder;
}
bool read(const std::string& p, std::string& out) {
    const HANDLE h = CreateFileW(wide(p).c_str(), GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr, OPEN_EXISTING, 0, nullptr);
    if (h == INVALID_HANDLE_VALUE) return false;
    const DWORD size = GetFileSize(h, nullptr);
    DWORD got = 0;
    bool ok = size && size < 10000000;
    if (ok) { out.resize(size); ok = ReadFile(h, &out[0], size, &got, nullptr) && got == size; }
    CloseHandle(h);
    return ok;
}
bool replace(const std::string& p, const std::string& text) {
    const std::wstring to = wide(p), from = to + unique(L".tmp");
    if (!put(from, text.data(), text.size(), CREATE_ALWAYS)) return false;
    /* another program, such as a virus scanner, may have the file open for a moment */
    for (int i = 0; i < 25; i++) { if (MoveFileExW(from.c_str(), to.c_str(), MOVEFILE_REPLACE_EXISTING | MOVEFILE_WRITE_THROUGH)) return true; Sleep(20); }
    DeleteFileW(from.c_str());
    return false;
}
Put write_new(const std::string& p, const void* b, size_t n) {
    if (put(wide(p), b, n, CREATE_NEW)) return Put::DONE;
    const DWORD e = GetLastError();
    return e == ERROR_FILE_EXISTS || e == ERROR_ALREADY_EXISTS ? Put::EXISTS : Put::FAILED;
}
std::unique_ptr<Lock> lock(const std::string& p) {
    for (int i = 0; i < 100; i++) {
        const HANDLE h = CreateFileW(wide(p).c_str(), GENERIC_WRITE, 0, nullptr, OPEN_ALWAYS, FILE_FLAG_DELETE_ON_CLOSE, nullptr);
        if (h != INVALID_HANDLE_VALUE) return std::make_unique<FileLock>(h);
        Sleep(20);
    }
    return nullptr;
}
std::string absolute(const std::string& p) {
    std::wstring w = wide(p);
    for (wchar_t& c : w) if (c == L'/') c = L'\\';
    if (w.size() >= 2 && w.front() == L'"' && w.back() == L'"') w = w.substr(1, w.size() - 2);
    if (w.size() < 3 || !((w[1] == L':' && w[2] == L'\\') || (w[0] == L'\\' && w[1] == L'\\'))) return "";
    while (w.size() > 3 && w.back() == L'\\') w.pop_back();
    wchar_t t[2000];
    const DWORD n = GetFullPathNameW(w.c_str(), 2000, t, nullptr);
    return n && n < 1000 ? narrow(std::wstring(t, n)) : "";
}
std::vector<std::string> likely_saves() {
    static const char* const GAMES[] = {"", "steamapps\\common\\Sid Meier's Civilization III Complete", "SteamLibrary\\steamapps\\common\\Sid Meier's Civilization III Complete", "GOG Galaxy\\Games\\Civilization III Complete",
        "GOG Games\\Civilization III Complete", "Infogrames Interactive\\Civilization III", "Firaxis Games\\Civilization III Complete"};
    const std::string here = program_folder();
    std::vector<std::string> bases{join(here, ".."), join(here, "..\\.."), narrow(variable(L"ProgramFiles(x86)"))}, r;
    HKEY k;
    if (!RegOpenKeyExW(HKEY_CURRENT_USER, L"Software\\Valve\\Steam", 0, KEY_READ, &k)) {
        wchar_t t[1000] = {0};
        DWORD n = sizeof t - 2;
        if (!RegQueryValueExW(k, L"SteamPath", nullptr, nullptr, (BYTE*)t, &n)) bases.push_back(narrow(t));
        RegCloseKey(k);
    }
    const DWORD drives = GetLogicalDrives();
    for (int d = 2; d < 26; d++) {
        const wchar_t root[] = {(wchar_t)(L'A' + d), L':', L'\\', 0};
        if (drives >> d & 1 && GetDriveTypeW(root) == DRIVE_FIXED) bases.push_back(narrow(root));
    }
    for (const std::string& b : bases) if (!b.empty()) for (const char* g : GAMES) { const std::string p = absolute(join(*g ? join(b, g) : b, "Conquests\\Saves")); if (!p.empty()) r.push_back(p); }
    return r;
}
std::string browse(const std::string& from) {
    std::string r;
    IFileOpenDialog* d;
    if (FAILED(CoCreateInstance(CLSID_FileOpenDialog, nullptr, CLSCTX_INPROC_SERVER, IID_IFileOpenDialog, (void**)&d))) return r;
    DWORD f;
    IShellItem* it;
    d->GetOptions(&f);
    d->SetOptions(f | FOS_PICKFOLDERS | FOS_FORCEFILESYSTEM);
    d->SetTitle(L"Choose Civ 3's Saves folder");
    if (is_folder(from) && SUCCEEDED(SHCreateItemFromParsingName(wide(from).c_str(), nullptr, IID_IShellItem, (void**)&it))) { d->SetFolder(it); it->Release(); }
    if (SUCCEEDED(d->Show(owner_window())) && SUCCEEDED(d->GetResult(&it))) {
        wchar_t* s;
        if (SUCCEEDED(it->GetDisplayName(SIGDN_FILESYSPATH, &s))) { r = narrow(s); CoTaskMemFree(s); }
        it->Release();
    }
    d->Release();
    return r;
}
double now() {
    static const double per = [] { LARGE_INTEGER f; QueryPerformanceFrequency(&f); return 1. / (double)f.QuadPart; }();
    LARGE_INTEGER t;
    QueryPerformanceCounter(&t);
    return (double)t.QuadPart * per;
}
uint32_t random_seed() { uint32_t v = 0; if (!RtlGenRandom(&v, sizeof v)) v = (uint32_t)(now() * 1e6) ^ GetCurrentProcessId() * 2654435761u; return v; }
void wake() { if (const HWND h = wake_window()) PostMessageW(h, WM_APP, 0, 0); }
}  // namespace platform
