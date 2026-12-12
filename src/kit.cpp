// Kit mods: mods made for the Dirt Town Spawn Menu kit (Nexus 62), loaded without its installer.
//
// A kit mod is a folder with a mod.toml and the game files it adds under their game paths:
//
//     mods/example_heavy_dozer/mod.toml
//     mods/example_heavy_dozer/machines/dozer_heavy.toml      -> the game file machines/dozer_heavy.toml
//
// mod.toml (the kit's MODDING_GUIDE.txt): enabled, needs = [files], [[site_edit]] file + find/replace or
// append, [[catalog]] name/display/class/kind/type/carried/price/tagline/group/loose_box, [[byte_patch]].
//
// The kit's installer rewrites dirttown.exe and data.pack. Here:
//  * data: the mod's files become overrides; files its site edits and catalog entries change (site files,
//    ship.toml, shop.toml, ui/machines/<name>.jpg) are read from data.pack (or the override in force),
//    edited the kit's way, written to mods/.cache and served from there. data.pack is never written.
//  * code: the kit's exe changes are applied in memory at start (see PatchGame), for the game build the
//    kit was made for (0.1.0 6681a977bee2). They come from its dirttown_addons.py (kit_dec2.h); the code
//    the kit puts in a new exe section (.dtvar) runs from memory allocated next to the game instead.
#include "kit.h"
#include "inflate.h"
#include "mod_dirs.h"
#include "kit_bring.h"
#include "ml_api.h"
#include "mod_config.h"
#include "kit_spawner.h"
#include "kit_notice.h"
#include "kit_light.h"
#include <windows.h>
#include <algorithm>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <fstream>
#include <iterator>
#include <set>
#include <sstream>
#include <tuple>
#include <vector>

namespace fs = std::filesystem;

#ifndef KIT_PACK_PATH
#define KIT_PACK_PATH(game) ((game) / "data.pack")
#endif

extern "C" void KitItemSpyThunk();
extern "C" uint64_t g_kitItemOrig;
extern "C" uint64_t g_kitHudNext, g_kitLateNext, g_kitMouseNext;

