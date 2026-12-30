// Dirt Town Mod Loader
//
// A proxy version.dll: Windows loads it from the game folder in place of the system one, it forwards
// every version.dll function to the real one, and it lets mods replace any of the
// game's data files (the ones packed in data.pack) with loose files:
//
//     <game>/mods/<mod name>/override/<path inside data>     e.g. mods/cedar_creek/override/props.toml
//
// and it loads every mod's own code: <game>/mods/<mod name>/*.dll           e.g. mods/trainer/dt_trainer.dll
//
// The file reader is only needed when discovery produces actual overrides.
#include <windows.h>
#include <algorithm>
#include <cstdarg>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <filesystem>
#include <map>
#include <mutex>
#include <set>
#include <string>
#include <vector>
#include "kit.h"
#include "mod_config.h"
#include "mod_dirs.h"
#include "ml_api.h"
#include "luau_bridge.h"

namespace fs = std::filesystem;

// ------------------------------------------------------------------ the real version.dll
// Every export of the system version.dll is forwarded: other modules in the process (Steam's client
// among them) import it by name and get this one.
static HMODULE g_real;
static std::once_flag g_forward;
#define VFN(name) static FARPROC p_##name;
#define VERSION_FUNCS(X) X(GetFileVersionInfoA) X(GetFileVersionInfoByHandle) X(GetFileVersionInfoExA)     X(GetFileVersionInfoExW) X(GetFileVersionInfoSizeA) X(GetFileVersionInfoSizeExA) X(GetFileVersionInfoSizeExW)     X(GetFileVersionInfoSizeW) X(GetFileVersionInfoW) X(VerFindFileA) X(VerFindFileW) X(VerInstallFileA)     X(VerInstallFileW) X(VerLanguageNameA) X(VerLanguageNameW) X(VerQueryValueA) X(VerQueryValueW)
VERSION_FUNCS(VFN)

static void LoadReal() {
    wchar_t sys[MAX_PATH];
    GetSystemDirectoryW(sys, MAX_PATH);
    std::wstring p = std::wstring(sys) + L"\\version.dll";
    g_real = LoadLibraryW(p.c_str());
    if (!g_real) return;
#define VGET(name) p_##name = GetProcAddress(g_real, #name);
    VERSION_FUNCS(VGET)
}

#define FWD(ret, name, params, args) extern "C" ret WINAPI proxy_##name params { std::call_once(g_forward, LoadReal); return p_##name ? ((ret(WINAPI*)params)p_##name) args : (ret)0; }
typedef const char* CSTR; typedef const wchar_t* CWSTR;
FWD(BOOL, GetFileVersionInfoA, (CSTR a, DWORD b, DWORD c, LPVOID d), (a, b, c, d))
FWD(BOOL, GetFileVersionInfoW, (CWSTR a, DWORD b, DWORD c, LPVOID d), (a, b, c, d))
FWD(BOOL, GetFileVersionInfoByHandle, (DWORD a, HANDLE b, LPVOID c, DWORD d), (a, b, c, d))
FWD(BOOL, GetFileVersionInfoExA, (DWORD a, CSTR b, DWORD c, DWORD d, LPVOID e), (a, b, c, d, e))
FWD(BOOL, GetFileVersionInfoExW, (DWORD a, CWSTR b, DWORD c, DWORD d, LPVOID e), (a, b, c, d, e))
FWD(DWORD, GetFileVersionInfoSizeA, (CSTR a, LPDWORD b), (a, b))
FWD(DWORD, GetFileVersionInfoSizeW, (CWSTR a, LPDWORD b), (a, b))
FWD(DWORD, GetFileVersionInfoSizeExA, (DWORD a, CSTR b, LPDWORD c), (a, b, c))
FWD(DWORD, GetFileVersionInfoSizeExW, (DWORD a, CWSTR b, LPDWORD c), (a, b, c))
FWD(DWORD, VerFindFileA, (DWORD a, LPSTR b, LPSTR c, LPSTR d, LPSTR e, PUINT f, LPSTR g, PUINT h), (a, b, c, d, e, f, g, h))
FWD(DWORD, VerFindFileW, (DWORD a, LPWSTR b, LPWSTR c, LPWSTR d, LPWSTR e, PUINT f, LPWSTR g, PUINT h), (a, b, c, d, e, f, g, h))
FWD(DWORD, VerInstallFileA, (DWORD a, LPSTR b, LPSTR c, LPSTR d, LPSTR e, LPSTR f, LPSTR g, PUINT h), (a, b, c, d, e, f, g, h))
FWD(DWORD, VerInstallFileW, (DWORD a, LPWSTR b, LPWSTR c, LPWSTR d, LPWSTR e, LPWSTR f, LPWSTR g, PUINT h), (a, b, c, d, e, f, g, h))
FWD(DWORD, VerLanguageNameA, (DWORD a, LPSTR b, DWORD c), (a, b, c))
FWD(DWORD, VerLanguageNameW, (DWORD a, LPWSTR b, DWORD c), (a, b, c))
FWD(BOOL, VerQueryValueA, (LPCVOID a, CSTR b, LPVOID* c, PUINT d), (a, b, c, d))
FWD(BOOL, VerQueryValueW, (LPCVOID a, CWSTR b, LPVOID* c, PUINT d), (a, b, c, d))

