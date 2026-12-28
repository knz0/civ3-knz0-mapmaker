/*
 * civ3-map-maker.exe: a map maker for Civilization III: Conquests that needs no
 * game to run.
 *
 * The page (ui.html, gen.js, save.js, facts.js; built into this program) draws
 * the map and writes the save. This program shows the page in a browser window,
 * served on this computer only, asks once where the saves go, and puts them
 * there.
 */
#define WIN32_LEAN_AND_MEAN
#define UNICODE
#define COBJMACROS
#include <winsock2.h>
#include <windows.h>
#include <shellapi.h>
#include <shlobj.h>
#include <shobjidl.h>
#include <stdio.h>
#include <stdlib.h>
#include <string.h>
#include "page.h"

#define TITLE L"Civ 3 Map Maker"
#define LONGEST 1000
static WCHAR g_here[LONGEST], g_saves[LONGEST];                /* our own folder; where the saves go */
static CRITICAL_SECTION g_cs;                                  /* for g_saves */
static volatile LONG g_holds, g_seen, g_browsing;

static int is_dir(const WCHAR* p) { DWORD a = GetFileAttributesW(p); return a != INVALID_FILE_ATTRIBUTES && a & FILE_ATTRIBUTE_DIRECTORY; }
static void join(WCHAR* o, const WCHAR* a, const WCHAR* b) { _snwprintf(o, LONGEST - 1, L"%ls\\%ls", a, b); o[LONGEST - 1] = 0; }
static void wide(WCHAR* o, const char* s) { if (!MultiByteToWideChar(CP_UTF8, 0, s, -1, o, LONGEST)) *o = 0; }
static void utf8(char* o, int n, const WCHAR* s) { if (!WideCharToMultiByte(CP_UTF8, 0, s, -1, o, n, NULL, NULL)) *o = 0; }

static char* slurp(const WCHAR* p, DWORD* n) {
    HANDLE h = CreateFileW(p, GENERIC_READ, FILE_SHARE_READ, NULL, OPEN_EXISTING, 0, NULL);
    if (h == INVALID_HANDLE_VALUE) return NULL;
    DWORD size = GetFileSize(h, NULL), got = 0;
    char* b = size && size < 1000000 ? calloc(size + 1, 1) : NULL;
    if (b && (!ReadFile(h, b, size, &got, NULL) || got != size)) { free(b); b = NULL; }
    CloseHandle(h);
    *n = size;
    return b;
}
static int spill(const WCHAR* p, const void* b, DWORD n, DWORD how) {
    HANDLE h = CreateFileW(p, GENERIC_WRITE, 0, NULL, how, 0, NULL);
    DWORD put = 0;
    if (h == INVALID_HANDLE_VALUE) return 0;
    int ok = WriteFile(h, b, n, &put, NULL) && put == n;
    if (!CloseHandle(h)) ok = 0;
    if (!ok) { DWORD e = GetLastError(); DeleteFileW(p); SetLastError(e); }
    return ok;
}

/* ---- the save folder ---- */