namespace kit {
namespace {

LogFn Log = nullptr;
fs::path g_game;

std::string U8(const fs::path& p) { auto u = p.generic_u8string(); return std::string(u.begin(), u.end()); }
fs::path P(const std::string& u8) { return fs::path(std::u8string(u8.begin(), u8.end())); }
std::string Lower(std::string s) { for (auto& c : s) { c = (char)tolower((unsigned char)c); if (c == '\\') c = '/'; } return s; }

bool ReadAll(const fs::path& p, std::string& out) {
    std::ifstream f(p, std::ios::binary);
    if (!f) return false;
    std::ostringstream ss; ss << f.rdbuf(); out = ss.str();
    return true;
}
bool WriteAll(const fs::path& p, const std::string& data) {
    std::error_code ec; fs::create_directories(p.parent_path(), ec);
    std::ofstream f(p, std::ios::binary | std::ios::trunc);
    if (!f) return false;
    f.write(data.data(), (std::streamsize)data.size());
    return (bool)f;
}

// ================================================================== TOML (the part mod.toml files use)
struct TVal {
    enum Kind { None, Str, Int, Float, Bool, Arr } k = None;
    std::string s; long long i = 0; double f = 0; bool b = false; std::vector<TVal> a;
    double Num() const { return k == Int ? double(i) : f; }
};
using TTable = std::map<std::string, TVal>;
struct TDoc { TTable root; std::map<std::string, std::vector<TTable>> arrays; std::string err; };

struct TomlParser {
    const std::string& t; size_t p = 0; std::string err;
    explicit TomlParser(const std::string& s) : t(s) {}
    bool End() const { return p >= t.size(); }
    char C(size_t o = 0) const { return p + o < t.size() ? t[p + o] : '\0'; }
    bool Starts(const char* s) const { return t.compare(p, strlen(s), s) == 0; }
    void Ws() { while (!End() && (C() == ' ' || C() == '\t')) p++; }
    void WsNl() {                                         // whitespace, newlines and comments
        for (;;) {
            Ws();
            if (C() == '#') { while (!End() && C() != '\n') p++; }
            if (C() == '\n' || C() == '\r') { p++; continue; }
            break;
        }
    }
    void Fail(const char* m) { if (err.empty()) { size_t line = 1 + std::count(t.begin(), t.begin() + std::min(p, t.size()), '\n'); err = std::string(m) + " (line " + std::to_string(line) + ")"; } }
    static void Utf8(std::string& o, unsigned long cp) {
        if (cp < 0x80) o += char(cp);
        else if (cp < 0x800) { o += char(0xC0 | (cp >> 6)); o += char(0x80 | (cp & 0x3F)); }
        else if (cp < 0x10000) { o += char(0xE0 | (cp >> 12)); o += char(0x80 | ((cp >> 6) & 0x3F)); o += char(0x80 | (cp & 0x3F)); }
        else { o += char(0xF0 | (cp >> 18)); o += char(0x80 | ((cp >> 12) & 0x3F)); o += char(0x80 | ((cp >> 6) & 0x3F)); o += char(0x80 | (cp & 0x3F)); }
    }
    bool Escape(std::string& o) {                         // at the char after '\'
        char c = C(); p++;
        switch (c) {
        case 'b': o += '\b'; return true; case 't': o += '\t'; return true; case 'n': o += '\n'; return true;
        case 'f': o += '\f'; return true; case 'r': o += '\r'; return true; case '"': o += '"'; return true;
        case '\\': o += '\\'; return true; case 'e': o += '\x1b'; return true;
        case 'u': case 'U': {
            int n = c == 'u' ? 4 : 8; unsigned long cp = 0;
            for (int i = 0; i < n; i++, p++) {
                char h = C(); int v = isdigit((unsigned char)h) ? h - '0' : (h >= 'a' && h <= 'f') ? h - 'a' + 10 : (h >= 'A' && h <= 'F') ? h - 'A' + 10 : -1;
                if (v < 0) { Fail("bad \\u escape"); return false; }
                cp = cp * 16 + v;
            }
            Utf8(o, cp); return true;
        }
        }
        Fail("bad escape"); return false;
    }
    bool String(std::string& o) {
        if (Starts("\"\"\"")) {                          // multi-line basic
            p += 3; if (C() == '\n') p++;
            for (;;) {
                if (End()) { Fail("unterminated \"\"\" string"); return false; }
                if (Starts("\"\"\"")) {                  // up to two quotes may come right before the closing three
                    size_t q = 0; while (q < 5 && C(q) == '"') q++;
                    o.append(q - 3, '"'); p += q;
                    return true;
                }
                char c = C();
                if (c == '\\') {
                    size_t q = p + 1;                     // line-ending backslash: skip whitespace up to the next text
                    while (q < t.size() && (t[q] == ' ' || t[q] == '\t')) q++;
                    if (q < t.size() && t[q] == '\n') {
                        p = q;
                        while (!End() && (C() == ' ' || C() == '\t' || C() == '\n')) p++;
                        continue;
                    }
                    p++; if (!Escape(o)) return false; continue;
                }
                o += c; p++;
            }
        }
        if (Starts("'''")) {                              // multi-line literal
            p += 3; if (C() == '\n') p++;
            size_t e = t.find("'''", p);
            if (e == std::string::npos) { Fail("unterminated ''' string"); return false; }
            while (e + 3 < t.size() && t[e + 3] == '\'') e++;
            o = t.substr(p, e - p); p = e + 3; return true;
        }
        if (C() == '"') {
            p++;
            for (;;) {
                if (End() || C() == '\n') { Fail("unterminated string"); return false; }
                char c = C();
                if (c == '"') { p++; return true; }
                if (c == '\\') { p++; if (!Escape(o)) return false; continue; }
                o += c; p++;
            }
        }
        if (C() == '\'') {
            p++;
            size_t e = t.find('\'', p);
            if (e == std::string::npos || t.find('\n', p) < e) { Fail("unterminated string"); return false; }
            o = t.substr(p, e - p); p = e + 1; return true;
        }
        return false;
    }
    bool Value(TVal& v) {
        char c = C();
        if (c == '"' || c == '\'') { v.k = TVal::Str; return String(v.s); }
        if (c == '[') {
            p++; v.k = TVal::Arr;
            for (;;) {
                WsNl();
                if (C() == ']') { p++; return true; }
                TVal e; if (!Value(e)) return false;
                v.a.push_back(std::move(e));
                WsNl();
                if (C() == ',') { p++; continue; }
                if (C() == ']') { p++; return true; }
                Fail("bad array"); return false;
            }
        }
        if (c == '{') {                                   // inline table: not used by mod.toml, skipped
            int depth = 0;
            do { if (C() == '{') depth++; else if (C() == '}') depth--; else if (C() == '"' || C() == '\'') { std::string s; if (!String(s)) return false; continue; } p++; } while (!End() && depth > 0);
            v.k = TVal::None; return true;
        }
        if (Starts("true")) { p += 4; v.k = TVal::Bool; v.b = true; return true; }
        if (Starts("false")) { p += 5; v.k = TVal::Bool; v.b = false; return true; }
        size_t s = p;
        while (!End() && (isalnum((unsigned char)C()) || strchr("+-._:", C()))) p++;
        std::string w = t.substr(s, p - s);
        w.erase(std::remove(w.begin(), w.end(), '_'), w.end());
        if (w.empty()) { Fail("missing value"); return false; }
        char* e = nullptr;
        if (w.size() > 2 && w[0] == '0' && (w[1] == 'x' || w[1] == 'o' || w[1] == 'b')) {
            v.k = TVal::Int; v.i = (long long)strtoull(w.c_str() + 2, &e, w[1] == 'x' ? 16 : w[1] == 'o' ? 8 : 2);
        } else if (w.find_first_of(".eE") != std::string::npos || w == "inf" || w == "nan" || w == "+inf" || w == "-inf") {
            v.k = TVal::Float; v.f = strtod(w.c_str(), &e);
        } else { v.k = TVal::Int; v.i = strtoll(w.c_str(), &e, 10); }
        if (!e || *e) { Fail("bad value"); return false; }
        return true;
    }
    bool Key(std::string& k) {
        Ws();
        k.clear();
        for (;;) {
            if (C() == '"' || C() == '\'') { std::string s; if (!String(s)) return false; k += s; }
            else { size_t s = p; while (!End() && (isalnum((unsigned char)C()) || C() == '_' || C() == '-')) p++; if (p == s) { Fail("bad key"); return false; } k += t.substr(s, p - s); }
            Ws();
            if (C() == '.') { p++; k += '.'; Ws(); continue; }
            return true;
        }
    }
    bool Parse(TDoc& d) {
        TTable* cur = &d.root;
        TTable ignored;
        for (;;) {
            WsNl();
            if (End()) break;
            if (Starts("[[")) {
                p += 2; std::string name; if (!Key(name)) break;
                if (!Starts("]]")) { Fail("bad [[table]]"); break; }
                p += 2;
                auto& v = d.arrays[name]; v.emplace_back(); cur = &v.back();
            } else if (C() == '[') {
                p++; std::string name; if (!Key(name)) break;
                if (C() != ']') { Fail("bad [table]"); break; }
                p++; ignored.clear(); cur = &ignored;   // plain tables: not used by mod.toml
            } else {
                std::string k; if (!Key(k)) break;
                if (C() != '=') { Fail("expected ="); break; }
                p++; Ws();
                TVal v; if (!Value(v)) break;
                (*cur)[k] = std::move(v);
            }
            Ws();
            if (C() == '#') while (!End() && C() != '\n') p++;
            if (!End() && C() != '\n') { Fail("junk after a value"); break; }
        }
        d.err = err;
        return err.empty();
    }
};

bool ParseToml(std::string text, TDoc& d) {
    size_t w = 0;                                        // CRLF -> LF, like Python's tomllib
    for (size_t r = 0; r < text.size(); r++) { if (text[r] == '\r' && r + 1 < text.size() && text[r + 1] == '\n') continue; text[w++] = text[r]; }
    text.resize(w);
    if (text.size() >= 3 && (uint8_t)text[0] == 0xEF && (uint8_t)text[1] == 0xBB && (uint8_t)text[2] == 0xBF) text.erase(0, 3);
    TomlParser tp(text);
    return tp.Parse(d);
}
const TVal* Get(const TTable& t, const char* k) { auto it = t.find(k); return it == t.end() ? nullptr : &it->second; }
std::string GetS(const TTable& t, const char* k, const std::string& def = "") { auto v = Get(t, k); return v && v->k == TVal::Str ? v->s : def; }
bool Has(const TTable& t, const char* k) { return Get(t, k) != nullptr; }

// ================================================================== data.pack (format from the kit's tools)
const uint8_t kKey[32] = { 0x13,0xd2,0x7a,0x8a,0xdf,0x02,0x2f,0x76,0xca,0xc1,0x0a,0x0a,0x53,0xbe,0xc4,0x44,
                           0xb6,0xd5,0x16,0x5d,0x27,0xbf,0xf9,0x68,0x5e,0xe5,0x5d,0x3f,0xec,0xd6,0xf7,0x5a };
void Xor(uint8_t* b, size_t n, uint64_t off) { for (size_t i = 0; i < n; i++) b[i] ^= kKey[(off + i) & 31]; }

using dtz::Inflate;                                      // raw DEFLATE: inflate.h (zip mods use it too)

struct PackEntry { uint8_t flag; uint64_t off, raw, stored; };
struct Pack {
    FILE* f = nullptr;
    std::map<std::string, PackEntry> idx;
    ~Pack() { if (f) fclose(f); }
    bool Open(const fs::path& p) {
        f = _wfopen(p.c_str(), L"rb");
        if (!f) return false;
        uint8_t head[32];
        if (fread(head, 1, 32, f) != 32 || memcmp(head, "DIGP", 4)) return false;
        Xor(head + 4, 20, 4);
        uint32_t ver; uint64_t io, il;
        memcpy(&ver, head + 4, 4); memcpy(&io, head + 8, 8); memcpy(&il, head + 16, 8);
        if (ver != 1 || il > (64u << 20)) return false;
        std::vector<uint8_t> b(il);
        if (_fseeki64(f, (long long)io, SEEK_SET) || fread(b.data(), 1, il, f) != il) return false;
        Xor(b.data(), il, io);
        size_t q = 4; uint32_t n; memcpy(&n, b.data(), 4);
        for (uint32_t i = 0; i < n; i++) {
            if (q + 2 > il) return false;
            uint16_t l; memcpy(&l, &b[q], 2); q += 2;
            if (q + l + 25 > il) return false;
            std::string name((const char*)&b[q], l); q += l;
            PackEntry e; e.flag = b[q++];
            memcpy(&e.off, &b[q], 8); memcpy(&e.raw, &b[q + 8], 8); memcpy(&e.stored, &b[q + 16], 8); q += 24;
            idx[Lower(name)] = e;
        }
        return q == il;
    }
    bool Read(const std::string& rel, std::string& out) {
        auto it = idx.find(rel);
        if (it == idx.end() || !f) return false;
        auto& e = it->second;
        std::vector<uint8_t> b(e.stored);
        if (_fseeki64(f, (long long)e.off, SEEK_SET) || fread(b.data(), 1, b.size(), f) != b.size()) return false;
        Xor(b.data(), b.size(), e.off);
        if (!e.flag) { out.assign((const char*)b.data(), b.size()); return true; }
        Inflate z; z.in = b.data(); z.n = b.size(); z.out.reserve(e.raw);
        if (!z.Run() || z.out.size() != e.raw) return false;
        out = std::move(z.out);
        return true;
    }
};

// ================================================================== the mods
std::vector<std::string> g_codeMods;                      // mods with events = [...] (engine changes: the loader's build only)
struct Edit { std::string mod, file; bool hasFind = false, hasRep = false, hasApp = false; std::string find, rep, app, copyFrom, listAdd, shipKind, spawnerDisplay; };

std::map<std::string, SpawnerReplacement> g_spawnerReplacements;
int g_kitMods = 0;

bool Skipped(const std::string& rel, bool topLevel) {   // files of a kit mod that are not game files
    std::string l = Lower(rel);
    if (topLevel && (l == "mod.toml" || l == "readme.txt" || l == "readme.md")) return true;
    if (l.rfind("docs/", 0) == 0) return true;
    if (l.rfind("loader/", 0) == 0) return true;          // the copy of the loader every mod carries (loader.cpp)
    if (topLevel && (l.size() > 4 && (l.compare(l.size() - 4, 4, ".dll") == 0 || l.compare(l.size() - 4, 4, ".zip") == 0))) return true;
    return false;
}

}  // namespace

const SpawnerReplacement* FindSpawnerReplacement(const char* id) {
    const auto found = g_spawnerReplacements.find(id);
    return found == g_spawnerReplacements.end() ? nullptr : &found->second;
}

void LoadMods(const fs::path& game, std::map<std::string, std::string>& over, LogFn log) {
    Log = log; g_game = game;
    std::error_code ec;
    fs::path cache = game / "mods" / ".cache";
    fs::remove_all(cache, ec);

    std::vector<fs::path> dirs;                           // mods (folders and zips, mod_dirs.cpp), then the kit's own folder
    for (auto& d : mods::Dirs()) if (fs::is_regular_file(d / "mod.toml", ec)) dirs.push_back(d);
    {
        std::vector<fs::path> here;
        for (auto& e : fs::directory_iterator(game / "DirtTownSpawnMenu" / "mods", ec))
            if (e.is_directory() && fs::is_regular_file(e.path() / "mod.toml", ec)) here.push_back(e.path());
        std::sort(here.begin(), here.end());
        dirs.insert(dirs.end(), here.begin(), here.end());
    }
    if (dirs.empty()) return;

    std::vector<Edit> edits;
    std::map<std::string, std::string> owner;            // rel -> mod that added it
    std::set<std::string> names;
    for (auto& d : dirs) {
        std::string text, dn = U8(d.filename());
        TDoc doc;
        if (!ReadAll(d / "mod.toml", text) || !ParseToml(text, doc)) { Log("kit mod %s: mod.toml not read: %s", dn.c_str(), doc.err.c_str()); continue; }
        std::string name = GetS(doc.root, "name", dn);
        if (auto v = Get(doc.root, "enabled"); v && v->k == TVal::Bool && !v->b) { Log("kit mod %s: enabled = false, skipped", name.c_str()); continue; }
        if (std::string need = GetS(doc.root, "loader"); !need.empty()) {
            int a = 0, b = 0, ha = 0, hb = 0;
            sscanf_s(need.c_str(), "%d.%d", &a, &b); sscanf_s(ModLoaderVersion(), "%d.%d", &ha, &hb);
            if (a > ha || (a == ha && b > hb)) Log("kit mod %s: made for Mod Loader %s or newer (this is %s): update the loader", name.c_str(), need.c_str(), ModLoaderVersion());
        }
        // a code mod's events (sdk/modloader.h) and settings (mod_configs\<folder>.ini)
        if (auto v = Get(doc.root, "events"); v && v->k == TVal::Arr) {
            std::vector<std::string> ev;
            for (auto& e : v->a) if (e.k == TVal::Str) ev.push_back(e.s);
            ml::Declare(dn, ev);
            if (!ev.empty()) g_codeMods.push_back(name);
        }
        if (auto it = doc.arrays.find("setting"); it != doc.arrays.end()) {
            std::vector<cfg::Setting> st;
            for (auto& s : it->second) {
                cfg::Setting e{ GetS(s, "name"), GetS(s, "default"), GetS(s, "help") };
                if (auto d = Get(s, "default"); d && (d->k == TVal::Int || d->k == TVal::Float || d->k == TVal::Bool)) {
                    char b[48];
                    if (d->k == TVal::Bool) snprintf(b, sizeof b, "%s", d->b ? "true" : "false");
                    else if (d->k == TVal::Int) snprintf(b, sizeof b, "%lld", (long long)d->i);
                    else snprintf(b, sizeof b, "%g", d->Num());
                    e.def = b;
                }
                if (!e.name.empty()) st.push_back(e);
            }
            if (!st.empty()) cfg::Declare(dn.c_str(), name.c_str(), st);
        }
        bool loaderLayout = fs::is_directory(d / "override", ec);     // mods/<mod>/override/...: the loader already has its files
        fs::path files = loaderLayout ? d / "override" : d;
        std::string missing;
        if (auto v = Get(doc.root, "needs"); v && v->k == TVal::Arr)
            for (auto& n : v->a) if (n.k == TVal::Str && !fs::is_regular_file(files / P(n.s), ec)) missing += (missing.empty() ? "" : ", ") + n.s;
        if (!missing.empty()) { Log("kit mod %s: skipped, missing %s (see its README)", name.c_str(), missing.c_str()); continue; }

        int nfiles = 0;
        std::map<std::string, std::string> mine;
        if (!loaderLayout) {
            for (auto it = fs::recursive_directory_iterator(d, ec); it != fs::recursive_directory_iterator(); it.increment(ec)) {
                if (!it->is_regular_file()) continue;
                std::string rel = U8(fs::relative(it->path(), d));
                if (Skipped(rel, it.depth() == 0)) continue;
                mine[Lower(rel)] = U8(it->path());
            }
            for (auto& [rel, abs] : mine) {
                auto o = owner.find(rel);
                if (o != owner.end()) Log("kit mod %s: CONFLICT, %s also comes from %s (%s wins)", name.c_str(), rel.c_str(), o->second.c_str(), name.c_str());
                else if (over.count(rel)) Log("kit mod %s: %s replaces the override from another mod", name.c_str(), rel.c_str());
                owner[rel] = name; over[rel] = abs; nfiles++;
            }
        }
        g_kitMods++;

        int ne = 0;
        if (auto it = doc.arrays.find("site_edit"); it != doc.arrays.end())
            for (auto& t : it->second) {
                Edit e; e.mod = name; e.file = Lower(GetS(t, "file"));
                if (e.file.empty()) { Log("kit mod %s: a [[site_edit]] without file, skipped", name.c_str()); continue; }
                if (Has(t, "find")) { e.hasFind = true; e.find = GetS(t, "find"); }
                if (Has(t, "replace")) { e.hasRep = true; e.rep = GetS(t, "replace"); }
                if (Has(t, "append")) { e.hasApp = true; e.app = GetS(t, "append"); }
                if (mods::GameHasMods() && e.hasFind && e.hasRep)
                    e.spawnerDisplay = GetS(t, "spawner_display");
                edits.push_back(e); ne++;
            }
        // machines from [[catalog]] rows and [[byte_patch]] rows were for game 9b728dc85f75 only (loader 2.x): the
        // game loads machines itself now (the mod's official\ folder, mod_dirs.cpp)
        for (const char* gone : { "catalog", "byte_patch", "excavator_bucket" })
            if (auto it = doc.arrays.find(gone); it != doc.arrays.end() && !it->second.empty())
                Log("kit mod %s: %zu [[%s]] row(s) not used: loader 3 leaves machines to the game's own mods (the mod's official folder)",
                    name.c_str(), it->second.size(), gone);
        Log("kit mod %s %s: %d file(s), %d site edit(s)%s", name.c_str(),
            GetS(doc.root, "version").c_str(), nfiles, ne, loaderLayout ? " (files from its override folder)" : "");
    }
    if (edits.empty()) return;

    // edited copies of game files, in the order the kit applies them
    Pack pack;
    bool havePack = pack.Open(KIT_PACK_PATH(game));
    if (!havePack) Log("kit: data.pack could not be read: site edits and catalog entries are not applied");
    std::map<std::string, std::string> text;              // rel -> edited content so far
    std::map<std::string, SpawnerReplacement> spawnerLabels;
    std::vector<std::string> order;
    std::set<std::string> broken;
    auto base = [&](const std::string& rel, std::string& out) -> bool {
        auto o = over.find(rel);
        if (o != over.end()) return ReadAll(P(o->second), out);
        return havePack && pack.Read(rel, out);
    };
    for (auto& e : edits) {
        if (!e.copyFrom.empty()) {
            std::string b;
            if (base(e.copyFrom, b)) { text[e.file] = b; order.push_back(e.file); }
            continue;
        }
        if (broken.count(e.file)) continue;
        if (!text.count(e.file)) {
            std::string b;
            if (!base(e.file, b)) { Log("kit: %s edits %s, which is not in the game: skipped", e.mod.c_str(), e.file.c_str()); broken.insert(e.file); continue; }
            text[e.file] = b; order.push_back(e.file);
        }
        std::string& s = text[e.file];
        if (!e.shipKind.empty()) {                        // ship.toml: kind = ["kind"] under [items], unless it is there
            if (s.find("\n" + e.shipKind + " =") != std::string::npos || s.rfind(e.shipKind + " =", 0) == 0) continue;
            size_t it = s.find("[items]\n");
            if (it == std::string::npos) { Log("kit: %s: ship.toml has no [items]: %s not made spawnable", e.mod.c_str(), e.shipKind.c_str()); continue; }
            s.insert(it + 8, e.shipKind + " = [\"" + e.shipKind + "\"]\n");
            Log("kit: %s: %s made spawnable on every map (ship.toml)", e.mod.c_str(), e.shipKind.c_str());
            continue;
        }
        if (!e.listAdd.empty()) {                         // [trailer] files = [...]: one more file at the end
            size_t sec = s.find("\n[trailer]"), key = sec == std::string::npos ? sec : s.find("\nfiles", sec + 1);
            size_t nextSec = sec == std::string::npos ? sec : s.find("\n[", sec + 1);
            size_t open = key == std::string::npos ? key : s.find('[', key), close = open == std::string::npos ? open : s.find(']', open);
            if (key == std::string::npos || (nextSec != std::string::npos && key > nextSec) || close == std::string::npos) {
                Log("kit: %s: %s has no [trailer] files list: %s not added", e.mod.c_str(), e.file.c_str(), e.listAdd.c_str());
                continue;
            }
            bool empty = s.find_first_not_of(" \t\r\n", open + 1) == close;
            s.insert(close, (empty ? "\"" : ", \"") + e.listAdd + "\"");
            continue;
        }
        if (e.hasFind) {
            size_t n = 0, at = std::string::npos;
            if (!e.find.empty()) for (size_t q = s.find(e.find); q != std::string::npos; q = s.find(e.find, q + 1)) { if (!n) at = q; n++; }
            if (n != 1) { Log("kit: %s, edit on %s: the text to find occurs %zu times (needs exactly 1), edit skipped", e.mod.c_str(), e.file.c_str(), n); continue; }
            s.replace(at, e.find.size(), e.hasRep ? e.rep : "");
            if (!e.spawnerDisplay.empty()) spawnerLabels[e.file] = { e.spawnerDisplay, e.mod };
        }
        if (e.hasApp) {
            while (!s.empty() && s.back() == '\n') s.pop_back();
            std::string a = e.app;
            while (!a.empty() && a.front() == '\n') a.erase(0, 1);
            while (!a.empty() && a.back() == '\n') a.pop_back();
            s += "\n\n" + a + "\n";
        }
    }
    for (auto& rel : order) {
        if (!text.count(rel)) continue;
        fs::path out = cache / P(rel);
        if (!WriteAll(out, text[rel])) { Log("kit: could not write %s", U8(out).c_str()); continue; }
        over[rel] = U8(out);
        const auto label = spawnerLabels.find(rel);
        if (label != spawnerLabels.end() && rel.starts_with("machines/") && rel.ends_with(".toml")) {
            const std::string id = rel.substr(9, rel.size() - 14);
            g_spawnerReplacements.emplace(id, label->second);
        }
        text.erase(rel);
        Log("kit: %s edited -> %s", rel.c_str(), U8(out).c_str());
    }
}

// ================================================================== writing into the game's code (the light hooks)
namespace {
uint8_t* g_ib;
bool Call5Is(uint32_t at, uint64_t target) {
    const uint8_t* p = g_ib + at;
    return p[0] == 0xE8 && (int64_t)(at + 5) + *(const int32_t*)(p + 1) == (int64_t)target;
}
bool BytesAre(uint32_t at, const char* hex) {
    size_t n = strlen(hex) / 2;
    for (size_t i = 0; i < n; i++) {
        unsigned v; sscanf_s(hex + 2 * i, "%2x", &v);
        if (g_ib[at + i] != v) return false;
    }
    return true;
}
int32_t Rel(const uint8_t* from_next, const uint8_t* to) { return (int32_t)(to - from_next); }
bool Near(const uint8_t* a, const uint8_t* b) { int64_t d = a - b; return d > -0x7FF00000LL && d < 0x7FF00000LL; }

struct Writer {                                          // writes into the game's code, one region at a time
    int n = 0;
    void Put(uint32_t at, const void* src, size_t len) {
        DWORD old;
        VirtualProtect(g_ib + at, len, PAGE_EXECUTE_READWRITE, &old);
        memcpy(g_ib + at, src, len);
        VirtualProtect(g_ib + at, len, old, &old);
        ml::LoaderWrote(g_ib + at, len);
        FlushInstructionCache(GetCurrentProcess(), g_ib + at, len);
        n++;
    }
    void Call(uint32_t at, const uint8_t* to) { uint8_t b[5] = { 0xE8 }; *(int32_t*)(b + 1) = Rel(g_ib + at + 5, to); Put(at, b, 5); }
    void Jmp(uint32_t at, const uint8_t* to, int nops) { uint8_t b[16] = { 0xE9 }; *(int32_t*)(b + 1) = Rel(g_ib + at + 5, to); memset(b + 5, 0x90, nops); Put(at, b, 5 + nops); }
    void Disp(uint32_t dispAt, uint32_t nextAt, const uint8_t* to) { int32_t d = Rel(g_ib + nextAt, to); Put(dispAt, &d, 4); }
};
}  // namespace

// Another build (most likely the game updated): the mods' machines, the F10 spawner and code mods' events are off,
// and in game nothing says so (players press F10 and see nothing). Once per game build a message box (on a thread
// of its own: the game goes on starting) names the mods that are off and what still works. The exe's SHA-256 goes
// to the log (worked out on a thread of its own: 30 MB).
struct BranchJob { uint64_t size; std::string list; fs::path exe; };
static DWORD WINAPI BranchCheck(LPVOID p) {
    BranchJob* j = (BranchJob*)p;
    std::string sha = mods::Sha256File(j->exe);
    Log("kit: dirttown.exe SHA-256 %s", sha.empty() ? "(not read)" : sha.c_str());
    delete j;
    return 0;
}
static void BranchNotice(uint64_t size) {
    std::vector<std::string> mods;
    for (auto& c : g_codeMods)                             // code mods' events are engine changes too
        if (std::find(mods.begin(), mods.end(), c) == mods.end()) mods.push_back(c);
    wchar_t exe[MAX_PATH]; GetModuleFileNameW(nullptr, exe, MAX_PATH);
    if (auto* j = new BranchJob{ size, "", exe }) {
        if (HANDLE h = CreateThread(nullptr, 0, BranchCheck, j, 0, nullptr)) CloseHandle(h); else delete j;
    }
    if (mods.empty()) return;                             // only files and site edits: those work on any build
    std::string list, id = mods::GameId(), num = mods::GameNumber();
    for (size_t i = 0; i < mods.size(); i++) list += (i ? ", " : "") + mods[i];
    std::string game = (num.empty() ? std::string() : num + " ") + (id.empty() ? std::string("unknown build") : id);
    std::string t = "Dirt Town updated (now " + game + "). This mod loader (" + ModLoaderVersion() +
        ") does not know this game build yet, so until a loader update these mods are off:\n\n" + list +
        "\n\nOff with them: the F10 spawner and code mods' in-game parts (windows, cab screens, camera, tick).\n\n"
        "Still working: vehicle mods in the game's own format (the game loads them itself, see its MODS page), "
        "map mods, file mods and the Luau libraries.";
    mods::Notice("build:" + std::to_string(size) + ":" + id, t);
    Log("kit: told the player these mods are off on game %s until a loader update: %s", id.empty() ? "(unknown)" : id.c_str(), list.c_str());
}

// ---- the light hooks: a game build with its own mods (format 1, %APPDATA%\Dirt Town\<id>\mods) has every machine a
// mod can add, so the kit's machine changes are not needed there. What code mods still get from the loader: tick,
// frame (their windows, the slips, the cards), draw_item, cab_screen, camera, and the loader's line on the main menu.
struct LightBuild {
    const char* id; uint64_t size;
    uint32_t springs, springCalls[2];                     // the site's springs, called twice a tick: tick
    uint32_t drawItem;                                    // the draw-item routine (its 0x71-byte body runs on the stub page)
    uint32_t hudSite, hudFn, lateSite, lateFn; const char* lateBefore;   // the main loop's HUD call and the call after it
    int siteReg;                                          // where the main loop keeps the site: 0 r15, 1 rdi, 2 r12
    uint32_t mouseSite; const char* mouseBytes; int mouseLen;            // cmp <flag>, [rsp + x]: the mouse for the UI
    uint32_t cabCall, cabDraw, camCall, camFn, cabChk1, cabChk2;
    uint32_t footCall, footLea, addText;                  // the main menu's foot line (AddText) and its lea of the text
    kit::spawner::LightImGui imgui;
    uint32_t siteMachines, siteSeat, sitePlayer, siteWalkers;   // ml API: machine list, driven number, local player, first figure
    int posSlot;                                          // a machine's position in its vtable (0 = slot 22; 5c25 and 4b79 each added one before it; chk_posslot.py)
};
static const LightBuild kLight[] = {
    { "d688fe6ae923", 32177152,
      0xBFBA10, { 0xE394D2, 0xE3BA27 },
      0x2F08D0,
      0x82105A, 0x809800, 0x821AC6, 0xC07960, "4c89fa4c89f1", 0,
      0x81DB30, "3a9c24c0020000", 7,
      0x7FE5FA, 0x1154FB0, 0x82096F, 0x809260, 0x1154E0B, 0x1154E9D,
      0x11A96A2, 0x11A95CF, 0x1755EF0,
      { 0x209E6E8, 0x1B3C2F8, 0x1B3C2F0, 0x209E760, 0x16E11D0, 0x173340E },
      0x15290, 0x1567C, 0x15734, 0x151C0 },
    // game 0.2.0 (staging 2026-12-08): mapped from d688 with port_tools (fnpair/offpair, chk_6567.py)
    { "6567e33bb70c", 32364032,
      0xC17C50, { 0xE90692, 0xE92BE7 },
      0x300E90,
      0x837DF9, 0x820380, 0x838836, 0xC24240, "4889fa4c89f1", 1,
      0x834780, "3a9c24b0020000", 7,
      0x814FAA, 0x11745B0, 0x837726, 0x81FDE0, 0x117440B, 0x117449D,
      0x11CFCE2, 0x11CFC0F, 0x177BAF0,
      { 0x20CC768, 0x1B6A2F8, 0x1B6A2F0, 0x20CC7E0, 0x1706DD0, 0x175900E },
      0x158A0, 0x15C8C, 0x15D54, 0x157D0 },
    // game 0.2.0 (staging 2026-12-09, Steam build 27267753): mapped from 6567 with port_tools (fnpair/offpair, chk_6567.py)
    { "48a77946f76f", 32450048,
      0xC3AB30, { 0xEADB99, 0xEAFE60 },
      0x32B690,
      0x869D49, 0x851D80, 0x86A8D6, 0xC470E0, "4889fa4c89f1", 1,
      0x866650, "3a9c2470020000", 7,
      0x84683A, 0x118B270, 0x869676, 0x8517E0, 0x118B0CB, 0x118B15D,
      0x11E5A62, 0x11E598F, 0x178A870,
      { 0x20E27C8, 0x1B7B4F8, 0x1B7B4F0, 0x20E2840, 0x1715B50, 0x1767D8E },
      0x15750, 0x15B3C, 0x15BF4, 0x15680 },
    // game 0.2.0 (staging 2026-12-10, Steam build 27290801, wheels + articulation): mapped from 48a7 with port_tools
    // (fnpair/offpair, port_5c25.py, chk_6567.py); site fields +0x20
    { "5c25db8fe242", 32745472,
      0xC74CF0, { 0xEE85D9, 0xEEA8A0 },
      0x35B6D0,
      0x8A2D11, 0x88AEC0, 0x8A2D56, 0xC812A0, "4c89e24c89f1", 2,
      0x89F800, "3a9c2490020000", 7,
      0x87F81A, 0x11C7530, 0x8A2628, 0x88A920, 0x11C738B, 0x11C741D,
      0x1225BB1, 0x1225ADE, 0x17C9DF0,
      { 0x21297A8, 0x1BBB4F8, 0x1BBB4F0, 0x2129820, 0x17550D0, 0x17A730E },
      0x15770, 0x15B5C, 0x15C14, 0x156A0, 23 },
    // game 0.2.0 (staging2 2026-12-11, Steam build 27314317): mapped from 5c25 with port_tools (fnpair, port_4b79.py, chk_6567.py)
    { "4b79ec0bbdee", 32819200,
      0xC80F30, { 0xEF5899, 0xEF7B60 },
      0x366E10,
      0x8BAB11, 0x8A2CC0, 0x8BAB56, 0xC8CB80, "4c89e24c89f1", 2,
      0x8B7600, "3a9c2490020000", 7,
      0x89761A, 0x11D5A30, 0x8BA428, 0x8A2720, 0x11D588B, 0x11D591D,
      0x1234371, 0x123429E, 0x17D86F0,
      { 0x213A7A8, 0x1BCB4B8, 0x1BCB4B0, 0x213A820, 0x17639D0, 0x17B5C0E },
      0x15790, 0x15B7C, 0x15C34, 0x156C0, 24 },
};
static const LightBuild* g_light = nullptr;

extern "C" uint64_t g_kitLightSprings;
extern "C" void KitHudThunkR15();
extern "C" void KitHudLateThunkR15();
extern "C" void KitHudThunkRdi();
extern "C" void KitHudLateThunkRdi();
extern "C" void KitHudThunkR12();
extern "C" void KitHudLateThunkR12();
extern "C" void KitMouseThunkBl();
extern "C" void KitLightSprings();
extern "C" void KitLightTick(uintptr_t site) { ml::Tick(site); }

static bool PatchLight(const LightBuild& L) {
    g_ib = (uint8_t*)GetModuleHandleW(nullptr);
    uint8_t* stubs = nullptr;                             // 14-byte jumps to this DLL, within 2 GB of the game's code
    for (uintptr_t a = ((uintptr_t)g_ib + 0x4000000) & ~(uintptr_t)0xFFFF; a < (uintptr_t)g_ib + 0x60000000; a += 0x10000)
        if ((stubs = (uint8_t*)VirtualAlloc((void*)a, 0x1000, MEM_RESERVE | MEM_COMMIT, PAGE_EXECUTE_READWRITE))) break;
    if (!stubs || !Near(stubs, g_ib) || !Near(stubs + 0x1000, g_ib + 0x1000)) { Log("kit: no memory near the game: no events"); return false; }
    memset(stubs, 0xCC, 0x1000);
    auto absJmp = [](uint8_t* at, const void* to) { at[0] = 0xFF; at[1] = 0x25; memset(at + 2, 0, 4); uint64_t a = (uint64_t)to; memcpy(at + 6, &a, 8); };
    Writer w;
    std::string got;
    // tick
    if (Call5Is(L.springCalls[0], L.springs) && Call5Is(L.springCalls[1], L.springs)) {
        g_kitLightSprings = (uint64_t)(g_ib + L.springs);
        absJmp(stubs + 0x20, (void*)&KitLightSprings);
        for (auto at : L.springCalls) w.Call(at, stubs + 0x20);
        ml::SetAvailable(ML_TICK, true);
        got += " tick";
    } else Log("kit: the game's springs are not what was expected: no tick");
    // draw_item: the routine's entry goes by KitItemSpyThunk, its body runs from the stub page
    if (ml::Wants(ML_DRAW_ITEM)) {
        if (BytesAre(L.drawItem, "4183f801744a4183f802741cc7828000000000000000c5f857c0c5fa118284000000c3") && BytesAre(L.drawItem + 0x70, "c3")) {
            memcpy(stubs + 0x320, g_ib + L.drawItem, 0x71);
            g_kitItemOrig = (uint64_t)(stubs + 0x320);
            absJmp(stubs + 0x300, (void*)&KitItemSpyThunk);
            w.Jmp(L.drawItem, stubs + 0x300, 0);
            ml::SetAvailable(ML_DRAW_ITEM, true);
            got += " draw_item";
        } else Log("kit: the draw-item routine is not what was expected: no draw_item");
    }
    // frame: the HUD call (debug overlay on) and the call after it (always); the mouse for code mods' windows
    bool imgui = kit::spawner::InitLight(g_ib, L.imgui, Log);
    // the spawner (F10): bring to me, at the station, send back, remove, another one; the game's own catalog and order
    if (imgui) kit::spawner::LightSheet(kit::bring::InitLight(g_ib, L.id, Log));
    if (imgui && Call5Is(L.hudSite, L.hudFn) && Call5Is(L.lateSite, L.lateFn) && BytesAre(L.lateSite - 6, L.lateBefore) &&
        BytesAre(L.mouseSite, L.mouseBytes)) {
        g_kitHudNext = (uint64_t)(g_ib + L.hudFn);
        absJmp(stubs + 0x40, L.siteReg == 2 ? (void*)&KitHudThunkR12 : L.siteReg == 1 ? (void*)&KitHudThunkRdi : (void*)&KitHudThunkR15);
        w.Call(L.hudSite, stubs + 0x40);
        g_kitLateNext = (uint64_t)(g_ib + L.lateFn);
        absJmp(stubs + 0x60, L.siteReg == 2 ? (void*)&KitHudLateThunkR12 : L.siteReg == 1 ? (void*)&KitHudLateThunkRdi : (void*)&KitHudLateThunkR15);
        w.Call(L.lateSite, stubs + 0x60);
        // the mouse: the replaced compare runs again on the stub page, then back
        uint8_t* back = stubs + 0x80;
        memcpy(back, g_ib + L.mouseSite, L.mouseLen);
        absJmp(back + L.mouseLen, g_ib + L.mouseSite + L.mouseLen);
        g_kitMouseNext = (uint64_t)back;
        absJmp(stubs + 0xA0, (void*)&KitMouseThunkBl);
        w.Jmp(L.mouseSite, stubs + 0xA0, L.mouseLen - 5);
        ml::SetAvailable(ML_FRAME, true);
        got += " frame";
        if (kit::spawner::LightSheetOn()) got += " spawner";
        if (ml::Wants(ML_CAB_SCREEN) || ml::Wants(ML_CAMERA)) {
            if (Call5Is(L.cabCall, L.cabDraw) && Call5Is(L.camCall, L.camFn) && BytesAre(L.cabChk1, "48894310") && BytesAre(L.cabChk2, "48894308")) {
                kit::light::SetCab(g_ib + L.cabDraw, g_ib + L.camFn);
                absJmp(stubs + 0xC0, (void*)&KitCabScreenCall);
                absJmp(stubs + 0xE0, (void*)&KitCabCamCall);
                w.Call(L.cabCall, stubs + 0xC0);
                w.Call(L.camCall, stubs + 0xE0);
                ml::SetAvailable(ML_CAB_SCREEN, true);
                ml::SetAvailable(ML_CAMERA, true);
                got += " cab_screen camera";
            } else Log("kit: the game's cab screen code is not what was expected: no cab_screen / camera events");
        }
        if (Call5Is(L.footCall, L.addText) && BytesAre(L.footLea, "488d0d")) {
            kit::notice::SetBuild(L.imgui.gimgui, L.addText);
            if (kit::notice::Init(g_ib, Log)) {
                absJmp(stubs + 0x100, (void*)&KitFooterText);
                w.Call(L.footCall, stubs + 0x100);
            }
        } else Log("kit: the main menu's foot line is not what was expected: the loader shows no line or slip there");
    } else Log("kit: the game's HUD calls are not what was expected: no frame (code mods' windows, the loader's slips)");
    Log("kit: game %s has its own mods: light hooks in (%s), %d code changes; machines come from the game's mods folder",
        L.id, got.empty() ? "none" : got.c_str() + 1, w.n);
    return true;
}

bool LightBuildRunning() { return g_light != nullptr; }

void PatchGame(LogFn log) {
    Log = log;
    // also with no kit mod: the spawner (kit_spawner.cpp) lists the game's own machines
    wchar_t exe[MAX_PATH]; GetModuleFileNameW(nullptr, exe, MAX_PATH);
    std::error_code ec;
    uint64_t size = fs::file_size(exe, ec);
    const std::string& id = mods::GameId();
    for (auto& L : kLight)
        if (size == L.size && id == L.id) {
            g_light = &L;
            ml::SetPosSlot(L.posSlot ? L.posSlot : 22);
            ml::SetSite(true, L.siteMachines, L.siteSeat, L.sitePlayer, L.siteWalkers);
            if (PatchLight(L)) ml::EngineOn();
            return;
        }
    Log("kit: this dirttown.exe (%s, %llu bytes) is not a build this loader knows: mod files, site edits, Luau and the "
        "game's own mods are in, code mods' events and the F10 spawner are not", id.empty() ? "build id not found" : id.c_str(),
        (unsigned long long)size);
    BranchNotice(size);
    ml::SetSite(false, 0, 0, 0, 0);                       // no figures for this build: Controlled / PlayerPos answer 0
}

}  // namespace kit

// the name a player sees for a mod machine's site record: "hooklift_d379_2" -> "Long-hood dump truck 2" (the
// catalog's display, the game's number kept), "delivered_" taken off. 0 for anything that is not a mod's catalog
// machine: the asker names it its own way. For code mods (the trainer's labels); the record names stay as they are.
extern "C" int ModLoaderMachineDisplay(const char* record, char* out, unsigned n) {
    (void)record; (void)out; (void)n;                     // loader 3: no catalog machines; the asker names it its own way
    return 0;
}