// ------------------------------------------------------------------ log
static std::mutex g_mx;
static FILE* g_log;
static void Log(const char* fmt, ...) {
    if (!g_log) return;
    va_list a; va_start(a, fmt);
    vfprintf(g_log, fmt, a); fputc('\n', g_log); fflush(g_log);
    va_end(a);
}

// ------------------------------------------------------------------ overrides
static fs::path g_game;                                   // folder of dirttown.exe
static std::map<std::string, std::string> g_over;         // "props.toml" -> absolute path (utf-8)
static std::set<std::string> g_seen;

static std::string U8(const fs::path& p) { auto u = p.generic_u8string(); return std::string(u.begin(), u.end()); }
static std::string Lower(std::string s) { for (auto& c : s) { c = (char)tolower((unsigned char)c); if (c == '\\') c = '/'; } return s; }

#define LOADER_VERSION "4.1.8"
static const char kVersionMark[] = "DT-MOD-LOADER-VERSION=" LOADER_VERSION ";";

// Sites a mod ships (mods/<mod>/sites/<site>/<site>.toml) are copied into every player profile's sites
// folder. Only refresh files recorded as unchanged loader copies. A player's
// own work takes priority even when a newer release has a later timestamp.
//
// Each site folder the loader fills gets a note, modloader-installed.txt: the mod folder it came from, then
// one line per file copied (name, size, time). When that mod folder is gone (the player deleted it to
// uninstall), the copies that are still unchanged are removed at the next start, so the site leaves the
// list. Files the player changed or added stay. Saves are kept in the profile's saves folder and are not
// touched.
//
// On the very first start of the game the profile folder does not exist yet when the loader runs, so the
// loader waits for it (up to 5 minutes) on a thread of its own and installs the sites when it appears.
static const wchar_t* kSiteNote = L"modloader-installed.txt";
struct Copied { unsigned long long size; long long time; };