/* The folder meant: the game's own folder and its Conquests folder stand for the Saves folder inside. */
static int find_saves(WCHAR* p) {
    static const WCHAR* const in[] = { L"Conquests\\Saves", L"Saves" };
    WCHAR t[LONGEST];
    size_t n = wcslen(p);
    while (n > 3 && (p[n - 1] == '\\' || p[n - 1] == '/')) p[--n] = 0;
    if (n < 3 || !((p[1] == ':' && (p[2] == '\\' || p[2] == '/')) || (p[0] == '\\' && p[1] == '\\')) || !is_dir(p)) return 0;
    for (int i = 0; i < 2; i++) { join(t, p, in[i]); if (is_dir(t)) { wcscpy(p, t); break; } }
    return 1;
}
/* Where the saves probably are, to fill in the question. */
static void guess(WCHAR* o) {
    static const WCHAR* const game[] = { L"steamapps\\common\\Sid Meier's Civilization III Complete", L"GOG Galaxy\\Games\\Civilization III Complete", L"GOG Games\\Civilization III Complete", L"Infogrames Interactive\\Civilization III", L"Firaxis Games\\Civilization III Complete" };
    WCHAR base[5][LONGEST] = { { 0 } }, t[LONGEST];
    DWORD n = sizeof base[2];
    join(base[0], g_here, L".."); join(base[1], g_here, L"..\\..");
    HKEY k;
    if (!RegOpenKeyExW(HKEY_CURRENT_USER, L"Software\\Valve\\Steam", 0, KEY_READ, &k)) { if (RegQueryValueExW(k, L"SteamPath", NULL, NULL, (BYTE*)base[2], &n)) *base[2] = 0; RegCloseKey(k); }
    GetEnvironmentVariableW(L"ProgramFiles(x86)", base[3], LONGEST);
    wcscpy(base[4], L"C:");
    for (int i = 0; i < 5; i++) for (int j = -1; j < 5; j++) {
        if (!*base[i]) continue;
        if (j < 0) wcscpy(t, base[i]); else join(t, base[i], game[j]);
        join(o, t, L"Conquests\\Saves");
        if (is_dir(o)) { GetFullPathNameW(o, LONGEST, t, NULL); wcscpy(o, t); return; }
    }
    *o = 0;
}
/* Windows' own folder window. Returns 1 with a folder, 0 if it was closed. */
static int browse(WCHAR* p) {
    IFileOpenDialog* d;
    IShellItem* it;
    DWORD f;
    WCHAR* s;
    int ok = 0;
    CoInitializeEx(NULL, COINIT_APARTMENTTHREADED);
    /* the page is another program's window, so this one has to be brought in front of it */
    HWND w = CreateWindowExW(WS_EX_TOPMOST | WS_EX_TOOLWINDOW, L"STATIC", TITLE, WS_POPUP, GetSystemMetrics(SM_CXSCREEN) / 2, GetSystemMetrics(SM_CYSCREEN) / 2, 0, 0, NULL, NULL, NULL, NULL);
    ShowWindow(w, SW_SHOW); SetForegroundWindow(w);
    if (SUCCEEDED(CoCreateInstance(&CLSID_FileOpenDialog, NULL, CLSCTX_INPROC_SERVER, &IID_IFileOpenDialog, (void**)&d))) {
        IFileOpenDialog_GetOptions(d, &f);
        IFileOpenDialog_SetOptions(d, f | FOS_PICKFOLDERS | FOS_FORCEFILESYSTEM);
        IFileOpenDialog_SetTitle(d, L"Choose Civ 3's Saves folder");
        if (is_dir(p) && SUCCEEDED(SHCreateItemFromParsingName(p, NULL, &IID_IShellItem, (void**)&it))) { IFileOpenDialog_SetFolder(d, it); IShellItem_Release(it); }
        if (SUCCEEDED(IFileOpenDialog_Show(d, w)) && SUCCEEDED(IFileOpenDialog_GetResult(d, &it))) {
            if (SUCCEEDED(IShellItem_GetDisplayName(it, SIGDN_FILESYSPATH, &s))) { ok = wcslen(s) < LONGEST - 200; if (ok) wcscpy(p, s); CoTaskMemFree(s); }
            IShellItem_Release(it);
        }
        IFileOpenDialog_Release(d);
    }
    DestroyWindow(w);
    CoUninitialize();
    return ok;
}

/* ---- the page's requests ---- */

static char g_token[40];
static int g_port;

static void sendall(SOCKET s, const char* b, int n) { while (n > 0) { int k = send(s, b, n, 0); if (k <= 0) return; b += k; n -= k; } }
static void reply(SOCKET s, const char* code, const char* type, const void* b, int n) {
    char h[300];
    int k = snprintf(h, sizeof h, "HTTP/1.1 %s\r\nContent-Type: %s\r\nContent-Length: %d\r\nCache-Control: no-store\r\nX-Content-Type-Options: nosniff\r\nConnection: close\r\n\r\n", code, type, n);
    sendall(s, h, k);
    sendall(s, b, n);
}
static void text(SOCKET s, const char* code, const char* t) { reply(s, code, "text/plain; charset=utf-8", t, (int)strlen(t)); }

