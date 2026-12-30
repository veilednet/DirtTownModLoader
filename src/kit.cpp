// Optional gameplay integration, selected after manifest discovery.
#include "kit.h"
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

extern "C" void KitItemSpyThunk();
extern "C" uint64_t g_kitItemOrig;
extern "C" uint64_t g_kitHudNext, g_kitLateNext, g_kitMouseNext;

namespace kit {
namespace {

LogFn Log = nullptr;


}  // namespace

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

// Explain why requested gameplay events are unavailable.
static void BranchNotice(uint64_t size, const std::vector<std::string>& plugins) {
    std::vector<std::string> mods;
    for (auto* names : { &EventMods(), &plugins })          // a plugin needs no events to be off here
        for (auto& c : *names)
            if (std::find(mods.begin(), mods.end(), c) == mods.end()) mods.push_back(c);
    if (mods.empty()) return;                             // only files and site edits: those work on any build
    std::string list, id = mods::GameId(), num = mods::GameNumber();
    for (size_t i = 0; i < mods.size(); i++) list += (i ? ", " : "") + mods[i];
    std::string game = (num.empty() ? std::string() : num + " ") + (id.empty() ? std::string("unknown build") : id);
    std::string t = "Dirt Town updated (now " + game + "). This mod loader (" + ModLoaderVersion() +
        ") does not know this game build yet, so until a loader update these mods are off:\n\n" + list +
        "\n\nOfficial machines and compatible file mods can still load. Runtime tools are off.";
    mods::Notice("build:" + std::to_string(size) + ":" + id + "|" + list, t);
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
    int siteReg;                                          // where the main loop keeps the site: 0 r15, 1 rdi, 2 r12, 3 r14
    uint32_t mouseSite; const char* mouseBytes; int mouseLen;            // cmp <flag>, [rsp + x]: the mouse for the UI
    uint32_t cabCall, cabDraw, camCall, camFn, cabChk1, cabChk2;
    uint32_t footCall, footLea, addText;                  // the main menu's foot line (AddText) and its lea of the text
    kit::spawner::LightImGui imgui;
    uint32_t siteMachines, siteSeat, sitePlayer, siteWalkers;   // ml API: machine list, driven number, local player, first figure
    int posSlot;                                          // a machine's position in its vtable (0 = slot 22; checked per build with chk_posslot.py)
    bool counted = false;                                 // the site's lists: pointer and count (else pointer and end)
    bool mouseAl = false;
    uint32_t meshReadLimit = 0, meshCheckLimit = 0;       // 16 MiB DIGM cap sites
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
    // Staging2 0.2.0, Steam build 27345207.
    { "3c3449b46d64", 33298944,
      0xCDD070, { 0xF518D9, 0xF53BA0 },
      0x38B090,
      0x9184A7, 0x8F2DE0, 0x912296, 0xCE8CC0, "4c89e24c89f1", 2,
      0x90EB90, "3a9c2490020000", 7,
      0x8E767A, 0x1232A30, 0x911BF8, 0x8F2840, 0x123288B, 0x123291D,
      0x1295DF5, 0x1295D1D, 0x183EDB0,
      { 0x21B08E8, 0x1C34538, 0x1C34530, 0x21B0960, 0x17CA090, 0x181C2CE },
      0x15110, 0x154EC, 0x155B4, 0x15040, 28 },
    // Public 0.2.0, Steam build 27366926. Same site layout as 27345207.
    { "25c710534b58", 33303552,
      0xCDD0B0, { 0xF51919, 0xF53BE0 },
      0x38B090,
      0x918397, 0x8F2F20, 0x9121F6, 0xCE8D00, "4c89e24c89f1", 2,
      0x90EAE0, "3a9c2490020000", 7,
      0x8E767A, 0x1233130, 0x911B58, 0x8F2980, 0x1232F8B, 0x123301D,
      0x12964F5, 0x129641D, 0x183F930,
      { 0x21B18E8, 0x1C35558, 0x1C35550, 0x21B1960, 0x17CAC10, 0x181CE4E },
      0x15110, 0x154EC, 0x155B4, 0x15040, 28 },
    // Staging3 27397682. Main loop keeps the site in r15.
    { "2d4db417ddf2", 34116608,
      0xD45D30, { 0xFC8524, 0xFCAB49 },
      0x3B8670,
      0x97BD68, 0x942B60, 0x975B2B, 0xD51D40, "488b8c24d00000004c89fa", 0,
      0x972500, "3a9c24f0020000", 7,
      0x936B3A, 0x12BC9B0, 0x975497, 0x9425C0, 0x12BC80B, 0x12BC89D,
      0x13226FF, 0x132262C, 0x18E0D70,
      { 0x22776A8, 0x1CEA598, 0x1CEA590, 0x2277720, 0x186C050, 0x18BE28E },
      0x15240, 0x1563C, 0x156F4, 0x15170, 30 },
    // Staging3 27427751. Mapped from 2d4db417ddf2; the mouse flag sits 0x10 lower on the stack.
    { "a6b08be93651", 34274304,
      0xD558F0, { 0xFDC264, 0xFDE899 },
      0x3C2130,
      0x98A0DB, 0x950740, 0x983FAB, 0xD61900, "488b8c24d00000004c89fa", 0,
      0x9808C0, "3a9c24e0020000", 7,
      0x94437A, 0x12D7730, 0x983917, 0x9501A0, 0x12D758B, 0x12D761D,
      0x133BFBF, 0x133BEEC, 0x1902670,
      { 0x229E6E8, 0x1D0D658, 0x1D0D650, 0x229E760, 0x188D950, 0x18DFB8E },
      0x153F0, 0x157EC, 0x158B4, 0x15320, 30 },
    // Staging3 27489676. Mapped from a6b08be93651; the late call takes the site from r13 now, the mouse flag is back at 0x2F0.
    { "6b14b4017d86", 34386712,
      0xD60830, { 0xFED7A4, 0xFEFDD9 },
      0x3CC0D0,
      0x99484A, 0x95B5C0, 0x98E6F6, 0xD6C100, "4c89fa4c89e9", 0,
      0x98AF90, "3a9c24f0020000", 7,
      0x94E53A, 0x12ECFB0, 0x98E077, 0x95B020, 0x12ECE0B, 0x12ECE9D,
      0x1351BFF, 0x1351B2C, 0x1918A30,
      { 0x22B6728, 0x1D24658, 0x1D24650, 0x22B67A0, 0x18A3D10, 0x18F5F4E },
      0x154A0, 0x1589C, 0x15954, 0x153D0, 30 },
    // Public and staging3 27535554. The main loop keeps the site in r14, and the site's lists are a pointer and a count.
    { "8bc760ee0dcf", 34397464,
      0xD3DD70, { 0xFAC204, 0xFAED43 },
      0x3F02E0,
      0x97AAA4, 0x947150, 0x974646, 0xD486E0, "4c89f24c89e9", 3,
      0x971330, "3a9c2450020000", 7,
      0x939F16, 0x1284E30, 0x973FA7, 0x946BB0, 0x1284C8B, 0x1284D1D,
      0x12E9AD4, 0x12E99FC, 0x18B8BB0,
      { 0x22BA728, 0x1D25678, 0x1D25670, 0x22BA7A0, 0x1843E90, 0x18960CE },
      0x15760, 0x15B5C, 0x15C14, 0x15690, 30, true },
    // Staging4 27601761. The late call still passes the site in r14. Position moved to slot 31.
    { "c0b48cb517ec", 33489688,
      0xCD13D0, { 0xF2F6BF, 0xF32304 },
      0x404130,
      0x959C49, 0x923D80, 0x9535BB, 0xCDC960, "488b8c24b00000004c89f2", 3,
      0x950130, "3a9c2480030000", 7,
      0x915C96, 0x120DBF0, 0x952F17, 0x9237E0, 0x120DA4B, 0x120DADD,
      0x126460E, 0x1264536, 0x1845F30,
      { 0x21DC4A8, 0x1C9E238, 0x1C9E230, 0x21DC520, 0x17D1210, 0x182344E },
      0x135B0, 0x139AC, 0x13A74, 0x134E0, 31, true },
    // Staging4 27634278. The main loop keeps the site in r15 again; the site's fields moved -0x1D40 and more.
    { "778e4f870e24", 33650456,
      0xCBC6F0, { 0xEF9182, 0xEFBE10 },
      0x40A5B0,
      0x961BF8, 0x92BBF0, 0x95B0BB, 0xCC6E10, "488b8c24b00000004c89fa", 0,
      0x957B10, "3a9c240e030000", 7,
      0x91DAD6, 0x122FF70, 0x95AA07, 0x92B620, 0x122FDCB, 0x122FE5D,
      0x12864CE, 0x12863F6, 0x1867F70,
      { 0x2204A28, 0x1CC3258, 0x1CC3250, 0x2204AA0, 0x17F3250, 0x184548E },
      0x11870, 0x11A84, 0x11B34, 0x117A0, 31, true },
    // Staging5 27678834. Mapped from c0b48cb517ec and checked against 778e4f870e24; the main loop keeps the site in r15.
    { "b9b1e6c63227", 33545496,
      0xCC4E30, { 0xEEE702, 0xEF143B },
      0x414530,
      0x9651F1, 0x943FA0, 0x95E59B, 0xCCF3B0, "488b8c24b00000004c89fa", 0,
      0x95AFF0, "3a9c24a3020000", 7,
      0x935476, 0x122C7B0, 0x95DEE7, 0x943A40, 0x122C60B, 0x122C69D,
      0x1283D44, 0x1283C6C, 0x1865030,
      { 0x21EAA68, 0x1CAB298, 0x1CAB290, 0x21EAAE0, 0x17F0310, 0x184254E },
      0x117F0, 0x11A04, 0x11AB4, 0x11720, 31, true },
    // Staging5 27700264 keeps the site in rdi and compares the mouse capture flag in al.
    { "d92831bb5c11", 31951640,
      0xC54450, { 0xE514A4, 0xE54317 },
      0x430A30,
      0x92498D, 0x9075A0, 0x924A18, 0xC60EA0, "4889fa488d8c2490320000", 1,
      0x92006F, "3a842460040000", 7,
      0x8F80F4, 0x115BDF0, 0x922F74, 0x907090, 0x115BC4B, 0x115BCDD,
      0x11B4094, 0x11B3FBC, 0x178D7B0,
      { 0x2065CC8, 0x1B56C98, 0x1B56C90, 0x2065D40, 0x1718A90, 0x176ACCE },
      0x11820, 0x11A4C, 0x11B14, 0x11750, 31, true, true, 0x4C7902, 0x48BC2D },
};


extern "C" uint64_t g_kitLightSprings;
extern "C" void KitHudThunkR15();
extern "C" void KitHudLateThunkR15();
extern "C" void KitHudThunkRdi();
extern "C" void KitHudLateThunkRdi();
extern "C" void KitHudThunkR12();
extern "C" void KitHudLateThunkR12();
extern "C" void KitHudThunkR14();
extern "C" void KitHudLateThunkR14();
extern "C" void KitMouseThunkBl();
extern "C" void KitMouseThunkAl();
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
    if (ml::Wants(ML_TICK) || cfg::Features().luau) {
        if (Call5Is(L.springCalls[0], L.springs) && Call5Is(L.springCalls[1], L.springs)) {
            g_kitLightSprings = (uint64_t)(g_ib + L.springs);
            absJmp(stubs + 0x20, (void*)&KitLightSprings);
            for (auto at : L.springCalls) w.Call(at, stubs + 0x20);
            ml::SetAvailable(ML_TICK, true);
            got += " tick";
        } else Log("kit: the game's springs are not what was expected: no tick");
    }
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
    // Raise the 16 MiB DIGM mesh cap to 64 MiB (reader allocates min(file_size, cap + 1)).
    if (L.meshReadLimit && L.meshCheckLimit &&
        BytesAre(L.meshReadLimit, "41b800000001") && BytesAre(L.meshCheckLimit, "4881fa00000001")) {
        const uint32_t cap = 64u << 20;
        w.Put(L.meshReadLimit + 2, &cap, 4);
        w.Put(L.meshCheckLimit + 3, &cap, 4);
        got += " mesh_64m";
    }
    // frame: the HUD call (debug overlay on) and the call after it (always); the mouse for code mods' windows
    const auto& opt = cfg::Features();
    // A tick-only plugin may submit cards and toasts, even without F10.
    const bool needsUI = ml::Wants(ML_TICK) || opt.spawner || opt.developer || opt.luau || ml::Wants(ML_FRAME) ||
                         ml::Wants(ML_CAMERA) || ml::Wants(ML_CAB_SCREEN);
    if (!needsUI) return w.n > 0;
    bool imgui = kit::spawner::InitLight(g_ib, L.imgui, Log);
    if (imgui && (opt.spawner || opt.luau || opt.developer)) {
        bool delivery = kit::bring::InitLight(g_ib, L.id, Log);
        kit::spawner::LightSheet(opt.spawner && delivery);
    }
    if (imgui && Call5Is(L.hudSite, L.hudFn) && Call5Is(L.lateSite, L.lateFn) && BytesAre(L.lateSite - uint32_t(strlen(L.lateBefore) / 2), L.lateBefore) &&
        BytesAre(L.mouseSite, L.mouseBytes)) {
        g_kitHudNext = (uint64_t)(g_ib + L.hudFn);
        absJmp(stubs + 0x40, L.siteReg == 3 ? (void*)&KitHudThunkR14 : L.siteReg == 2 ? (void*)&KitHudThunkR12 : L.siteReg == 1 ? (void*)&KitHudThunkRdi : (void*)&KitHudThunkR15);
        w.Call(L.hudSite, stubs + 0x40);
        g_kitLateNext = (uint64_t)(g_ib + L.lateFn);
        absJmp(stubs + 0x60, L.siteReg == 3 ? (void*)&KitHudLateThunkR14 : L.siteReg == 2 ? (void*)&KitHudLateThunkR12 : L.siteReg == 1 ? (void*)&KitHudLateThunkRdi : (void*)&KitHudLateThunkR15);
        w.Call(L.lateSite, stubs + 0x60);
        // the mouse: the replaced compare runs again on the stub page, then back
        uint8_t* back = stubs + 0x80;
        memcpy(back, g_ib + L.mouseSite, L.mouseLen);
        absJmp(back + L.mouseLen, g_ib + L.mouseSite + L.mouseLen);
        g_kitMouseNext = (uint64_t)back;
        absJmp(stubs + 0xA0, L.mouseAl ? (void*)&KitMouseThunkAl : (void*)&KitMouseThunkBl);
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
                ml::LoaderHooked(g_ib + L.cabCall, g_ib + L.cabDraw, stubs + 0xC0);   // code mods may hook these two as well
                ml::LoaderHooked(g_ib + L.camCall, g_ib + L.camFn, stubs + 0xE0);
                ml::SetAvailable(ML_CAB_SCREEN, true);
                ml::SetAvailable(ML_CAMERA, true);
                got += " cab_screen camera";
            } else Log("kit: the game's cab screen code is not what was expected: no cab_screen / camera events");
        }
    } else Log("kit: the game's HUD calls are not what was expected: no frame (code mods' windows, the loader's slips)");
    Log("kit: game %s has its own mods: light hooks in (%s), %d code changes; machines come from the game's mods folder",
        L.id, got.empty() ? "none" : got.c_str() + 1, w.n);
    return w.n > 0;
}