static long long FileTicks(const fs::path& p) {
    std::error_code e; return (long long)fs::last_write_time(p, e).time_since_epoch().count();
}
static bool Same(const fs::path& p, const Copied& c) {
    std::error_code e;
    return fs::is_regular_file(p, e) && fs::file_size(p, e) == c.size && FileTicks(p) == c.time;
}
static std::vector<fs::path> ProfileSites() {
    std::vector<fs::path> out;
    wchar_t* ad = nullptr; size_t n = 0;
    if (_wdupenv_s(&ad, &n, L"APPDATA") || !ad) return out;
    fs::path root = fs::path(ad) / L"Dirt Town";
    free(ad);
    std::error_code ec;
    for (auto& e : fs::directory_iterator(root, ec))
        if (e.is_directory() && fs::is_directory(e.path() / "sites", ec)) out.push_back(e.path() / "sites");
    return out;
}
// the note: line 1 the mod's site folder, then "name<TAB>size<TAB>time" per file
static bool ReadNote(const fs::path& dir, fs::path& from, std::map<std::wstring, Copied>& files) {
    FILE* f = _wfopen((dir / kSiteNote).c_str(), L"rb");
    if (!f) return false;
    char line[2048]; bool first = true;
    while (fgets(line, sizeof line, f)) {
        std::string s(line);
        while (!s.empty() && (s.back() == '\n' || s.back() == '\r')) s.pop_back();
        if (first) { from = fs::path(std::u8string(s.begin(), s.end())); first = false; continue; }
        size_t a = s.find('\t'), b = a == std::string::npos ? a : s.find('\t', a + 1);
        if (b == std::string::npos) continue;
        std::string nm = s.substr(0, a);
        if (nm.empty() || nm.find_first_of("/\\:") != std::string::npos || nm == "." || nm == "..") continue;
        files[fs::path(std::u8string(nm.begin(), nm.end())).wstring()] =
            { strtoull(s.c_str() + a + 1, nullptr, 10), strtoll(s.c_str() + b + 1, nullptr, 10) };
    }
    fclose(f);
    return !first;
}
static void WriteNote(const fs::path& dir, const fs::path& from, const std::map<std::wstring, Copied>& files) {
    std::error_code e;
    if (files.empty()) { fs::remove(dir / kSiteNote, e); return; }
    FILE* f = _wfopen((dir / kSiteNote).c_str(), L"wb");
    if (!f) return;
    fprintf(f, "%s\n", U8(from).c_str());
    for (auto& [nm, c] : files) fprintf(f, "%s\t%llu\t%lld\n", U8(fs::path(nm)).c_str(), c.size, c.time);
    fclose(f);
}

// a site the loader installed whose mod folder is gone: take the unchanged copies back out
static void RemoveOrphanSites(const std::vector<fs::path>& profiles) {
    std::error_code ec;
    for (auto& prof : profiles)
        for (auto& site : fs::directory_iterator(prof, ec)) {
            if (!site.is_directory()) continue;
            fs::path from; std::map<std::wstring, Copied> files;
            if (!ReadNote(site.path(), from, files)) continue;
            std::error_code e;
            if (fs::is_directory(from, e) || (e && e != std::errc::no_such_file_or_directory)) continue;                  // the mod is still installed
            int gone = 0, kept = 0;
            for (auto& [nm, c] : files) {
                fs::path p = site.path() / nm;
                if (Same(p, c) && fs::remove(p, e)) gone++; else if (fs::exists(p, e)) kept++;
            }
            fs::remove(site.path() / kSiteNote, e);
            bool empty = fs::is_empty(site.path(), e);
            if (empty) fs::remove(site.path(), e);
            Log("sites: %s uninstalled (its mod folder %s is gone): %d file(s) removed%s", U8(site.path()).c_str(),
                U8(from).c_str(), gone, kept ? ", files you changed were kept" : (empty ? ", folder removed" : ""));
        }
}