/* A name, a line end, the save. The save gets that name, with a number if it is taken; own puts it in our folder in the save folder. */
static void keep(SOCKET s, const char* d, int len, int own) {
    static const char year[] = ", 4000 BC";
    char clean[260], file[300];
    WCHAR name[LONGEST], dir[LONGEST], p[LONGEST];
    const char *e = memchr(d, '\n', len < 400 ? len : 400), *tail = "";
    int n = 0, y = (int)strlen(year);
    if (!e || len - (e + 1 - d) < 1000 || memcmp(e + 1, "CIV3", 4)) { text(s, "400 Bad Request", "The save did not arrive whole."); return; }
    for (const char* c = d; c < e && n < 240; c++) if ((unsigned char)*c >= 32 && !strchr("\\/:*?\"<>|", *c)) clean[n++] = *c;
    while (n && (clean[n - 1] == ' ' || clean[n - 1] == '.')) n--;
    clean[n] = 0;
    if (!n) { text(s, "400 Bad Request", "The save needs a name."); return; }
    if (n > y && !strcmp(clean + n - y, year)) { clean[n - y] = 0; tail = year; }                          /* the number goes before the year */
    EnterCriticalSection(&g_cs); wcscpy(dir, g_saves); LeaveCriticalSection(&g_cs);
    if (!is_dir(dir)) { text(s, "409 Conflict", "The save folder is gone. Choose it again under Save folder."); return; }
    if (own) {
        join(p, dir, L"map-maker"); wcscpy(dir, p);
        if (!is_dir(dir) && !CreateDirectoryW(dir, NULL)) { text(s, "500 Error", "The map-maker folder could not be made in the save folder."); return; }
    }
    for (int i = 1; i < 1000; i++) {
        if (i == 1) snprintf(file, sizeof file, "%s%s", clean, tail); else snprintf(file, sizeof file, "%s %d%s", clean, i, tail);
        wide(name, file); wcscat(name, L".SAV");
        join(p, dir, name);
        if (spill(p, e + 1, len - (int)(e + 1 - d), CREATE_NEW)) { text(s, "200 OK", file); return; }        /* never over another save */
        if (GetLastError() != ERROR_FILE_EXISTS) break;
    }
    text(s, "500 Error", "The save could not be written. Windows may not allow that name or writing to the save folder, or the disk is full.");
}
static void set_folder(SOCKET s, const char* d) {
    WCHAR p[LONGEST], t[LONGEST];
    char out[3 * LONGEST];
    wide(p, d);
    if (!find_saves(p) || wcslen(p) > LONGEST - 200) { text(s, "400 Bad Request", "That folder was not found. Choose the Saves folder inside Civilization III's Conquests folder."); return; }
    join(t, p, L"civ3-map-maker.tmp");
    if (!spill(t, "x", 1, CREATE_ALWAYS)) { text(s, "400 Bad Request", "Windows does not allow writing to that folder."); return; }
    DeleteFileW(t);
    EnterCriticalSection(&g_cs); wcscpy(g_saves, p); LeaveCriticalSection(&g_cs);
    utf8(out, sizeof out, p);
    join(t, g_here, L"save-folder.txt"); spill(t, out, (DWORD)strlen(out), CREATE_ALWAYS);
    text(s, "200 OK", out);
}
static void get_folder(SOCKET s) {
    WCHAR p[LONGEST], g[LONGEST] = L"";
    char a[3 * LONGEST], b[3 * LONGEST], j[12 * LONGEST];
    int n = 0;
    EnterCriticalSection(&g_cs); wcscpy(p, g_saves); LeaveCriticalSection(&g_cs);
    if (*p && !is_dir(p)) *p = 0;
    if (!*p) guess(g);
    utf8(a, sizeof a, p); utf8(b, sizeof b, g);
    n += sprintf(j, "{\"folder\":\"");
    for (char* c = a; *c; c++) { if (*c == '\\' || *c == '"') j[n++] = '\\'; j[n++] = *c; }
    n += sprintf(j + n, "\",\"guess\":\"");
    for (char* c = b; *c; c++) { if (*c == '\\' || *c == '"') j[n++] = '\\'; j[n++] = *c; }
    n += sprintf(j + n, "\"}");
    reply(s, "200 OK", "application/json; charset=utf-8", j, n);
}

static DWORD WINAPI client(LPVOID x) {
    SOCKET s = (SOCKET)(UINT_PTR)x;
    int cap = 1 << 16, n = 0, body = 0, len = 0;
    char *b = malloc(cap + 1), hosth[80], path[80] = "", verb[8] = "";
    DWORD to = 20000, k;
    setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, (char*)&to, sizeof to);
    while (b) {
        int r = recv(s, b + n, cap - n, 0);
        if (r <= 0) goto out;
        n += r; b[n] = 0;
        if (!body) {
            char* e = strstr(b, "\r\n\r\n");
            if (e) {
                body = (int)(e + 4 - b);
                e[2] = 0;
                for (char* l = strstr(b, "\r\n"); l; l = strstr(l + 2, "\r\n")) if (!_strnicmp(l + 2, "Content-Length:", 15)) len = atoi(l + 17);
                if (len < 0 || len > 64000000) goto out;
                if (body + len > cap) { char* g = realloc(b, body + len + 1); if (!g) goto out; b = g; cap = body + len; }
            } else if (n >= cap) goto out;
        }
        if (body && n >= body + len) break;
    }
    if (!b) goto out;
    b[body + len] = 0;
    sscanf(b, "%7s %79s", verb, path);
    snprintf(hosth, sizeof hosth, "\r\nHost: 127.0.0.1:%d\r\n", g_port);
    size_t tl = strlen(g_token);
    if (!strstr(b, hosth) || path[0] != '/' || strncmp(path + 1, g_token, tl) || path[1 + tl] != '/') { text(s, "404 Not Found", "Not found"); goto out; }
    const char *q = path + 2 + tl, *d = b + body;
    int post = !strcmp(verb, "POST");
    WCHAR p[LONGEST];
    if (!*q) reply(s, "200 OK", "text/html; charset=utf-8", page, sizeof page);
    else if (!strcmp(q, "hold")) {                          /* open for as long as the page is */
        char c;
        InterlockedIncrement(&g_holds); InterlockedExchange(&g_seen, 1);
        to = 0; setsockopt(s, SOL_SOCKET, SO_RCVTIMEO, (char*)&to, sizeof to);
        while (recv(s, &c, 1, 0) > 0) ;
        InterlockedDecrement(&g_holds);
    } else if (!strcmp(q, "settings")) {
        join(p, g_here, L"settings.json");
        if (post) { spill(p, d, len, CREATE_ALWAYS); text(s, "200 OK", ""); }
        else { char* f = slurp(p, &k); if (f) reply(s, "200 OK", "application/json", f, k); else text(s, "200 OK", "{}"); free(f); }
    } else if (!strcmp(q, "folder")) { if (post) set_folder(s, d); else get_folder(s); }
    else if (!strcmp(q, "browse") && post) {
        char o[3 * LONGEST] = "";
        wide(p, d);
        if (InterlockedExchange(&g_browsing, 1)) text(s, "409 Conflict", "The folder window is already open.");
        else { if (browse(p)) utf8(o, sizeof o, p); InterlockedExchange(&g_browsing, 0); text(s, "200 OK", o); }
    } else if (!strcmp(q, "keep") && post) keep(s, d, len, 0);
    else if (!strcmp(q, "keep-own") && post) keep(s, d, len, 1);
    else text(s, "404 Not Found", "Not found");