// The main menu's line and the start slip: the one change made when nothing else is on, so a player sees that the
// loader runs and whether F10 is on.
static void PatchMenuNote(const LightBuild& L) {
    g_ib = (uint8_t*)GetModuleHandleW(nullptr);
    if (!Call5Is(L.footCall, L.addText) || !BytesAre(L.footLea, "488d0d") || !kit::spawner::InitLight(g_ib, L.imgui, Log)) {
        Log("kit: the main menu is not what was expected: no loader line on it");
        return;
    }
    uint8_t* page = nullptr;
    for (uintptr_t a = ((uintptr_t)g_ib + 0x4000000) & ~(uintptr_t)0xFFFF; a < (uintptr_t)g_ib + 0x60000000; a += 0x10000)
        if ((page = (uint8_t*)VirtualAlloc((void*)a, 0x1000, MEM_RESERVE | MEM_COMMIT, PAGE_EXECUTE_READWRITE))) break;
    if (!page || !Near(page, g_ib) || !Near(page + 0x1000, g_ib + 0x1000)) { Log("kit: no memory near the game: no loader line"); return; }
    kit::notice::SetBuild(L.imgui.gimgui, L.addText);
    if (!kit::notice::Init(g_ib, Log)) return;
    memset(page, 0xCC, 0x1000);
    page[0] = 0xFF; page[1] = 0x25; memset(page + 2, 0, 4);
    const uint64_t to = (uint64_t)(void*)&KitFooterText;
    memcpy(page + 6, &to, 8);
    Writer w;
    w.Call(L.footCall, page);
}