static void InstallSitesInto(const std::vector<fs::path>& profiles) {
    std::error_code ec;
    if (mods::ScanComplete()) RemoveOrphanSites(profiles);
    for (auto& d : mods::Dirs()) {
        fs::path src = d / "sites";
        if (!fs::is_directory(src, ec)) continue;
        for (auto& site : fs::directory_iterator(src, ec)) {
            if (!site.is_directory()) continue;
            for (auto& prof : profiles) {
                fs::path dir = prof / site.path().filename();
                fs::path oldFrom; std::map<std::wstring, Copied> old, now;
                if (ReadNote(dir, oldFrom, old) && oldFrom != site.path()) {
                    Log("sites: %s belongs to a different package, skipped", U8(dir).c_str());
                    continue;
                }
                for (auto& f : fs::directory_iterator(site.path(), ec)) {
                    if (!f.is_regular_file() || !_wcsicmp(f.path().filename().c_str(), kSiteNote)) continue;
                    fs::path dst = dir / f.path().filename();
                    std::wstring nm = f.path().filename().wstring();
                    std::error_code e2;
                    bool have = fs::exists(dst, e2);
                    auto o = old.find(nm);
                    bool ours = have && o != old.end() && Same(dst, o->second);   // still the copy we made
                    if (have && !ours) {
                        Log("sites: kept local file %s", U8(dst).c_str());
                        continue;
                    }
                    if (ours && FileTicks(dst) >= FileTicks(f.path())) {
                        now[nm] = o->second;
                        continue;
                    }
                    fs::create_directories(dir, e2);
                    e2.clear();
                    fs::copy_file(f.path(), dst, ours ? fs::copy_options::overwrite_existing : fs::copy_options::none, e2);
                    Log("sites: %s %s -> %s%s", have ? "updated" : "installed", U8(f.path().filename()).c_str(),
                        U8(dst).c_str(), e2 ? " (FAILED)" : "");
                    if (!e2) now[nm] = { fs::file_size(dst, e2), FileTicks(dst) };
                }
                if (fs::is_directory(dir, ec)) WriteNote(dir, site.path(), now);
            }
        }
    }
}

static DWORD WINAPI WaitForProfile(LPVOID) {
    for (int i = 0; i < 300; i++) {                                    // 5 minutes
        Sleep(1000);
        auto profiles = ProfileSites();
        if (profiles.empty()) continue;
        Sleep(500);                                                     // let the game finish making it
        Log("sites: player profile created, installing sites now");
        InstallSitesInto(profiles);
        return 0;
    }
    Log("sites: no player profile appeared; sites will be installed at the next start");
    return 0;
}

static void InstallSites() {
    auto profiles = ProfileSites();
    if (!profiles.empty()) { InstallSitesInto(profiles); return; }
    bool any = false; std::error_code ec;
    for (auto& d : mods::Dirs()) any = any || fs::is_directory(d / "sites", ec);
    if (!any) return;
    Log("sites: no player profile yet (first start of the game), waiting for it");
    if (HANDLE t = CreateThread(nullptr, 0, WaitForProfile, nullptr, 0, nullptr)) CloseHandle(t);
}

// ------------------------------------------------------------------ code mods
// A mod may ship code: every mods/<mod>/*.dll (the mod folder itself, not its subfolders) is loaded into
// the game at start. They load on a thread of their own, after the game's own DLLs are in.
//
// Hot reload (mod_configs\mod_loader.ini "hot reload = true", docs/HOT_RELOAD.md): each DLL is loaded from a copy in
// mods\.cache\hot, so the mod maker's build can overwrite the real file while the game runs. A watcher sees the new
// file, calls the old build's MLUnload export (if it has one), drops its event callbacks and Luau functions, frees it
// and loads the new build from a fresh copy. A build that used HookCall stays: its hooks cannot be taken out.
struct Plugin {
    fs::path src;
    fs::file_time_type stamp{};
    std::uintmax_t size = 0;
    HMODULE mod = nullptr;
    int gen = 0;
    bool pinned = false;                                  // HookCall: never reloaded
};
static std::vector<Plugin> g_plugins;

static bool Stamp(const fs::path& p, fs::file_time_type& t, std::uintmax_t& n) {
    std::error_code ec;
    t = fs::last_write_time(p, ec); if (ec) return false;
    n = fs::file_size(p, ec); return !ec;
}