out:
    free(b);
    shutdown(s, SD_SEND);
    closesocket(s);
    return 0;
}
static DWORD WINAPI serve(LPVOID ls) {
    for (;;) { SOCKET s = accept((SOCKET)(UINT_PTR)ls, NULL, NULL); if (s != INVALID_SOCKET) CloseHandle(CreateThread(NULL, 0, client, (LPVOID)(UINT_PTR)s, 0, NULL)); }
    return 0;
}
static void open_page(const WCHAR* url) {
    WCHAR a[300];
    _snwprintf(a, 300, L"--app=%ls --window-size=1360,860", url);
    if ((INT_PTR)ShellExecuteW(NULL, L"open", L"msedge.exe", a, NULL, SW_SHOWNORMAL) > 32) return;
    ShellExecuteW(NULL, L"open", url, NULL, NULL, SW_SHOWNORMAL);
}
static int say(const WCHAR* m) { MessageBoxW(NULL, m, TITLE, MB_ICONERROR); return 1; }

typedef BOOLEAN (APIENTRY *rng_t)(PVOID, ULONG);
int main(int argc, char** argv) {
    int no_window = argc == 2 && !strcmp(argv[1], "--no-window");          /* for tests: print the address */
    WCHAR p[LONGEST];
    DWORD k;
    GetModuleFileNameW(NULL, g_here, LONGEST - 200);
    *wcsrchr(g_here, '\\') = 0;
    CreateMutexW(NULL, FALSE, L"civ3-map-maker-standalone");
    if (GetLastError() == ERROR_ALREADY_EXISTS) return say(L"The map maker is already open.");
    InitializeCriticalSection(&g_cs);
    join(p, g_here, L"save-folder.txt");
    char* f = slurp(p, &k);
    if (f) { wide(g_saves, f); if (!find_saves(g_saves)) *g_saves = 0; free(f); }
    unsigned char r[16];
    rng_t rng = (rng_t)(void*)GetProcAddress(LoadLibraryW(L"advapi32.dll"), "SystemFunction036");
    if (!rng || !rng(r, sizeof r)) return say(L"Windows gave no random numbers.");
    for (int i = 0; i < 16; i++) sprintf(g_token + 2 * i, "%02x", r[i]);
    WSADATA wd;
    WSAStartup(0x202, &wd);
    SOCKET ls = socket(AF_INET, SOCK_STREAM, 0);
    struct sockaddr_in a = { 0 };
    int al = sizeof a;
    a.sin_family = AF_INET;
    a.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
    if (bind(ls, (struct sockaddr*)&a, sizeof a) || listen(ls, 16) || getsockname(ls, (struct sockaddr*)&a, &al)) return say(L"The map maker could not open its window: Windows refused a local connection.");
    g_port = ntohs(a.sin_port);
    CloseHandle(CreateThread(NULL, 0, serve, (LPVOID)(UINT_PTR)ls, 0, NULL));
    _snwprintf(p, LONGEST, L"http://127.0.0.1:%d/%hs/", g_port, g_token);
    if (no_window) { printf("%ls\n", p); fflush(stdout); } else open_page(p);
    /* Runs while the page is open. A reload closes it for a moment. */
    for (int gone = 0, waited = 0; gone < 20 && waited < 600; Sleep(500)) {
        if (!g_seen) waited += !no_window;
        gone = g_seen && !g_holds && !g_browsing ? gone + 1 : 0;
    }
    return 0;
}