void MenuNote(LogFn log) {
    Log = log;
    wchar_t exe[MAX_PATH]; GetModuleFileNameW(nullptr, exe, MAX_PATH);
    std::error_code ec;
    const uint64_t size = fs::file_size(exe, ec);
    for (auto& L : kLight)
        if (size == L.size && mods::GameId() == L.id) { PatchMenuNote(L); return; }
}

bool PatchGame(LogFn log, const std::vector<std::string>& plugins) {
    Log = log;
    wchar_t exe[MAX_PATH]; GetModuleFileNameW(nullptr, exe, MAX_PATH);
    std::error_code ec;
    uint64_t size = fs::file_size(exe, ec);
    const std::string& id = mods::GameId();
    for (auto& L : kLight)
        if (size == L.size && id == L.id) {
            ml::SetPosSlot(L.posSlot ? L.posSlot : 22);
            ml::SetSite(true, L.siteMachines, L.siteSeat, L.sitePlayer, L.siteWalkers, L.counted);
            if (!kit::bring::InitPosition((uint8_t*)GetModuleHandleW(nullptr), L.id))
                Log("SDK: on-foot player position unavailable");
            ml::StartServices();
            const auto& opt = cfg::Features();
            if ((opt.spawner || opt.developer || opt.luau || !EventMods().empty()) && PatchLight(L))
                ml::EngineOn();
            PatchMenuNote(L);
            return true;
        }
    Log("Unsupported build %s (%llu bytes). Runtime events, extended Luau and spawner disabled.",
        id.empty() ? "unknown" : id.c_str(), (unsigned long long)size);
    BranchNotice(size, plugins);
    return false;
}

}  // namespace kit

// Legacy export retained for compiled plugins. Machine names are now game-owned.
extern "C" int ModLoaderMachineDisplay(const char* record, char* out, unsigned n) {
    (void)record; (void)out; (void)n;                     // loader 3: no catalog machines; the asker names it its own way
    return 0;
}