static HMODULE LoadCopy(Plugin& pl) {
    std::error_code ec;
    fs::path dir = g_game / "mods" / ".cache" / "hot";
    fs::create_directories(dir, ec);
    fs::path stem = pl.src.stem();
    fs::path dst = dir / (stem.wstring() + L"." + std::to_wstring(++pl.gen) + L".dll");
    fs::remove(dst, ec);
    if (!fs::copy_file(pl.src, dst, fs::copy_options::overwrite_existing, ec)) {
        Log("hot reload: could not copy %s (%s)", U8(pl.src).c_str(), ec.message().c_str());
        return nullptr;
    }
    fs::path pdb = pl.src; pdb.replace_extension(".pdb");     // so a debugger still finds the symbols
    if (fs::is_regular_file(pdb, ec)) fs::copy_file(pdb, dst.parent_path() / (dst.stem().wstring() + L".pdb"), fs::copy_options::overwrite_existing, ec);
    return LoadLibraryW(dst.c_str());
}

static void CallUnload(HMODULE m) {
    using UnloadFn = void (*)(void);
    if (auto f = (UnloadFn)GetProcAddress(m, "MLUnload")) {
        __try { f(); } __except (EXCEPTION_EXECUTE_HANDLER) { Log("hot reload: MLUnload faulted (%08lX)", GetExceptionCode()); }
    }
}

static void Reload(Plugin& pl) {
    std::string name = U8(pl.src.filename());
    std::string why;
    if (pl.pinned || !ml::DropModule(pl.mod, &why)) {
        if (!pl.pinned) Log("hot reload: %s not reloaded: %s. Restart the game to load the new build.", name.c_str(), why.c_str());
        pl.pinned = true;
        ml::Toast(("Restart to load the new " + name).c_str());
        return;
    }
    CallUnload(pl.mod);
    int fns = luau::Forget(pl.mod);
    if (fns) Log("hot reload: %s added %d Luau function%s: the old build stays loaded for the scripts already running "
                 "(new scripts get the new build's)", name.c_str(), fns, fns == 1 ? "" : "s");
    else FreeLibrary(pl.mod);
    pl.mod = LoadCopy(pl);
    if (pl.mod) { Log("hot reload: %s reloaded (build %d)", name.c_str(), pl.gen); ml::Toast(("Reloaded " + name).c_str()); }
    else { Log("hot reload: %s FAILED to load (error %lu)", name.c_str(), GetLastError()); ml::Toast(("Reload failed: " + name).c_str()); }
}

static DWORD WINAPI WatchPlugins(LPVOID) {
    for (;;) {
        Sleep(500);
        for (auto& pl : g_plugins) {
            fs::file_time_type t; std::uintmax_t n;
            if (!Stamp(pl.src, t, n) || (t == pl.stamp && n == pl.size)) continue;
            // the build may still be writing it: wait until it stands still for one look and opens for reading
            Sleep(300);
            fs::file_time_type t2; std::uintmax_t n2;
            if (!Stamp(pl.src, t2, n2) || t2 != t || n2 != n) continue;
            HANDLE h = CreateFileW(pl.src.c_str(), GENERIC_READ, FILE_SHARE_READ, nullptr, OPEN_EXISTING, 0, nullptr);
            if (h == INVALID_HANDLE_VALUE) continue;
            CloseHandle(h);
            pl.stamp = t; pl.size = n;
            Reload(pl);
        }
    }
}

static std::vector<fs::path> g_dlls;
static void CollectPlugins() {
    std::error_code ec;
    for (auto& dir : mods::Dirs()) {
        auto start = g_dlls.size();
        for (auto& f : fs::directory_iterator(dir, ec))
            if (f.is_regular_file(ec) && Lower(U8(f.path().extension())) == ".dll" &&
                Lower(U8(f.path().filename())) != "version.dll") g_dlls.push_back(f.path());
        std::sort(g_dlls.begin() + start, g_dlls.end());
    }
}
static DWORD WINAPI LoadPlugins(LPVOID) {
    std::error_code ec;
    mods::Report();
    auto& dlls = g_dlls;
    std::string hv = Lower(cfg::Get("mod_loader", "hot reload"));
    bool hot = cfg::ModderMode() && (hv == "true" || hv == "1" || hv == "yes" || hv == "on");
    Log("modder mode %s", cfg::ModderMode() ? "on: inspector enabled" : "off");
    if (hot && !dlls.empty()) {
        fs::path dir = g_game / "mods" / ".cache" / "hot";
        fs::remove_all(dir, ec);                          // last session's copies
        Log("hot reload is on: code mods load from copies in %s and reload when their DLL changes", U8(dir).c_str());
    }
    for (auto& p : dlls) {
        Plugin pl; pl.src = p;
        Stamp(p, pl.stamp, pl.size);
        HMODULE m = hot ? LoadCopy(pl) : LoadLibraryW(p.c_str());
        DWORD err = m ? 0 : GetLastError();
        std::lock_guard<std::mutex> lk(g_mx);
        if (m) Log("code mod loaded: %s", U8(p).c_str());
        else Log("code mod FAILED to load (error %lu): %s", err, U8(p).c_str());
        pl.mod = m;
        if (hot && m) g_plugins.push_back(pl);
    }
    if (hot && !g_plugins.empty()) if (HANDLE t = CreateThread(nullptr, 0, WatchPlugins, nullptr, 0, nullptr)) CloseHandle(t);
    return 0;
}

// the part of a game data path after its data folder (".../Dirt Town/data/props.toml" -> "props.toml")
static bool RelData(const std::string& p, std::string& rel) {
    std::string l = Lower(p);
    size_t i = l.rfind("/data/");
    if (i == std::string::npos) return false;
    rel = l.substr(i + 6);
    return !rel.empty();
}

// ------------------------------------------------------------------ the hook
struct GStr { const char* p; size_t n; union { char buf[16]; size_t cap; }; };   // libstdc++ std::string
using ReadFn = uintptr_t(__fastcall*)(const GStr*, void*);
static ReadFn g_orig;

static uintptr_t __fastcall HkRead(const GStr* path, void* out) {
    std::string p;
    if (path && path->p && path->n < 4096) p.assign(path->p, path->n);
    std::string rel;
    if (!p.empty() && RelData(p, rel)) {
        if (cfg::ModderMode()) {
            std::lock_guard<std::mutex> lk(g_mx);
            if (g_seen.insert(rel).second) Log("read %s", rel.c_str());
        }
        // The resolved table is immutable by the time the game reads assets.
        auto it = g_over.find(rel);
        if (it != g_over.end()) {
            std::string alt = it->second;
            GStr s{};
            s.p = alt.data(); s.n = alt.size(); s.cap = alt.capacity();
            uintptr_t r = g_orig(&s, out);
            if (r & 0xff) return r;
            Log("override %s failed, falling back to stock", rel.c_str());
        }
    }
    return g_orig(path, out);
}

static const uint8_t kSig[] = {
    0x41,0x57,0x41,0x56,0x41,0x55,0x41,0x54,0x55,0x57,0x56,0x53,0x48,0x81,0xec,0x28,0x04,0x00,0x00,
    0x48,0x8d,0xbc,0x24,0x80,0x00,0x00,0x00,0x49,0x89,0xcc,0x48,0x8d,0x74,0x24,0x70,0x48,0x89,0xd3,
    0x48,0x89,0x7c,0x24,0x70,0xc6,0x84,0x24,0x80,0x00 };
// Staging5 27700264 has two readers with the same first 40 bytes. Include the
// relative call to the pack accessor to select the one used for game data.
static const uint8_t kSigD928[] = {
    0x41,0x56,0x55,0x57,0x56,0x53,0x48,0x83,0xc4,0x80,0x48,0x8d,0x7c,0x24,0x70,
    0xc6,0x44,0x24,0x70,0x00,0x48,0x89,0xce,0x48,0x89,0xd3,0x48,0x89,0x7c,0x24,
    0x60,0x48,0xc7,0x44,0x24,0x68,0x00,0x00,0x00,0x00,0xe8,0xf3,0x85,0xff,0xff };

static uint8_t* FindReader(size_t& stolen) {
    const bool d928 = mods::GameId() == "d92831bb5c11";
    const auto* sig = d928 ? kSigD928 : kSig;
    const size_t len = d928 ? sizeof kSigD928 : sizeof kSig;
    // Whole, position-independent instructions through lea rdi,[rsp+70h] or sub rsp,428h.
    stolen = d928 ? 15 : 19;
    auto base = (uint8_t*)GetModuleHandleW(nullptr);
    auto dos = (IMAGE_DOS_HEADER*)base;
    auto nt = (IMAGE_NT_HEADERS*)(base + dos->e_lfanew);
    auto sec = IMAGE_FIRST_SECTION(nt);
    for (int i = 0; i < nt->FileHeader.NumberOfSections; i++, sec++) {
        if (!(sec->Characteristics & IMAGE_SCN_MEM_EXECUTE)) continue;
        uint8_t* s = base + sec->VirtualAddress;
        size_t n = sec->Misc.VirtualSize;
        for (size_t j = 0; j + len <= n; j++)
            if (s[j] == sig[0] && !memcmp(s + j, sig, len)) return s + j;
    }
    return nullptr;
}

static void WriteAbsJmp(uint8_t* at, const void* to) {
    at[0] = 0xFF; at[1] = 0x25; *(uint32_t*)(at + 2) = 0; *(const void**)(at + 6) = to;
}

static bool Install() {
    size_t stolen;
    uint8_t* fn = FindReader(stolen);
    if (!fn) { Log("the game's file reader was not found: this build of the game is not supported, no overrides"); return false; }
    auto tramp = (uint8_t*)VirtualAlloc(nullptr, 64, MEM_COMMIT | MEM_RESERVE, PAGE_EXECUTE_READWRITE);
    if (!tramp) return false;
    memcpy(tramp, fn, stolen);
    WriteAbsJmp(tramp + stolen, fn + stolen);
    g_orig = (ReadFn)tramp;
    DWORD old;
    VirtualProtect(fn, stolen, PAGE_EXECUTE_READWRITE, &old);
    WriteAbsJmp(fn, (void*)&HkRead);
    for (size_t i = 14; i < stolen; i++) fn[i] = 0x90;
    VirtualProtect(fn, stolen, old, &old);
    FlushInstructionCache(GetCurrentProcess(), fn, stolen);
    ml::LoaderWrote(fn, stolen);
    Log("file reader hooked at dirttown.exe+0x%llx", (unsigned long long)(fn - (uint8_t*)GetModuleHandleW(nullptr)));
    return true;
}

// ------------------------------------------------------------------ crash note
// When the game crashes, the log gets one line with what crashed and in which file, so a "game will not
// start" report with modloader.log says whether a mod, the loader or the game itself fell over.
// The game's own handler (if it has one) still runs after.
static LPTOP_LEVEL_EXCEPTION_FILTER g_prevFilter;
static LONG WINAPI CrashNote(EXCEPTION_POINTERS* ep) {
    static volatile LONG once = 0;
    if (ep && ep->ExceptionRecord && InterlockedExchange(&once, 1) == 0 && g_log) {
        const EXCEPTION_RECORD* r = ep->ExceptionRecord;
        char mod[MAX_PATH] = "?"; uintptr_t off = (uintptr_t)r->ExceptionAddress;
        HMODULE hm = nullptr;
        if (GetModuleHandleExA(GET_MODULE_HANDLE_EX_FLAG_FROM_ADDRESS | GET_MODULE_HANDLE_EX_FLAG_UNCHANGED_REFCOUNT,
                               (LPCSTR)r->ExceptionAddress, &hm) && hm) {
            char full[MAX_PATH]; DWORD k = GetModuleFileNameA(hm, full, MAX_PATH);
            if (k && k < MAX_PATH) { const char* b = strrchr(full, '\\'); snprintf(mod, sizeof mod, "%s", b ? b + 1 : full); }
            off -= (uintptr_t)hm;
        }
        fprintf(g_log, "CRASH: exception 0x%08lX at %s+0x%llx (loader %s)", (unsigned long)r->ExceptionCode, mod,
                (unsigned long long)off, LOADER_VERSION);
        if (r->ExceptionCode == EXCEPTION_ACCESS_VIOLATION && r->NumberParameters >= 2)
            fprintf(g_log, ", %s address 0x%llx", r->ExceptionInformation[0] == 1 ? "writing" : "reading",
                    (unsigned long long)r->ExceptionInformation[1]);
        fputs("\nCRASH: send this file (mods\\modloader.log) with the report\n", g_log);
        fflush(g_log);
    }
    return g_prevFilter ? g_prevFilter(ep) : EXCEPTION_CONTINUE_SEARCH;
}

// The first game reads can precede any background worker. Keep the synchronous
// discovery barrier and move notifications and native loads out of that path.
static void PrepareGame() {
    wchar_t exe[MAX_PATH];
    GetModuleFileNameW(nullptr, exe, MAX_PATH);
    g_game = fs::path(exe).parent_path();
    std::error_code ec;
    fs::create_directories(g_game / "mods", ec);
    g_log = _wfopen((g_game / "mods" / "modloader.log").c_str(), L"w");
    Log("Dirt Town Mod Loader %s | %s", LOADER_VERSION, kVersionMark);
    cfg::ReadOptions(g_game);
    mods::Prepare(g_game, LOADER_VERSION, Log);
    kit::LoadMods(g_game, g_over, Log);
    cfg::Init(g_game.c_str(), Log);
    CollectPlugins();
    InstallSites();
    if (!g_over.empty()) Install();
    const auto& opt = cfg::Features();
    const bool runtime = !g_dlls.empty() || opt.spawner || opt.luau || opt.developer;
    Log("Plan: %zu override paths, %zu native plugins, spawner %s, extended Luau %s, developer tools %s",
        g_over.size(), g_dlls.size(), opt.spawner ? "on" : "off", opt.luau ? "on" : "off", opt.developer ? "on" : "off");
    ml::Init((uint8_t*)GetModuleHandleW(nullptr), Log);
    ml::SetSite(false, 0, 0, 0, 0);
    if (runtime) {
        g_prevFilter = SetUnhandledExceptionFilter(CrashNote);
        std::vector<std::string> plugins;
        for (auto& p : g_dlls) plugins.push_back(kit::ModName(p.parent_path()));
        if (!kit::PatchGame(Log, plugins) && !g_dlls.empty()) {
            Log("Native plugins skipped on this unsupported game build.");
            g_dlls.clear();
        }
    } else {
        Log("Files and official machines only. Gameplay integration inactive.");
        kit::MenuNote(Log);
    }
    if (!g_dlls.empty() || mods::NeedsReport()) {
        if (HANDLE t = CreateThread(nullptr, 0, LoadPlugins, nullptr, 0, nullptr)) CloseHandle(t);
        else Log("Could not start plugin worker");
    }
}

BOOL WINAPI DllMain(HINSTANCE h, DWORD why, LPVOID) {
    if (why != DLL_PROCESS_ATTACH) return TRUE;
    DisableThreadLibraryCalls(h);
    try { PrepareGame(); }
    catch (const std::exception& e) { Log("Loader startup stopped: %s", e.what()); }
    catch (...) { Log("Loader startup stopped unexpectedly"); }
    return TRUE;
}
