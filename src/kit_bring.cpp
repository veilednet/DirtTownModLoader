// Vehicle placement shared by the optional spawner and extended Luau.
#include "mod_config.h"
#include "site_field.h"
#include "kit_bring.h"
#include "ml_api.h"
#include "net.h"
#include <windows.h>
#include <algorithm>
#include <cmath>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <vector>


namespace kbr {                     // (named: the offline test builds all the files as one)
using std::uintptr_t;
void NoLog(const char*, ...) {}
kit::bring::LogFn Log = NoLog;
uint8_t* g_flag = nullptr;          // read by the two stubs in 0xCB98E0
uint8_t g_noFlag = 0;               // a build without the kit's place-picker stubs (g_flag points here then)
bool g_ok = false;
bool g_lightBuild = false;      // d688fe6ae923 and later: the station's own order and catalog

using FootFn = bool (*)(uintptr_t site, uint64_t n, uint64_t zero, void* out);
using RingFn = bool (*)(uintptr_t site, void* foot, float x, float z, float yaw, float off, float r0, float rmax, float* ox, float* oz, int check);
using PutFn = bool (*)(uintptr_t site, uint64_t n, uint64_t player, const float* xzYaw, int record);
using SpawnFn = void* (*)(void* result, uintptr_t site, void* request);
using CentreFn = double* (*)(double* out, uintptr_t m);
using RotFn = float* (*)(float* out, uintptr_t m);
using FreeFn = void (*)(void* p, uint64_t size);
FootFn Foot; RingFn Ring; PutFn Put; SpawnFn Spawn; CentreFn Centre; RotFn Rot; FreeFn Free;

// the forward station nearest a place, and a free spot beside it (see RestationBody)
using StationFn = uintptr_t (*)(uintptr_t site, const double* pos, uintptr_t exclude);
using BesideFn = bool (*)(uintptr_t site, uintptr_t station, void* foot, float* x, float* z, float* yaw, int checkSpot);
StationFn Station = nullptr; BesideFn Beside = nullptr;
constexpr float kPi = 3.14159265f;

template <class T> T At(uintptr_t a) { return *(const T*)a; }
struct GStr { const char* p; uint64_t n; };

// ---- where a game build keeps what this uses: the site's fields, the machine's heading, the routines (with the bytes
// each must start with). The comments in this file give the 9b728dc85f75 numbers; d688fe6ae923 (the game's own mods)
// was mapped with port_tools fnpair/offpair and checked by hand.
struct Build {
    const char* id;
    uint32_t mach, seat, player, walkers, tick, order, avatars, control, reach, owned, state, owner, heading;
    uint32_t foot, ring, put, spawn, centre, rot, free, station, beside, pickA, pickB, footmode, placeat, ground;
    uint32_t findmine, sendcheck, sendback, own, setfind, unlink, strdtor, room, ownSetAt, ownCountAt;
    uint32_t isMach, mineOk, notOther, rowof;             // the "why" test verb (0: not on this build)
    uint32_t gameOrder, catalog, catStockAt;              // the station's order and its catalog (0: the kit's F6 menu)
    const char *hFoot, *hRing, *hPut, *hSpawn, *hCentre, *hRot, *hFree, *hStation, *hBeside, *hFootMode, *hPlaceAt, *hGround;
    const char *hFindMine, *hSendCheck, *hSendBack, *hOwn, *hSetFind, *hUnlink, *hStrDtor, *hRoom, *hOwnSet, *hOwnCount;
    const char *hOrder, *hCatalog, *hCatStock;
    bool counted = false;                                 // the site's lists: pointer and count (else pointer and end)
};
const Build kD688 = { "d688fe6ae923",
    0x15290, 0x1567C, 0x15734, 0x151C0, 0x16EBC, 0x11770, 0x12498, 0x15680, 0x1373C, 0x11788, 0x159D0, 0x159E8, 0xEF0,
    0xC0C880, 0xC0E0D0, 0xC1E930, 0xF72420, 0x19D4260, 0x19D4380, 0x1B16DE0, 0xC0E340, 0xC0E860, 0xC1CC02, 0xC1CC37,
    0xBD9200, 0xE2F130, 0xBDC6B0,
    0xC158B0, 0xF64520, 0xF838F0, 0xC11CB0, 0x11F0C40, 0x1B08AF0, 0x1ACEA50, 0, 0, 0,
    0, 0xC138C0, 0xC09220, 0xC108F0,
    0xC73B10, 0x448060, 0x44815C,
    "4157415641554154555756534881ec38", "4154555756534881ecb0000000", "555756534881ece8000000",
    "4157415641554154555756534881ec28", "56534883ec58", "4883ec78", "e9dbffffff", "4154555756534883ec10",
    "5756534881ecb0000000", "4883ec384989ca83b98056010002", "4157415641554154555756534881ec68", "c5d857e4448b81982b0000",
    "4157415641554154555756534883ec68", "534883ec30488b8198520100", "555756534883ec484889d7",
    "4157415641554154555756534881ec48010000", "41554154555756534883ec28488b7110", "534c8b51104c8b49184989cb",
    "488b014883c1104839c8", nullptr, nullptr, nullptr,
    "555756534883ec684889cb4889d680b970170100", "4157415641554154555756534883ec580fb605", "41b8" };
// game 0.2.0 (6567e33bb70c, staging 2026-12-08): the site's fields moved +0x60..+0x640 from d688, the send-back
// was rewritten (same arguments and answers)
const Build k6567 = { "6567e33bb70c",
    0x158A0, 0x15C8C, 0x15D54, 0x157D0, 0x174FC, 0x117D0, 0x12888, 0x15C90, 0x13A30, 0x117E8, 0x15FF0, 0x16008, 0xEF0,
    0xC29140, 0xC2A990, 0xC3C690, 0xF92DF0, 0x1A00AE0, 0x1A00C00, 0x1B444E0, 0xC2AC00, 0xC2B120, 0xC39972, 0xC399A7,
    0xBF4E80, 0xE85FB0, 0xBF87D0,
    0xC32170, 0xF8E400, 0xFA4330, 0xC2E570, 0x12150B0, 0x1B363B0, 0x1AFC710, 0, 0, 0,
    0, 0xC30180, 0xC25B00, 0xC2D1B0,
    0xC91300, 0x459CE0, 0x459DDC,
    "4157415641554154555756534881ec38", "4154555756534881ecb0000000", "555756534881ece8000000",
    "4157415641554154555756534881ec28", "56534883ec58", "4883ec78", "e9dbffffff", "4154555756534883ec10",
    "5756534881ecb0000000", "4883ec384989ca83b9905c010002", "4157415641554154555756534881ec78020000", "c5d857e4448b81582c0000",
    "4157415641554154555756534881ec88000000", "534883ec30488b81a8580100", "5756534883ec40c5f8117424304889d7",
    "4157415641554154555756534881ec48010000", "41554154555756534883ec28488b7110", "534c8b51104c8b49184989cb",
    "488b014883c1104839c8", nullptr, nullptr, nullptr,
    "555756534883ec684889cb4889d680b9d0170100", "4157415641554154555756534883ec580fb605", "41b8" };
// game 0.2.0 (48a77946f76f, staging 2026-12-09): the site's fields moved -0x150..-0x220 from 6567, machine fields
// +0x200 (heading 0xEF0 -> 0x10F0); mapped with port_tools (fnpair/offpair), checked by chk_6567.py
const Build k48a7 = { "48a77946f76f",
    0x15750, 0x15B3C, 0x15BF4, 0x15680, 0x17384, 0x115B0, 0x12630, 0x15B40, 0x138E0, 0x115C8, 0x15E90, 0x15EA8, 0x10F0,
    0xC4BD40, 0xC4D590, 0xC5E170, 0xFB1180, 0x1A0EEC0, 0x1A0EFE0, 0x1B55120, 0xC4D800, 0xC4DD20, 0xC5C432, 0xC5C467,
    0xC17D40, 0xEA3810, 0xC1B690,
    0xC54D70, 0xFAC3A0, 0xFC1F70, 0xC51170, 0x122A170, 0x1B46EF0, 0x1B0CC70, 0, 0, 0,
    0, 0xC52D80, 0xC489A0, 0xC4FDB0,
    0xCB2DC0, 0x48BB10, 0x48BC0C,
    "4157415641554154555756534881ec38", "4154555756534881ecb0000000", "555756534881ece8000000",
    "4157415641554154555756534881ec28", "56534883ec58", "4883ec78", "e9dbffffff", "4154555756534883ec10",
    "5756534881ecb0000000", "4883ec384989ca83b9405b010002", "4157415641554154555756534881ec68020000", "c5d857e4448b81382c0000",
    "4157415641554154555756534883ec68c5f811", "534883ec30488b8158570100", "5756534883ec40c5f8117424304889d7",
    "4157415641554154555756534881ec48010000", "41554154555756534883ec28488b7110", "534c8b51104c8b49184989cb",
    "488b014883c1104839c8", nullptr, nullptr, nullptr,
    "555756534883ec684889cb4889d680b9b0150100", "4157415641554154555756534883ec580fb605", "41b8" };
// game 0.2.0 (5c25db8fe242, staging 2026-12-10): site fields +0x20 from 48a7, machine fields the same; mapped with
// port_tools (fnpair/offpair/port_5c25.py), checked by chk_6567.py
const Build k5c25 = { "5c25db8fe242",
    0x15770, 0x15B5C, 0x15C14, 0x156A0, 0x173A4, 0x115D0, 0x12650, 0x15B60, 0x13900, 0x115E8, 0x15EB0, 0x15EC8, 0x10F0,
    0xC86040, 0xC87890, 0xC99690, 0xFEB980, 0x1A4E500, 0x1A4E620, 0x1B95CE0, 0xC87B00, 0xC88020, 0xC96972, 0xC969A7,
    0xC51E00, 0xEDE190, 0xC55750,
    0xC8F0B0, 0xFE6BA0, 0xFFC6F0, 0xC8B470, 0x126C530, 0x1B86D70, 0x1B4CA70, 0, 0, 0,
    0, 0xC8D080, 0xC82B60, 0xC8A0B0,
    0xCED7D0, 0x4C2D50, 0x4C2E4C,
    "4157415641554154555756534881ec38", "4154555756534881ecb0000000", "555756534881ece8000000",
    "4157415641554154555756534881ec28", "56534883ec58", "4883ec78", "e9dbffffff", "4154555756534883ec10",
    "5756534881ecb0000000", "4883ec384989ca83b9605b010002", "4157415641554154555756534881ec68020000", "c5d857e4448b81582c0000",
    "4157415641554154555756534881ec88000000", "534883ec30488b8178570100", "5756534883ec40c5f8117424304889d7",
    "4157415641554154555756534881ec48010000", "41554154555756534883ec28488b7110", "534c8b51104c8b49184989cb",
    "488b014883c1104839c8", nullptr, nullptr, nullptr,
    "555756534883ec684889cb4889d680b9d0150100", "4157415641554154555756534883ec580fb605", "41b8" };
const Build k4b79 = { "4b79ec0bbdee",
    0x15790, 0x15B7C, 0x15C34, 0x156C0, 0x173C4, 0x115F0, 0x12670, 0x15B80, 0x13920, 0x11608, 0x15ED0, 0x15EE8, 0x1110,
    0xC91900, 0xC93150, 0xCA4F50, 0xFF8D00, 0x1A5F040, 0x1A5F160, 0x1BA5AE0, 0xC933C0, 0xC938E0, 0xCA2232, 0xCA2267,
    0xC5E0A0, 0xEEB450, 0xC619F0,
    0xC9A970, 0xFF3F20, 0x1009A70, 0xC96D30, 0x127AE30, 0x1B98730, 0x1B5E430, 0, 0, 0,
    0, 0xC98940, 0xC8E440, 0xC95970,
    0xCF90D0, 0x4D1850, 0x4D194C,
    "4157415641554154555756534881ec38", "4154555756534881ecb0000000", "555756534881ece8000000",
    "4157415641554154555756534881ec28", "56534883ec58", "4883ec78", "e9dbffffff", "4154555756534883ec10",
    "5756534881ecb0000000", "4883ec384989ca83b9805b010002", "4157415641554154555756534881ec68020000", "c5d857e4448b81582c0000",
    "4157415641554154555756534881ec88000000", "534883ec30488b8198570100", "5756534883ec40c5f8117424304889d7",
    "4157415641554154555756534881ec48010000", "41554154555756534883ec28488b7110", "534c8b51104c8b49184989cb",
    "488b014883c1104839c8", nullptr, nullptr, nullptr,
    "555756534883ec684889cb4889d680b9f0150100", "4157415641554154555756534883ec580fb605", "41b8" };
// Staging2 0.2.0, Steam build 27345207.
const Build k3c34 = { "3c3449b46d64",
    0x15110, 0x154EC, 0x155B4, 0x15040, 0x16D44, 0x10F70, 0x11FF0, 0x154F0, 0x132A0, 0x10F88, 0x15850, 0x15868, 0x1110,
    0xCED6C0, 0xCEEF10, 0xD00050, 0x1055A40, 0x1AC7640, 0x1AC7760, 0x1C0DBE0, 0xCEF180, 0xCEF6A0, 0xCFD332, 0xCFD367,
    0xCB9FA0, 0xF473B0, 0xCBD8F0,
    0xCF6770, 0x1050C60, 0x1066A70, 0xCF2B30, 0x12E1D30, 0x1C00330, 0x1BC6FB0, 0, 0, 0,
    0, 0xCF4740, 0xCEA580, 0xCF1770,
    0xD54FD0, 0x50BD60, 0x50BEE1,
    "4157415641554154555756534881ec38", "4154555756534881ecb0000000", "555756534881ece8000000",
    "4157415641554154555756534881ec28", "56534883ec58", "4883ec78", "e9dbffffff", "4154555756534883ec10",
    "5756534881ecb0000000", "4883ec384989ca83b9f054010002", "4157415641554154555756534881ec68020000", "c5d857e4448b81582c0000",
    "4157415641554154555756534881ec88000000", "534883ec30488b8118510100", "5756534883ec40c5f8117424304889d7",
    "4157415641554154555756534881ec48010000", "41554154555756534883ec28488b7110", "534c8b51104c8b49184989cb",
    "488b014883c1104839c8", nullptr, nullptr, nullptr,
    "555756534883ec684889cb4889d680b9700f0100", "4157415641554154555756534881ec58010000", "41b8" };
// Public 0.2.0, Steam build 27366926.
const Build k25c7 = { "25c710534b58",
    0x15110, 0x154EC, 0x155B4, 0x15040, 0x16D44, 0x10F70, 0x11FF0, 0x154F0, 0x132A0, 0x10F88, 0x15850, 0x15868, 0x1110,
    0xCED700, 0xCEEF50, 0xD00090, 0x1055A80, 0x1AC8200, 0x1AC8320, 0x1C0E7A0, 0xCEF1C0, 0xCEF6E0, 0xCFD372, 0xCFD3A7,
    0xCB9FE0, 0xF473F0, 0xCBD930,
    0xCF67B0, 0x1050CA0, 0x1066AB0, 0xCF2B70, 0x12E28B0, 0x1C00EF0, 0x1BC7B70, 0, 0, 0,
    0, 0xCF4780, 0xCEA5C0, 0xCF17B0,
    0xD55010, 0x50BD60, 0x50BEE1,
    "4157415641554154555756534881ec38", "4154555756534881ecb0000000", "555756534881ece8000000",
    "4157415641554154555756534881ec28", "56534883ec58", "4883ec78", "e9dbffffff", "4154555756534883ec10",
    "5756534881ecb0000000", "4883ec384989ca83b9f054010002", "4157415641554154555756534881ec68020000", "c5d857e4448b81582c0000",
    "4157415641554154555756534881ec88000000", "534883ec30488b8118510100", "5756534883ec40c5f8117424304889d7",
    "4157415641554154555756534881ec48010000", "41554154555756534883ec28488b7110", "534c8b51104c8b49184989cb",
    "488b014883c1104839c8", nullptr, nullptr, nullptr,
    "555756534883ec684889cb4889d680b9700f0100", "4157415641554154555756534881ec58010000", "41b8" };
// Staging3 27397682. Send back via the row-name wrapper.
const Build k2d4d = { "2d4db417ddf2",
    0x15240, 0x1563C, 0x156F4, 0x15170, 0x16F84, 0x11038, 0x12120, 0x15640, 0x133D0, 0x11050, 0x15990, 0x159A8, 0x1130,
    0xD57E20, 0xD59670, 0xD68F70, 0x10DBC60, 0x1B76D40, 0x1B76E60, 0x1CC2AA0, 0xD598E0, 0xD59E00, 0xD67265, 0xD6729A,
    0xD23700, 0xFBF660, 0xD27050,
    0xD626E0, 0x10C7B60, 0x10ED7E0, 0xD5E710, 0x13709A0, 0x1CB36F0, 0x1C7A830, 0, 0, 0,
    0, 0xD60DE0, 0xD53C40, 0xD5BFF0,
    0xD7D1E0, 0x543AB0, 0x543C2D,
    "4157415641554154555756534881ec38", "4154555756534881ecb0000000c5f811", "555756534881ece8000000488d9c24cf",
    "4157415641554154555756534881ec28", "56534883ec58c5f811742440488b0248", "4883ec78c5f811742450c5f8117c2460", "e9dbffffff9090909090909090909090", "4154555756534883ec10c5f811342448",
    "5756534881ecb0000000c5f811b42480", "4883ec384989ca83b940560100027410", "4157415641554154555756534881ec68", "c5e057db448b81802c0000c5fa10a17c",
    "4157415641554154555756534883ec68", "534883ec30488b814852010089d3488b", "534883ec304c89c34989d08b91f45601",
    "4157415641554154555756534881ec48", "41554154555756534883ec28488b7110", "534c8b51104c8b49184989cb4989d04d",
    "488b014883c1104839c8740c4889c1e9", nullptr, nullptr, nullptr,
    "4157415641554154555756534881ecb8", "4157415641554154555756534881ec58", "41b8" };
// Staging3 27427751. Mapped from 2d4db417ddf2: the site's fields moved +0x120..+0x1B0, same routines.
const Build kA6b0 = { "a6b08be93651",
    0x153F0, 0x157EC, 0x158B4, 0x15320, 0x17144, 0x11158, 0x12290, 0x157F0, 0x13580, 0x11170, 0x15B50, 0x15B68, 0x1130,
    0xD676A0, 0xD68EF0, 0xD785F0, 0x10F0660, 0x1B99D80, 0x1B99EA0, 0x1CE59A0, 0xD69160, 0xD696A0, 0xD768F5, 0xD7692A,
    0xD332C0, 0xFD33E0, 0xD36C10,
    0xD71D60, 0x10DC580, 0x1102420, 0xD6DF90, 0x138A480, 0x1CD65B0, 0x1C9D6F0, 0, 0, 0,
    0, 0xD70460, 0xD63980, 0xD6B870,
    0xD8CA20, 0x5509F0, 0x550B72,
    "4157415641554154555756534881ec38", "4154555756534881ecb0000000c5f811", "555756534881ece8000000488d9c24cf",
    "4157415641554154555756534881ec28", "56534883ec58c5f811742440488b0248", "4883ec78c5f811742450c5f8117c2460", "e9dbffffff9090909090909090909090", "4154555756534883ec10c5f811342448",
    "5756534881ecb0000000c5f811b42480", "4883ec384989ca83b9f0570100027410", "4157415641554154555756534881ec68", "c5e057db448b81802c0000c5fa10a17c",
    "4157415641554154555756534883ec68", "534883ec30488b81f853010089d3488b", "534883ec304c89c34989d08b91b45801",
    "4157415641554154555756534881ec48", "41554154555756534883ec28488b7110", "534c8b51104c8b49184989cb4989d04d",
    "488b014883c1104839c8740c4889c1e9", nullptr, nullptr, nullptr,
    "4157415641554154555756534881ecb8", "4157415641554154555756534881ec58", "41b8" };
// Staging3 27489676. Mapped from a6b08be93651: the site's fields moved +0x40..+0xB0, a machine's +0x40, same routines.
const Build kB6b1 = { "6b14b4017d86",
    0x154A0, 0x1589C, 0x15954, 0x153D0, 0x171E4, 0x11198, 0x122F0, 0x158A0, 0x13620, 0x111B0, 0x15BF0, 0x15C08, 0x1170,
    0xD730A0, 0xD748F0, 0xD841F0, 0x1102C60, 0x1BB09C0, 0x1BB0AE0, 0x1CFCDE0, 0xD74B60, 0xD750A0, 0xD824F5, 0xD8252A,
    0xD3EF40, 0xFE4920, 0xD42890,
    0xD7C620, 0x10EE500, 0x1114AA0, 0xD79990, 0x13A00C0, 0x1CED6B0, 0x1CB47F0, 0, 0, 0,
    0, 0xD7C060, 0xD6E180, 0xD77270,
    0xD9CEE0, 0x55AE70, 0x55AFF2,
    "4157415641554154555756534881ec38", "4154555756534881ecb0000000c5f811", "555756534881ece8000000488d9c24cf",
    "4157415641554154555756534881ec28", "56534883ec58c5f811742440488b0248", "4883ec78c5f811742450c5f8117c2460", "e9dbffffff9090909090909090909090", "4154555756534883ec10c5f811342448",
    "5756534881ecb0000000c5f811b42480", "4883ec384989ca83b9a0580100027410", "4157415641554154555756534881ec68", "c5e057db448b81a82c0000c5fa10a19c",
    "4157415641554154555756534883ec68", "534883ec30488b81a854010089d3488b", "534883ec304c89c34989d08b91545901",
    "4157415641554154555756534881ec48", "41554154555756534883ec28488b7110", "534c8b51104c8b49184989cb4989d04d",
    "488b014883c1104839c8740c4889c1e9", nullptr, nullptr, nullptr,
    "4157415641554154555756534881ecb8", "4157415641554154555756534881ec58", "41b8" };
// Public and staging3 27535554: the site's fields +0x2C0, its lists a pointer and a count, several of a kind allowed.
const Build k8bc7 = { "8bc760ee0dcf",
    0x15760, 0x15B5C, 0x15C14, 0x15690, 0x174BC, 0x11458, 0x125B0, 0x15B60, 0x138E0, 0x11470, 0x15EB0, 0x15EC8, 0x1190,
    0xD4E440, 0xD4FBF0, 0xD5E420, 0x10AF850, 0x1BE01D0, 0x1BE02F0, 0x1CFA990, 0xD4FE60, 0xD503B0, 0xD5C8FF, 0xD5C934,
    0xD14640, 0xFA56B0, 0xD19D00,
    0xD57500, 0x109D710, 0x10BF8E0, 0xD54D70, 0xD01150, 0x1CECF50, 0x1CB3910, 0, 0, 0,
    0, 0xD56C80, 0xD4A650, 0xD521B0,
    0xD7A820, 0x5837E0, 0x583975,
    "4157415641554154555756534881ec58", "4154555756534881ecb0000000c5f811", "555756534881ece8000000488d9c24cf",
    "4157415641554154555756534881ec38", "56534883ec58c5f811742440488b0248", "4883ec78c5f811742450c5f8117c2460", "e9dbffffff9090909090909090909090", "4155415455575653488b81781c01004c",
    "5756534881ecb0000000c5f811b42480", "4883ec384989ca83b9605b0100027410", "4157415641554154555756534881ec68", "c5e057db448b81202c0000c5fa10a124",
    "4157415641554154555756534883ec68", "534883ec3089d34589c14c3b89685701", "534883ec304c89c34989d08b91145c01",
    "4157415641554154555756534881ec38", "41554154555756534883ec28488b7110", "534c8b51104c8b49184989cb4989d04d",
    "488b014883c1104839c8740c4889c1e9", nullptr, nullptr, nullptr,
    "4157415641554154555756534881ecb8", "4157415641554154555756534881ec68", "41b840040000", true };
// Staging4 27601761. Counted site lists, with the pending order flag at +0xFB98.
const Build kC0b4 = { "c0b48cb517ec",
    0x135B0, 0x139AC, 0x13A74, 0x134E0, 0x14E44, 0xFB98, 0x10D10, 0x139B0, 0x11740, 0xFBB0, 0x13D10, 0x13D28, 0x1190,
    0xCE3250, 0xCE49F0, 0xCFA780, 0x1036410, 0x1B53830, 0x1B53DD0, 0x1C73DB0, 0xCE4C60, 0xCE51B0, 0xCF8C32, 0xCF8C67,
    0xCA5580, 0xF283B0, 0xCAAEF0,
    0xCEFCC0, 0x1024E70, 0x1046940, 0xCEBFF0, 0xC91D60, 0x1C63590, 0x1C2AE50, 0, 0, 0,
    0, 0xCEF920, 0xCDED90, 0xCE7010,
    0xD0E770, 0x58B7B0, 0x58B945,
    "4157415641554154555756534881ec68", "4154555756534881ecb0000000c5f811", "555756534881ece8000000488d9c24cf",
    "4157415641554154555756534881ec38", "56534881ece8000000c5f811742440c5", "4881eca8000000c5f8113424c5f8117c", "e9dbffffff9090909090909090909090", "4155415455575653488b81f80301004c",
    "5756534881ecb0000000c5f811b42480", "4883ec384989ca83b9b0390100027410", "4157415641554154555756534881ec88", "c5d857e4448b8140240000c5fa109944",
    "4157415641554154555756534883ec78", "534883ec3089d34589c14c3b89b83501", "534883ec304c89c34989d08b91743a01",
    "4157415641554154555756534881ec58", "41554154555756534883ec28488b7110", "534c8b51104c8b49184989cb4989d04d",
    "488b014883c1104839c8740c4889c1e9", nullptr, nullptr, nullptr,
    "4157415641554154555756534881ecc8", "4157415641554154555756534881ec68", "41b840040000", true };
// Staging4 27634278. The station's order and the account (with the owned rows) are objects of their own now.
const Build k778e = { "778e4f870e24",
    0x11870, 0x11A84, 0x11B34, 0x117A0, 0x12C04, site_field::Via(0xE050, 0x50), 0xEFD0, 0x11A88, 0xFA04, site_field::Via(0xE058, 0),
    0x11DD0, 0x11DE8, 0x1190,
    0xCCBA70, 0xCCD210, 0xCD8020, 0x103BBB0, 0x1B770F0, 0x1B77690, 0x1C97470, 0xCCD480, 0xCCD9D0, 0xCD64D2, 0xCD6507,
    0xCA1DD0, 0xEF3DF0, 0xCA5D30,
    0xCD1E00, 0xDD6A80, 0xDDAEC0, 0xD603B0, 0xF937D0, 0x1C86F10, 0x1C4E810, 0, 0, 0,
    0, 0xCD1AB0, 0xCC9230, 0xCCE5F0,
    0xF92AF0, 0x591CF0, 0x591E85,
    "4157415641554154555756534881ec68", "4154555756534881ecb0000000c5f811", "555756534881ece8000000488d9c24cf",
    "4157415641554154555756534881ec38", "56534881ece8000000c5f811742440c5", "4881eca8000000c5f8113424c5f8117c", "e9dbffffff9090909090909090909090", "4155415455575653488b81c0e600004c",
    "5756534881ecb0000000c5f811b42480", "4883ec384989ca83b9881a0100027410", "4157415641554154555756534881ec88", "c5d857e4448b81a8110000c5fa1099f4",
    "4157415641554154555756534883ec78", "4157415641554154555756534883ec58", "534883ec304c89c34989d08b91341b01",
    "4157415641554154555756534881ec28", "41554154555756534883ec28488b7110", "534c8b51104c8b49184989cb4989d04d",
    "488b014883c1104839c8740c4889c1e9", nullptr, nullptr, nullptr,
    "4157415641554154555756534881ec88", "4157415641554154555756534881ec68", "41b840040000", true };
// Staging5 27678834. Mapped from c0b48cb517ec and checked against 778e4f870e24. The order and the account are objects of
// their own as on 778e4f870e24 (pointers at site+0xDFD0 and +0xDFD8, the 778e ones minus 0x80).
const Build kB9b1 = { "b9b1e6c63227",
    0x117F0, 0x11A04, 0x11AB4, 0x11720, 0x1299C, site_field::Via(0xDFD0, 0x50), 0xEF50, 0x11A08, 0xF984, site_field::Via(0xDFD8, 0x0), 0x11D50, 0x11D68, 0x1190,
    0xCD4010, 0xCD57B0, 0xCE05C0, 0x1038DF0, 0x1B60930, 0x1B60ED0, 0x1C80310, 0xCD5A20, 0xCD5F70, 0xCDEA72, 0xCDEAA7,
    0xCAA5B0, 0xEE83D0, 0xCAE540,
    0xCDA3A0, 0xDDC440, 0xDE0880, 0xD66130, 0xF90090, 0x1C700D0, 0x1C386F0, 0, 0, 0,
    0, 0xCDA050, 0xCD17D0, 0xCD6B90,
    0xF8F3B0, 0x59D8B0, 0x59DA45,
    "4157415641554154555756534881ec68", "4154555756534881ecb0000000c5f811", "555756534881ece8000000488d9c24cf",
    "4157415641554154555756534881ec28", "56534881ece8000000c5f811742440c5", "4881eca8000000c5f8113424c5f8117c", "e9dbffffff9090909090909090909090", "4155415455575653488b8140e600004c",
    "5756534881ecb0000000c5f811b42480", "4883ec384989ca83b9081a0100027410", "4157415641554154555756534881ec88", "c5d857e4448b81a8100000c5fa109904",
    "4157415641554154555756534883ec78", "4157415641554154555756534883ec58", "534883ec304c89c34989d08b91b41a01",
    "4157415641554154555756534881ec28", "41554154555756534883ec28488b7110", "534c8b51104c8b49184989cb4989d04d",
    "488b014883c1104839c8740c4889c1e9", nullptr, nullptr, nullptr,
    "4157415641554154555756534881ec88", "4157415641554154555756534881ec68", "41b840040000", true };
// Staging5 27700264. Order and account now live at site+0xE010 and +0xE018.
const Build kD928 = { "d92831bb5c11",
    0x11820, 0x11A4C, 0x11B14, 0x11750, 0x129E4, site_field::Via(0xE010, 0x50), 0xEF80, 0x11A50, 0xF9B4, site_field::Via(0xE018, 0x0), 0x11DB0, 0x11DC8, 0x1190,
    0xC65D40, 0xC674D0, 0xC73B60, 0xF84AA0, 0x1A317F0, 0x1A31D90, 0x1B24C80, 0xC676B0, 0xC67BE0, 0xC70B4F, 0xC70B8C,
    0xC33D50, 0xE4B690, 0xC39920,
    0xC6C5E0, 0xD61640, 0xD658A0, 0xCF1CB0, 0xEEB2A0, 0x1B1B4E0, 0x1AF13B0, 0, 0, 0,
    0, 0xC6BD90, 0xC633E0, 0xC68850,
    0xEEA330, 0x5B0B30, 0x5B0C16,
    "4157415641554154555756534881ec68", "4154555756534881ecb0000000c5f811", "555756534881ece8000000488d9c24cf",
    "4157415641554154555756534881ec48", "56534881ece8000000c5f811742440c5", "4881ecb8000000c5f811742410c5f811", "e9dbffffff9090909090909090909090", "4154555756534889542438488b8168e6",
    "5756534881ecd0000000c5f811b42490", "415741565756534883ec2083b9501a01", "4157415641554154555756534881ec88", "c5d857e4448b81f8100000c5fa109964",
    "4157415641554154555756534883ec78", "4157415641554154555756534883ec58", "534883ec304c89c34989d08b91141b01",
    "4157415641554154555756534881ec08", "41554154555756534883ec28488b7110", "534c8b51104c8b49184989cb4989d04d",
    "488b014883c1104839c8740c4889c1e9", nullptr, nullptr, nullptr,
    "4157415641554154555756534881ec88", "4157415641554154555756534881ec68", "41b840040000", true };
// both staging4 builds: a machine's row is the terminated text itself, the unlock takes a view (length first)
// and puts the row in the set itself
bool Staging4(const Build* b) { return b == &kC0b4 || b == &k778e || b == &kB9b1 || b == &kD928; }
const Build* const kLightBuilds[] = { &kD688, &k6567, &k48a7, &k5c25, &k4b79, &k3c34, &k25c7, &k2d4d, &kA6b0, &kB6b1, &k8bc7, &kC0b4, &k778e, &kB9b1, &kD928 };
// Since staging3: the online flag, the game's string allocator, the stock unlock's insert of
// an owned row (its call site and the routine).
struct Staging3 { const Build* b; uint32_t online, alloc, ownSite; const char* hOwnSite; uint32_t insert; };
const Staging3 kStaging3[] = {
    { &k2d4d, 0x15E98, 0x1CC2B00, 0xD5E81A, "498d8d50100100e8eacbfbff", 0xD1B410 },
    { &kA6b0, 0x16058, 0x1CE5A00, 0xD6E09A, "498d8d70110100e8aacefbff", 0xD2AF50 },
    { &kB6b1, 0x160F8, 0x1CFCE40, 0xD79A9A, "498d8db0110100e8aacffbff", 0xD36A50 },
    { &k8bc7, 0x163B8, 0x1CFA9F0, 0xD54E7A, "498d8d70140100e80a1bfbff", 0xD06990 },
    { &kC0b4, 0x14170, 0x1C73E10, 0, nullptr, 0 }, // unlock inlines insertion on staging4
    { &k778e, 0x121E0, 0x1C974D0, 0, nullptr, 0 },
    { &kB9b1, 0x12160, 0x1C80370, 0, nullptr, 0 },
    { &kD928, 0x121C0, 0x1B24CE0, 0, nullptr, 0 },
};
// Since 27535554 several of a kind may be out: at most 20 vehicles and trailers, each delivery paid. These are the
// routines behind the game's own delivery beside the player (0x10BAC40), used from a seat in the same order.
struct Several {
    const Build* b;
    uint32_t refuse; const char* hRefuse;                 // (site, player, row) -> why not, or null
    uint32_t count; const char* hCount;                   // (site) -> its vehicles and trailers
    uint32_t fee; const char* hFee;                       // (site, row) -> what the next delivery costs
    uint32_t charge; const char* hCharge;                 // (site, fee, row) takes it from the account
    uint32_t make; const char* hMake;                     // (site, row) -> the new machine's number, < 0 refused
    uint32_t give; const char* hGive;                     // (site, machine, player) makes it the player's
    uint32_t sendOne; const char* hSendOne;               // (site, machine, why) -> as the send-back by row
    int max;
    const char* hRowOf;
    uint32_t recovery; const char* hRecovery;             // where the recovery's charge reads its fee (a float of the site)
};
const Several kSeveral[] = {
    { &k8bc7, 0xD52AD0, "4883ec384989c9498378080f742a4c89", 0xD52640, "555756534883ec484c8b896857010048",
      0xD5A900, "4883ec5880b94007010000750980b9ba", 0xD5A9A0, "4883ec38c5f957c0c5f92fc1c5f910d1",
      0x10B36F0, "415641554154555756534881ec100100", 0x109EEE0, "4157415641554154555756534881ecb8",
      0x10BF3A0, "5756534883ec404989ca4189d34c89c3", 20, "5756534883ec204c8b81685701004989",
      0xD5AA22, "c5fa1089b82c0000c5f857c0c5f82fc10f83" },
    { &kC0b4, 0xCE76D0, "534883ec404889cb498378080f74294c", 0xCE7230, "555756534883ec584c8b89b835010048",
      0xCF6EE0, "4883ec684989c980b970ee0000000f85", 0xCF6FA0, "4883ec38c5f957c0c5f92fc1c5f910d1",
      0x103A700, "415641554154555756534881ec100100", 0x1026240, "4157415641554154555756534881ecb8",
      0x1046550, "41565756534883ec484889cb89d64d89", 20, "5756534883ec204c8b81b83501004989",
      0xCF7022, "c5fa1089d8240000c5f857c0c5f82fc10f83" },
    { &k778e, 0xDD7090, "534883ec404889cb498378080f74294c", 0xCCF740, "555756534883ec584c8b897818010048",
      0xD677C0, "4883ec684989c980b920d90000000f85", 0xD67880, "4883ec38c5f957c0c5f92fc1c5f910d1",
      0x103FEC0, "415641554154555756534881ec100100", 0x102AEF0, "4157415641554154555756534881ec88",
      0xDDA640, "4154555756534883ec504889ce89d34d", 20, "5756534883ec204c8b81781801004989",
      0xD675E2, "c5fa108938120000c5f857c0c5f82fc10f83" },
    { &kB9b1, 0xDDCA50, "534883ec404889cb498378080f74294c", 0xCD7CE0, "555756534883ec584c8b89f817010048",
      0xD6D540, "4883ec684989c980b9a8d80000000f85", 0xD6D600, "4883ec38c5f957c0c5f92fc1c5f910d1",
      0x103D380, "415641554154555756534881ec100100", 0x10277F0, "4157415641554154555756534881ec88",
      0xDE0000, "4154555756534883ec504889ce89d34d", 20, "5756534883ec204c8b81f81701004989",
      0xD6D362, "c5fa108938110000c5f857c0c5f82fc10f83" },
    { &kD928, 0xD61C20, "534883ec404889cb498378080f74294c", 0xC69A20, "555756534883ec584c8b892818010048",
      0xCF8C70, "4883ec684989c980b9e8d80000000f85", 0xCF8D30, "4883ec38c5f957c0c5f92fc1c5f910d1",
      0xF88C60, "41564154555756534881ec1801000048", 0xF71EF0, "4157415641554154555756534881ec88",
      0xD65050, "4154555756534883ec504889ce89d34d", 20, "5756534883ec204c8b81281801004989",
      0xCF8AB2, "c5fa108998110000c5f857c0c5f82fc10f83" },
};
const Several* SevOf(const Build* b) { for (auto& s : kSeveral) if (s.b == b) return &s; return nullptr; }
const Staging3* S3Of(const Build* b) { for (auto& s : kStaging3) if (s.b == b) return &s; return nullptr; }
const Build* B = &kD688;
uint8_t* g_ib = nullptr;
// The machine's world pose. Stock and modded vehicles can store it in different places.
struct alignas(32) VehiclePose { float axes[4][4]; double position[4]; };
using PoseFn = VehiclePose* (*)(VehiclePose*, uintptr_t);
int poseSlot = 0;
bool Is(uint32_t rva, const char* hex) {                  // the bytes at rva are hex (no rva or no hex: false)
    if (!rva || !hex || !g_ib) return false;
    for (size_t i = 0; hex[2 * i] && hex[2 * i + 1]; i++) {
        unsigned v = 0; sscanf_s(hex + 2 * i, "%2x", &v);
        if (g_ib[rva + i] != (uint8_t)v) return false;
    }
    return true;
}

// a list in the site: how many items it has
uint64_t Len(uintptr_t at, size_t size) {
    const uintptr_t b = At<uintptr_t>(at), e = At<uintptr_t>(at + 8);
    if (!b) return 0;
    if (B->counted) return e <= 4096 ? e : 0;
    return e > b ? (e - b) / size : 0;
}
uint64_t Count(uintptr_t s) { return Len(s + B->mach, 8); }
uintptr_t Mach(uintptr_t s, uint64_t n) { return n < Count(s) ? At<uintptr_t>(At<uintptr_t>(s + B->mach) + n * 8) : 0; }
std::string Name(uintptr_t m) {
    GStr g = At<GStr>(m + 8);
    return g.p && g.n < 256 ? std::string(g.p, (size_t)g.n) : std::string();
}
uint32_t Tick(uintptr_t s) { return At<uint32_t>(s + B->tick); }
// On foot as the game's bring sees it (0xCD1C10 refuses "step out of the seat first" otherwise): a figure in the
// avatar deque, and 0xC94740 (site) -> true, which is control mode +0x152F0 == 2 with the figure the one controlled.
// The figure stays in the deque while you sit in a machine, so the deque alone is not enough.
using FootModeFn = bool (*)(uintptr_t site);
FootModeFn FootMode = nullptr;
bool OnFoot(uintptr_t s) {
    uintptr_t d = At<uintptr_t>(s + B->avatars);
    if (!d || At<uintptr_t>(d + 0x10) == At<uintptr_t>(d + 0x30)) return false;
    return FootMode ? FootMode(s) : At<int32_t>(s + B->control) == 2;
}

struct Footprint {                  // what 0xCA7D40 fills in
    float e[4]; uint64_t pad; uint8_t* vb; uint8_t* ve; uint8_t* vc;
    ~Footprint() { if (vb) Free(vb, (uint64_t)(vc - vb)); }
    float Radius() const { return std::sqrt(std::max(e[0] * e[0], e[1] * e[1]) + std::max(e[2] * e[2], e[3] * e[3])); }
};
bool GetFoot(uintptr_t s, uint64_t n, Footprint& f) {
    memset(&f, 0, sizeof f);
    return Mach(s, n) && Foot(s, n, 0, &f);
}

// Where a figure stands. From 27535554 on its own position is read (+0x1140): the routine used before is written for
// machine bodies and can put a figure somewhere else.
bool FigurePos(uintptr_t figure, double* c) {
    if (SevOf(B)) { for (int i = 0; i < 3; ++i) c[i] = At<double>(figure + 0x1140 + 8 * i); return true; }
    if (!Centre) return false;
    Centre(c, figure);
    return true;
}

// who things are brought to: the figure on foot, or the machine you sit in
struct Ref { uint64_t n = 0; uintptr_t m = 0; double x = 0, z = 0; float yaw = 0; bool seated = false; };
bool GetRef(uintptr_t s, Ref& r) {
    uint64_t cnt = Count(s);
    if (OnFoot(s)) {
        int64_t n = (int64_t)At<int32_t>(s + B->player) + At<int64_t>(s + B->walkers);
        uintptr_t m = n >= 0 && (uint64_t)n < cnt ? Mach(s, (uint64_t)n) : 0;
        if (!m) {                                         // the first figure on foot
            uintptr_t first = At<uintptr_t>(At<uintptr_t>(s + B->avatars) + 0x10);
            for (uint64_t i = 0; i < cnt && !m; i++) if (Mach(s, i) == first) { m = first; n = (int64_t)i; }
        }
        if (!m) return false;
        r.n = (uint64_t)n; r.m = m; r.seated = false; r.yaw = At<float>(m + B->heading);
    } else {
        int32_t seat = At<int32_t>(s + B->seat);
        if (seat < 0 || (uint64_t)seat >= cnt || !Mach(s, (uint64_t)seat)) return false;
        r.n = (uint64_t)seat; r.m = Mach(s, r.n); r.seated = true;
        alignas(16) float q[4];
        Rot(q, r.m);                                     // its forward (+z) in the world, as a heading (x = sin, z = cos)
        float fx = 2 * (q[0] * q[2] + q[3] * q[1]), fz = 1 - 2 * (q[0] * q[0] + q[1] * q[1]);
        r.yaw = (fx * fx + fz * fz > 1e-6f) ? std::atan2(fx, fz) : 0.0f;
    }
    alignas(32) double c[4];
    if (r.seated) (*(void* (***)(double*, uintptr_t))r.m)[ml::PosSlot()](c, r.m);   // a machine's position (vtable, ml::PosSlot)
    else if (!FigurePos(r.m, c)) return false;
    r.x = c[0]; r.z = c[2];
    return std::isfinite(r.x) && std::isfinite(r.z) && std::isfinite(r.yaw);
}

// the nearest free, flat, dry spot around ref for machine n, then the game's put-down there
bool NotMine(uintptr_t s, uint64_t n);
bool PutNear(uintptr_t s, uint64_t n, const Ref& ref, float& ox, float& oz) {
    if (NotMine(s, n)) return false;
    Footprint f;
    if (!GetFoot(s, n, f)) return false;
    float r0 = f.Radius() + 1.5f;                          // as the game's own bring
    if (ref.seated) { Footprint v; if (GetFoot(s, ref.n, v)) r0 += v.Radius(); }
    float reach = At<float>(s + B->reach);
    if (!(reach >= 5.0f && reach <= 500.0f)) reach = 40.0f;
    float rmax = std::max(reach, r0 + 20.0f);
    float off = ref.seated ? kPi / 2 : 0.0f;               // seated: beside the machine, not in its way
    if (!Ring(s, &f, (float)ref.x, (float)ref.z, ref.yaw, off, r0, rmax, &ox, &oz, 1)) return false;
    float p[3] = { ox, oz, ref.yaw };
    return Put(s, n, 0, p, 1);
}

// in a session each machine is simulated by one game (its driver's, the host's when nobody drives it) and its state
// streams from there: a put-down on another game is undone by the next state, so only that game moves it
bool NotMine(uintptr_t s, uint64_t n) {
    if (net::SimulatedHere(s, n)) return false;
    static uint32_t toldAt = 0;
    if (Tick(s) - toldAt > 60 * 10) {
        toldAt = Tick(s);
        Log("kit: %s not moved: player %d's game simulates it in this session, only that game moves it",
            Name(Mach(s, n)).c_str(), net::Simulator(s, n));
    }
    return true;
}
// a guest's game does not write what the host's game owns (who owns which machine, the board's list): the host's
// game sets it and tells every player
bool GuestSkips(uintptr_t s, const char* what) {
    if (net::IsHost(s)) return false;
    static uint32_t toldAt = 0;
    if (Tick(s) - toldAt > 60 * 10) { toldAt = Tick(s); Log("kit: %s left to the host's game (this game is a guest)", what); }
    return true;
}
// the game's spawn beside the player (the shop's, 0xC35310 on 6567): (site, const string& row, string* why or null,
// bool) -> -1 refused, -2 asked of the host (a guest), else spawned and told to every player (the host). The game
// puts it beside you and makes it yours. In a session the kit's own spawn (the raw factory) would add a machine on
// this game alone, so the spawner uses this one there.
struct NStr { const char* p; uint64_t n; char buf[16]; };   // the game's std::string (libstdc++)
using NativeBesideFn = int (*)(uintptr_t site, const NStr* row, void* why, uint32_t flag);
int NativeBeside(uintptr_t s, const char* row, char* out, size_t n) {
    const uint32_t rva = net::SpawnBesideRva();
    if (!rva || !g_ib) { snprintf(out, n, "this game build has no spawn for sessions"); return -1; }
    NStr r{}; r.n = strlen(row);
    if (r.n < sizeof r.buf) { memcpy(r.buf, row, r.n + 1); r.p = r.buf; } else r.p = row;
    int k = ((NativeBesideFn)(g_ib + rva))(s, &r, nullptr, 0);
    Log("kit: %s spawned beside you by the game's own spawn: %d", row, k);
    if (k == -2) { snprintf(out, n, "asked the host for it"); return 1; }
    if (k < 0) { snprintf(out, n, "the game would not spawn it (step out of the seat, or the game's log says why)"); return -1; }
    snprintf(out, n, "brought beside you");
    return 1;
}

// a delivery made while seated: the machine comes to the station, then here
SRWLOCK g_lock = SRWLOCK_INIT;
struct Pending { bool on = false; bool seated = true; std::string row; uint64_t seat = 0; uint32_t until = 0; std::vector<uintptr_t> before; };
Pending g_pend;
uint32_t g_flagUntil = 0;

bool Known(const std::vector<uintptr_t>& v, uintptr_t m) { return std::find(v.begin(), v.end(), m) != v.end(); }
bool IsRow(const std::string& nm, const std::string& row) {   // row, or row_<number> (a second one of it)
    if (nm.compare(0, row.size(), row) != 0) return false;
    if (nm.size() == row.size()) return true;
    if (nm[row.size()] != '_' || nm.size() == row.size() + 1) return false;
    for (size_t i = row.size() + 1; i < nm.size(); i++) if (nm[i] < '0' || nm[i] > '9') return false;
    return true;
}

void TickBody(uintptr_t s) {
    bool underWay = At<uint8_t>(site_field::Where(s, B->order)) != 0;
    if (*g_flag && (!underWay || (int32_t)(Tick(s) - g_flagUntil) > 0)) *g_flag = 0;
    AcquireSRWLockExclusive(&g_lock);
    Pending p = g_pend;
    ReleaseSRWLockExclusive(&g_lock);
    if (!p.on) return;
    uint64_t found = UINT64_MAX;
    for (uint64_t i = 0, c = Count(s); i < c; i++) {
        uintptr_t m = Mach(s, i);
        if (!m || Known(p.before, m)) continue;
        std::string nm = Name(m);
        if (nm.compare(0, 10, "delivered_") == 0) nm.erase(0, 10);   // the game's station names some deliveries so
        if (IsRow(nm, p.row)) { found = i; break; }
    }
    bool done = true;
    if (found != UINT64_MAX) {
        Ref ref; float ox = 0, oz = 0;
        bool ok = GetRef(s, ref) && ref.seated == p.seated && PutNear(s, found, ref, ox, oz);
        if (ok) Log("kit: %s put down %s at (%.1f, %.1f)", Name(Mach(s, found)).c_str(), p.seated ? ("beside " + Name(ref.m)).c_str() : "next to you", ox, oz);
        else Log("kit: %s stays at the station: no free spot %s", Name(Mach(s, found)).c_str(),
                 p.seated ? "beside your machine (or you got out)" : "next to you (or you got in a machine)");
    } else if (!underWay || (int32_t)(Tick(s) - p.until) > 0) {
        Log("kit: %s did not come (the order was refused or ended); nothing to put beside your machine", p.row.c_str());
    } else done = false;
    if (done) { AcquireSRWLockExclusive(&g_lock); g_pend.on = false; ReleaseSRWLockExclusive(&g_lock); }
}

uint32_t BeforeOrderBody(uintptr_t s, const char* row, uint32_t flags) {
    if ((flags >> 16) & 0xFF) return flags;                // "Spawn at station": the game's way
    const bool foot = OnFoot(s);
    if (foot && g_flag != &g_noFlag) {                     // the game's bring, without the station and delivery area
        *g_flag = 1; g_flagUntil = Tick(s) + 60 * 30;
        return flags;
    }
    // seated, or on foot on a build without the kit's bring flag (staging): to the station, then next to you
    Ref ref;
    if (!GetRef(s, ref)) return flags;                     // the game says why
    Pending p;
    p.on = true; p.seated = !foot; p.row = row; p.seat = ref.n; p.until = Tick(s) + 60 * 30;
    for (uint64_t i = 0, c = Count(s); i < c; i++) if (uintptr_t m = Mach(s, i)) p.before.push_back(m);
    AcquireSRWLockExclusive(&g_lock); g_pend = std::move(p); ReleaseSRWLockExclusive(&g_lock);
    if (foot) Log("kit: %s ordered on foot: it comes to the station, then next to you", row);
    else Log("kit: %s ordered from the seat of %s: it comes to the station, then beside you", row, Name(ref.m).c_str());
    return foot ? flags : flags | 0x10000u;               // seated: to the station (the game brings only to one on foot)
}

void SpawnRaw(void* res, uintptr_t s, void* req) { Spawn(res, s, req); }

// a trailer of a mod from the F6 menu: its stock class (cls) named <row>_<tick>, put down next to you or beside
// your machine. The trailer factory hook picks the mod's spec by that name.

// ---- a command file for setting up scenes (tests, screenshots): <game>\mods\kit_cmd.txt, read on the game thread
// about twice a second while in a site, then renamed to kit_cmd.done. One command a line:
//   dump                              every machine: number, name, position
//   put <name> <x> <z> <heading>      the game's put-down (ground height, attachments follow)
//   place <name> <x> <y> <z> <yaw>    the game's PlaceMachineAt 0xEB5C90 (exact height; yaw as that function takes it, deg)
//   spawn <kind> <name> <x> <z>       a machine of a stock kind named <name> (a trailer named lowboy_N gets the mod's spec)
//                                     A mod trailer goes by its stock class: "spawn bale_trailer lowboy_1". A trailer
//                                     row's own name as the kind goes as its stock class too (KitSpawnFix, kit.cpp).
//   ground <x> <z>                    the ground height there
//   peek <name> <hex offset> [n]      n bytes (up to 64) of the machine object, for tests
//   antitip [on|off|log|set db0 db1 kp amax fade0 fade1|loadk <k>|heavyk <k>|kick <name> <rad/s>]   the roll help
//                                     (kit_stable.cpp; loadk: how much the load counts, heavyk: the bed's load mass)
//   antitip fill <name> <material> <m3> [floor top]   the game's bed fill (a trailer's floor and top: its spec's)
//   antitip where <name>              position, lean, pitch and m3 aboard
using PlaceAtFn = void (*)(uintptr_t site, uint64_t n, const double* pos, float yaw, void* opt);
using GroundFn = float (*)(uintptr_t site, float x, float z);
PlaceAtFn PlaceAt; GroundFn Ground;
bool g_cmdOk = false;
uint32_t g_cmdNext = 0;
std::string g_cmdPath;

uint64_t ByName(uintptr_t s, const char* nm) {
    for (uint64_t i = 0, c = Count(s); i < c; i++) if (uintptr_t m = Mach(s, i); m && Name(m) == nm) return i;
    return UINT64_MAX;
}
bool SafeName(uintptr_t m, char* out, size_t n) {
    __try { GStr g = At<GStr>(m + 8); if (!g.p || g.n >= n) return false; memcpy(out, g.p, (size_t)g.n); out[g.n] = 0; return true; }
    __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
}
// any machine's position: its vtable slot 22 (0xB0; 23 on 5c25, 24 on 4b79, 28 on 3c34, ml::PosSlot), as the trainer reads it (0x19C9B60 is the figure's own centre)
using PosFn = void* (*)(double* out, uintptr_t m);
bool SafeCentre(uintptr_t m, double* c) {
    __try { (*(PosFn**)m)[ml::PosSlot()](c, m); return std::isfinite(c[0]) && std::isfinite(c[2]); }
    __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
}
void OwnersLog(uintptr_t s, uint64_t i, const char* row);
// the game's per-machine checks of 0xCCDF30: 0xCC20F0 (site, i) a machine; 0xCC9E10 (site, i) -> its row (string*);
// 0xCCD4C0 (site, player, i) must be true; 0xCC2960 (site, player, i) must be false
// 27601761 returns the terminated ID itself (including the attachment variant at +0x78).
// The machine's instance name and earlier builds' station rows are still game strings.
using RowOfFn = const void* (*)(uintptr_t site, uint64_t machine);
GStr RowName(const void* value) {
    if (!value) return {};
    if (!Staging4(B)) return *static_cast<const GStr*>(value);
    const char* id = static_cast<const char*>(value);
    const size_t len = strnlen_s(id, 256);
    return len < 256 ? GStr{id, len} : GStr{};
}
void WhyOne(uintptr_t s, uint64_t i, int player, char* row, int* a, int* b, int* d) {
    using P2 = bool (*)(uintptr_t, uint64_t);
    using P3 = bool (*)(uintptr_t, int, uint64_t);
    uint8_t* ib = g_ib;
    if (B->isMach) __try { *a = ((P2)(ib + B->isMach))(s, i); } __except (EXCEPTION_EXECUTE_HANDLER) {}
    if (B->rowof) __try {
        const GStr g = RowName(((RowOfFn)(ib + B->rowof))(s, i));
        if (g.p && g.n < 63) { memcpy(row, g.p, g.n); row[g.n] = 0; }
    } __except (EXCEPTION_EXECUTE_HANDLER) {}
    if (B->mineOk) __try { *b = ((P3)(ib + B->mineOk))(s, player, i); } __except (EXCEPTION_EXECUTE_HANDLER) {}
    if (B->notOther) __try { *d = ((P3)(ib + B->notOther))(s, player, i); } __except (EXCEPTION_EXECUTE_HANDLER) {}
}
void RunCmd(uintptr_t s, const char* line) {
    char op[16] = "", a[64] = "", b[64] = "";
    float x = 0, y = 0, z = 0, w = 0;
    if (sscanf_s(line, "%15s", op, (unsigned)sizeof op) != 1 || op[0] == '#') return;
    if (!strcmp(op, "owners")) { OwnersLog(s, UINT64_MAX, nullptr); return; }
    if (!strcmp(op, "why")) {                            // the game's checks in its "which is yours" (0xCCDF30), per machine
        const int player = At<int>(s + B->player);
        int* seat = At<int*>(s + B->player + 4);
        for (uint64_t i = 0, c = Count(s); i < c; i++) {
            uintptr_t m = Mach(s, i); if (!m) continue;
            int a = -1, b = -1, d = -1; char r[64] = "?";
            WhyOne(s, i, player, r, &a, &b, &d);
            Log("cmd: why %3llu %-22s row '%s' machine %d ccd4c0 %d cc2960 %d seat %d", (unsigned long long)i, Name(m).c_str(),
                r, a, b, d, seat ? seat[i] : -9);
        }
        return;
    }
    if (!strcmp(op, "dump")) {
        Log("cmd: dump, tick %u, seat %d, %llu machines", Tick(s), At<int32_t>(s + B->seat), (unsigned long long)Count(s));
        for (uint64_t i = 0, c = Count(s); i < c; i++) {
            uintptr_t m = Mach(s, i); if (!m) continue;
            std::string nm; char nb[64] = "?";
            if (SafeName(m, nb, sizeof nb)) nm = nb;
            alignas(32) double ctr[4] = {};
            bool okc = SafeCentre(m, ctr);
            Log("cmd:   %3llu %-24s %s(%.2f, %.2f, %.2f)", (unsigned long long)i, nb, okc ? "" : "?", ctr[0], ctr[1], ctr[2]);
        }
    } else if (!strcmp(op, "put") && sscanf_s(line, "%*s %63s %f %f %f", a, (unsigned)sizeof a, &x, &z, &w) == 4) {
        uint64_t n = ByName(s, a);
        if (n == UINT64_MAX) { Log("cmd: put: no machine %s", a); return; }
        float p[3] = { x, z, w * kPi / 180.0f };
        bool ok = Put(s, n, 0, p, 1);
        Log("cmd: put %s at (%.2f, %.2f) heading %.1f: %s", a, x, z, w, ok ? "done" : "refused");
    } else if (!strcmp(op, "place") && sscanf_s(line, "%*s %63s %f %f %f %f", a, (unsigned)sizeof a, &x, &y, &z, &w) == 5) {
        uint64_t n = ByName(s, a);
        if (n == UINT64_MAX) { Log("cmd: place: no machine %s", a); return; }
        alignas(32) double pos[4] = { x, y, z, z };
        PlaceAt(s, n, pos, w * kPi / 180.0f, nullptr);
        Log("cmd: placed %s at (%.2f, %.2f, %.2f) yaw %.1f", a, x, y, z, w);
    } else if (!strcmp(op, "spawn") && sscanf_s(line, "%*s %63s %63s %f %f", a, (unsigned)sizeof a, b, (unsigned)sizeof b, &x, &z) == 4) {
        size_t al = strlen(a), bl = strlen(b);
        if (al > 15 || bl > 15) { Log("cmd: spawn: names up to 15 letters"); return; }
        alignas(16) uint8_t req[0x100] = {};
        alignas(16) uint8_t res[0x200] = {};
        *(uint8_t**)(req + 0x08) = req + 0x18; *(uint64_t*)(req + 0x10) = al; memcpy(req + 0x18, a, al + 1);
        *(float*)(req + 0x28) = x; *(float*)(req + 0x2C) = z;
        *(uint8_t**)(req + 0x38) = req + 0x48; *(uint64_t*)(req + 0x40) = bl; memcpy(req + 0x48, b, bl + 1);
        req[0x70] = 2;
        SpawnRaw(res, s, req);
        Log("cmd: spawn %s named %s at (%.2f, %.2f): %s", a, b, x, z, ByName(s, b) != UINT64_MAX ? "there" : "refused");
    } else if (!strcmp(op, "peek") && sscanf_s(line, "%*s %63s %63s", a, (unsigned)sizeof a, b, (unsigned)sizeof b) == 2) {
        uint64_t n = ByName(s, a);
        if (n == UINT64_MAX) { Log("cmd: peek: no machine %s", a); return; }
        unsigned off = 0, len = 16;
        if (sscanf_s(b, "%x", &off) != 1) return;
        sscanf_s(line, "%*s %*s %*s %u", &len);
        if (len > 64) len = 64;
        uintptr_t m = Mach(s, n);
        char hex[64 * 3 + 1] = ""; float f = 0;
        for (unsigned i = 0; i < len; i++) snprintf(hex + i * 3, 4, "%02x ", At<uint8_t>(m + off + i));
        memcpy(&f, (const void*)(m + off), 4);
        Log("cmd: peek %s (%p) +0x%X: %s(float %.3f)", a, (void*)m, off, hex, f);
    } else if (!strcmp(op, "ground") && sscanf_s(line, "%*s %f %f", &x, &z) == 2) {
        Log("cmd: ground at (%.2f, %.2f) is %.3f", x, z, Ground(s, x, z));
    } else Log("cmd: not understood: %s", line);
}
void RunCmdSafe(uintptr_t s, const char* l) {
    __try { RunCmd(s, l); } __except (EXCEPTION_EXECUTE_HANDLER) { Log("cmd: failed: %s", l); }
}
void CmdTick(uintptr_t s) {
    if (!cfg::ModderMode() || !g_cmdOk) return;
    if ((int32_t)(g_cmdNext - Tick(s)) > 30) g_cmdNext = Tick(s);    // a new site: its tick count starts again
    if ((int32_t)(Tick(s) - g_cmdNext) < 0) return;
    g_cmdNext = Tick(s) + 30;
    FILE* f = nullptr;
    if (fopen_s(&f, g_cmdPath.c_str(), "rb") || !f) return;
    std::vector<std::string> lines; char buf[256];
    while (fgets(buf, sizeof buf, f)) { buf[strcspn(buf, "\r\n")] = 0; if (buf[0]) lines.push_back(buf); }
    fclose(f);
    std::string done = g_cmdPath.substr(0, g_cmdPath.size() - 3) + "done";
    DeleteFileA(done.c_str()); MoveFileA(g_cmdPath.c_str(), done.c_str());
    for (auto& l : lines) RunCmdSafe(s, l.c_str());
}

// ---- why an order brought nothing, for the spawner (it says so instead of "on its way")
// The spawn's room check 0x101A8F0 (site, const string& kind) -> "this site has no room for another bucket" (bed,
// hopper) or null: a site holds 16 buckets and beds (loaders, excavators, trucks, tippers, trailers, hoppers).
using RoomFn = const char* (*)(uintptr_t site, const GStr* kind);
RoomFn Room = nullptr;
const char* RoomSafe(uintptr_t s, const char* cls) {
    if (!Room || !cls || !*cls) return nullptr;
    GStr g{ cls, strlen(cls) };
    __try { return Room(s, &g); } __except (EXCEPTION_EXECUTE_HANDLER) { return nullptr; }
}
// one of yours of this row out on the site: delivered_row first (a bought attachment), then row or row_N
uint64_t FindOwned(uintptr_t s, const char* row) {
    std::string r = row, d = std::string("delivered_") + row;
    uint64_t c = Count(s), hit = UINT64_MAX;
    for (uint64_t i = 0; i < c; i++) {
        uintptr_t m = Mach(s, i); if (!m) continue;
        std::string nm = Name(m);
        if (S3Of(B)) {
            auto ow=At<uint8_t*>(s+B->owner);
            if (!ow || Len(s+B->owner, 1) <= i ||
                (ow[i] && ow[i]!=At<int>(s+B->player)+1)) continue;
        }
        if (nm == d) return i;
        if (hit == UINT64_MAX && IsRow(nm, r)) hit = i;
    }
    return hit;
}
// a pointer to target among obj's first 0x2000 bytes
bool HasPtr(uintptr_t obj, uintptr_t target) {
    __try { for (size_t o = 0; o < 0x2000; o += 8) if (At<uintptr_t>(obj + o) == target) return true; }
    __except (EXCEPTION_EXECUTE_HANDLER) {}
    return false;
}
// an attachment on a machine (a bucket on a loader, a box on a hook truck): the two point at each other
bool OnAMachine(uintptr_t s, uintptr_t m) {
    for (uint64_t i = 0, c = Count(s); i < c; i++) {
        uintptr_t x = Mach(s, i);
        if (x && x != m && HasPtr(x, m) && HasPtr(m, x)) return true;
    }
    return false;
}
// An order that brought nothing. kind 0 a machine, 1 an attachment (the game keeps one of each of yours: when yours
// is out on the site, bring that one to you), 2 a trailer or loose box (any number).
// d688fe6ae923: rows the station lists that the game itself never spawns ("this machine cannot be spawned" in its log)
bool GameNeverSpawns(const char* row) {
    static const char* const k[] = { "bandvagn", "trailer", "bucket", "plow", "forks", "jib" };
    if (!g_lightBuild || !row) return false;
    for (const char* r : k) if (!strcmp(row, r)) return true;
    return false;
}
void NothingBody(uintptr_t s, const char* row, const char* cls, int kind, char* out, size_t n) {
    if (GameNeverSpawns(row)) { snprintf(out, n, "the game cannot spawn this one on this build (only buy or find it)"); return; }
    if (RoomSafe(s, cls)) { snprintf(out, n, "no room, the site has its 16 buckets and beds"); return; }
    // seated: the game sends nothing to you in a machine ("step out of the seat first", only in its log)
    if (!OnFoot(s) && (kind == 2 || FindOwned(s, row) == UINT64_MAX)) { Ref r; if (GetRef(s, r) && r.seated) { snprintf(out, n, "get out of the machine first (the game only brings it to you on foot)"); return; } }
    if (kind == 2) return;
    uint64_t i = FindOwned(s, row);
    if (i == UINT64_MAX && OnFoot(s) && ByName(s, row) != UINT64_MAX) {
        // the game hands over the site's own one of the row instead of sending another ("found: ... quietly")
        snprintf(out, n, "the site's own one is here already: the game sends no second one");
        return;
    }
    if (i == UINT64_MAX) {
        // seated, the order goes through the forward station; a site without one needs you on foot
        alignas(32) double at[4] = {};
        Ref r;
        if (!OnFoot(s) && Station && GetRef(s, r)) { at[0] = r.x; at[2] = r.z; if (!Station(s, at, 0)) snprintf(out, n, "get out of the machine first (this site has no forward station)"); }
        return;
    }
    uintptr_t m = Mach(s, i);
    Ref ref;
    if (!GetRef(s, ref)) { snprintf(out, n, "yours is on the site already"); return; }
    alignas(32) double ctr[4] = {};
    double dist = SafeCentre(m, ctr) ? std::hypot(ctr[0] - ref.x, ctr[2] - ref.z) : -1;
    char away[32] = "";
    if (dist >= 0) snprintf(away, sizeof away, ", %.0f m away", dist);
    if (ref.seated && ref.n == i) { snprintf(out, n, "you are in it"); return; }
    if (kind == 1 && OnAMachine(s, m)) { snprintf(out, n, "yours is on a machine already%s", away); return; }
    float ox = 0, oz = 0;
    if (PutNear(s, i, ref, ox, oz)) {
        snprintf(out, n, "yours was on the site: brought to you");
        Log("kit: %s was on the site already (%.0f m away): put down %s at (%.1f, %.1f)", Name(m).c_str(), dist,
            ref.seated ? "beside your machine" : "next to you", ox, oz);
    } else snprintf(out, n, "yours is on the site%s (no free spot near you)", away);
}
// "At the station" when yours of the row is already out on the site: the game keeps one of each of yours and sends no
// second, so yours is put down beside the forward station the way the game delivers there: 0xCC78A0 (site, const
// double pos[4], exclude) -> the forward station nearest pos (any distance; null: the site has none), 0xCC7DC0 (site,
// station, footprint, float* x, float* z, float* yaw) -> a free spot beside it (as the bring's place picker 0xCD8260
// calls them), then the game's put-down (what it carries goes with it). 1 moved, 0 none of yours out there (or no
// room: the spawner says why as usual), -1 it stays (out: why). Not one you sit in, nor an attachment on a machine.
int RestationBody(uintptr_t s, const char* row, const char* cls, int kind, char* out, size_t n) {
    Ref ref;
    const bool haveRef = GetRef(s, ref);
    if (Station && haveRef) {                             // no station: the game's order sent nothing for that
        alignas(32) double at[4] = { ref.x, 0, ref.z, 0 };
        if (!Station(s, at, 0)) { snprintf(out, n, "this site has no forward station (use Bring to me)"); return -1; }
    }
    if (kind == 2 || RoomSafe(s, cls)) return 0;
    uint64_t i = FindOwned(s, row);
    if (i == UINT64_MAX) return 0;
    uintptr_t m = Mach(s, i);
    if (haveRef && ref.seated && ref.n == i) { snprintf(out, n, "you are in it"); return -1; }
    if (kind == 1 && OnAMachine(s, m)) { snprintf(out, n, "yours is on a machine already"); return -1; }
    if (!Station || !Beside) { snprintf(out, n, "yours is on the site already"); return -1; }
    alignas(32) double pos[4] = {};                       // the station nearest you (else nearest the machine)
    if (haveRef) { pos[0] = ref.x; pos[2] = ref.z; }
    else if (!SafeCentre(m, pos)) { snprintf(out, n, "yours is on the site already"); return -1; }
    uintptr_t st = Station(s, pos, 0);
    if (!st) { snprintf(out, n, "this site has no forward station"); return -1; }
    Footprint f;
    float x = 0, z = 0, yaw = 0;
    if (!GetFoot(s, i, f) || !Beside(s, st, &f, &x, &z, &yaw, 1)) { snprintf(out, n, "yours is on the site (no free spot at the station)"); return -1; }
    float p[3] = { x, z, yaw };
    if (NotMine(s, i)) { snprintf(out, n, "someone else's game moves it now (who drives it, or the host)"); return -1; }
    if (!Put(s, i, 0, p, 1)) { snprintf(out, n, "yours is on the site (the game would not move it)"); return -1; }
    Log("kit: %s was out on the site: put down at the forward station (%.1f, %.1f)", Name(m).c_str(), x, z);
    return 1;
}
// ---- the game's send-back (the forward station board's "Send back"): 0x1040270 (site, const string& row, string* why)
// -> the machine's number, -1 not sent, -2 asked of the host. Its lookup of the row (0xCCDF30) knows the mods' rows
// (kit CAT_CMP). Asked first, so the spawner can say why: which of yours (0xCCDF30 (site, player, row) -> machine or -1)
// and the game's refusal (0x10294F0 (site, player, machine) -> "it is not yours on the site", ... or null).
using FindMineFn = int (*)(uintptr_t site, int player, const GStr* row);
using SendCheckFn = const char* (*)(uintptr_t site, int player, int machine);
using SendBackFn = int (*)(uintptr_t site, const GStr* row, void* why);
FindMineFn FindMine = nullptr; SendCheckFn SendCheck = nullptr; SendBackFn SendBackGame = nullptr;
bool IsOwned(uintptr_t s, const char* row);
bool Claim(uintptr_t s, uint64_t i);
void OwnersLog(uintptr_t s, uint64_t i, const char* row);
bool SendBackBody(uintptr_t s, const char* row, char* out, size_t n) {
    GStr g{ row, strlen(row) };
    int player = At<int>(s + B->player);
    int i = FindMine(s, player, &g);
    if (i < 0 && IsOwned(s, row)) {                      // yours, spawned without the game's owner bytes: claim it
        uint64_t k = FindOwned(s, row);
        if (k != UINT64_MAX) { Claim(s, k); i = FindMine(s, player, &g); }
        if (i < 0) OwnersLog(s, k, row);
    }
    if (i < 0) { snprintf(out, n, "none of yours is on the site"); return false; }
    Ref ref;
    if (GetRef(s, ref) && ref.seated && ref.n == (uint64_t)i) { snprintf(out, n, "get out of it first"); return false; }
    if (const char* why = SendCheck(s, player, i)) { snprintf(out, n, "not sent back: %s", why); return false; }
    std::string nm = Name(Mach(s, (uint64_t)i));
    int r = SendBackGame(s, &g, nullptr);
    if (r == -2) { snprintf(out, n, "asked the host to send it back"); return true; }
    if (r < 0) { snprintf(out, n, "the game would not send it back"); return false; }
    snprintf(out, n, "sent back to your depot");
    Log("kit: %s (%s) sent back", nm.c_str(), row);
    return true;
}

// ---- another one of a row, as many as you like ("Bring to me" again when yours is already beside you). The game keeps
// one of each of yours, so the next is spawned the way the kit spawns its trailers: the row's class named <row>_<N> (the
// first free N; use the request's supported name length), the mods' files picked by that name as for one loaded from a
// save, then put down next to you (or beside your machine) and made yours. 1 spawned (made = its name), 0 not asked for
// (none of yours out, or yours is not near you: bring that one first), -1 not spawned (out: why).
constexpr double kNearYou = 30.0;
int SpawnBeside(uintptr_t s, const char* row, const char* cls, const Ref& ref, bool rowName, char* made, size_t mn, char* out, size_t n, bool claim = true);
int AnotherBody(uintptr_t s, const char* row, const char* cls, char* made, size_t mn, char* out, size_t n) {
    uint64_t i = FindOwned(s, row);
    if (i == UINT64_MAX) return 0;
    Ref ref;
    if (!GetRef(s, ref)) return 0;
    alignas(32) double c[4] = {};
    const bool inIt = ref.seated && ref.n == i;
    if (!inIt && (!SafeCentre(Mach(s, i), c) || std::hypot(c[0] - ref.x, c[2] - ref.z) > kNearYou)) return 0;
    return SpawnBeside(s, row, cls, ref, false, made, mn, out, n);
}
// a new one of the row spawned the way the kit spawns its trailers (the row's class, the mods' files picked by its
// name as for one loaded from a save), put down next to you or beside your machine and made yours. Named the row itself
// when rowName and that is free, else <row>_<N> (the first free N; subject to the build's limit). 1 (made = its name),
// -1 (out: why)
int SpawnBeside(uintptr_t s, const char* row, const char* cls, const Ref& ref, bool rowName, char* made, size_t mn, char* out, size_t n, bool claim) {
    if (net::Online(s)) { *made = 0; return NativeBeside(s, row, out, n); }
    size_t clen = cls ? strlen(cls) : 0;
    // The short storage in a game string is 15 bytes. Longer Workshop IDs
    // need the game's allocator because the factory can move the string.
    const size_t maxID = S3Of(B) && Is(S3Of(B)->alloc,"534883ec20b8010000004885c9480f45") &&
                         Is(B->strdtor, B->hStrDtor) ? 63 : 15;
    if (!clen || clen > maxID) { snprintf(out, n, "step out to order this machine"); return -1; }
    if (RoomSafe(s, cls)) { snprintf(out, n, "no room, the site has its 16 buckets and beds"); return -1; }
    char name[64] = "";
    if (rowName && strlen(row) <= maxID && ByName(s, row) == UINT64_MAX) snprintf(name, sizeof name, "%s", row);
    for (int k = 2; k < 100 && !*name; k++) {
        char t[64];
        int len = snprintf(t, sizeof t, "%s_%d", row, k);
        if (len < 0 || size_t(len) > maxID) break;
        if (ByName(s, t) == UINT64_MAX) memcpy(name, t, (size_t)len + 1);
    }
    if (!*name) { snprintf(out, n, "no free name for another copy"); return -1; }
    const size_t len = strlen(name);
    float side = 6.0f;
    if (ref.seated) { Footprint v; if (GetFoot(s, ref.n, v)) side += v.Radius(); }
    float rx = std::cos(ref.yaw), rz = -std::sin(ref.yaw);
    alignas(16) uint8_t req[0x100] = {};
    alignas(16) uint8_t res[0x200] = {};
    auto assign = [&](size_t off, const char* src, size_t count) {
        uint8_t* str = req + off;
        void* data = str + 16;
        if (count > 15) {
            using Alloc = void* (*)(size_t);
            data = reinterpret_cast<Alloc>(g_ib + S3Of(B)->alloc)(count+1);
            memcpy(str+16, &count, sizeof count);
        }
        memcpy(data, src, count+1);
        memcpy(str, &data, sizeof data);
        memcpy(str+8, &count, sizeof count);
    };
    assign(0x08, cls, clen);
    assign(0x38, name, len);
    *(float*)(req + 0x28) = (float)ref.x + rx * side;
    *(float*)(req + 0x2C) = (float)ref.z + rz * side;
    req[0x70] = 2;
    Spawn(res, s, req);                                  // the limit as mod_loader.ini has it
    if (maxID > 15) {
        using Destroy = void (*)(uintptr_t);
        auto release = reinterpret_cast<Destroy>(g_ib+B->strdtor);
        release(uintptr_t(req+0x38));
        release(uintptr_t(req+0x08));
    }
    uint64_t k = ByName(s, name);
    if (k == UINT64_MAX) { snprintf(out, n, "the game would not spawn it (the game's log says why)"); Log("kit: %s (a %s) not spawned: the game refused it", name, cls); return -1; }
    float ox = 0, oz = 0;
    if (PutNear(s, k, ref, ox, oz)) Log("kit: %s spawned as %s, put down %s at (%.1f, %.1f)", row, name, ref.seated ? "beside your machine" : "next to you", ox, oz);
    else Log("kit: %s spawned as %s, stays where it appeared (no free spot near you)", row, name);
    if (claim) Claim(s, k);
    snprintf(made, mn, "%s", name);
    return 1;
}
// "Bring to me" while you sit in a machine. The game refuses its own order then ("step out of the seat first", the one
// to the station too), so the kit brings it: yours of the row out on the site is put down beside your machine, else a
// new one is spawned there and made yours, as the game's order would. 1 done (out: what happened, made: a new one's
// name), 0 you are on foot (the game's order), -1 not done (out: why)
int SeatedBody(uintptr_t s, const char* row, const char* cls, int kind, char* made, size_t mn, char* out, size_t n) {
    if (OnFoot(s)) return 0;
    Ref ref;
    if (!GetRef(s, ref) || !ref.seated) return 0;
    // a trailer: any number of them, so always a new one (the game's order would send a new one too)
    uint64_t i = kind == 2 ? UINT64_MAX : FindOwned(s, row);
    if (i != UINT64_MAX) {
        uintptr_t m = Mach(s, i);
        if (ref.n == i) { snprintf(out, n, "you are in it"); return -1; }
        if (kind == 1 && OnAMachine(s, m)) { snprintf(out, n, "yours is on a machine already"); return -1; }
        float ox = 0, oz = 0;
        if (net::Online(s) && !net::SimulatedHere(s, i)) { snprintf(out, n, "yours is out on the site (in a session the host's game moves it: send it back first)"); return -1; }
        if (!PutNear(s, i, ref, ox, oz)) { snprintf(out, n, "yours is on the site (no free spot beside your machine)"); return -1; }
        Log("kit: %s was on the site: put down beside %s at (%.1f, %.1f)", Name(m).c_str(), Name(ref.m).c_str(), ox, oz);
        snprintf(out, n, "yours was on the site \xC2\xB7 beside you now");
        return 1;
    }
    const int r = SpawnBeside(s, row, cls, ref, true, made, mn, out, n);
    if (r > 0) snprintf(out, n, "brought beside you");
    return r;
}
// ---- yours: the site's owned set, a std::set<std::string> of catalog rows at site+0x11348 (header +0x11350, count
// +0x11370): what the forward station's board lists under YOURS (bring out, send back) and the site's save keeps.
// 0xCCB230 (site, const string& row, bool announce, int player) makes a row yours (a catalog row the game ships; quiet
// with announce 0, player -1); 0x12E3EA0 (set, ptr, len) finds a row (-> the header when not there). The game takes a
// row out of the set as at 0x12FECC3: 0x1B35EF0 (node, header) unlinks the node, 0x1AF9CD0 destroys its name (+0x20),
// 0x1B43BE0 frees the node (0x40 bytes), the count goes down.
using OwnFn = void (*)(uintptr_t site, const void* row, bool announce, int player);
using SetFindFn = uintptr_t (*)(uintptr_t set, const char* p, uint64_t n);
using UnlinkFn = uintptr_t (*)(uintptr_t node, uintptr_t header);
using StrDtorFn = void (*)(uintptr_t str);
OwnFn OwnGame = nullptr; SetFindFn SetFind = nullptr; UnlinkFn Unlink = nullptr; StrDtorFn StrDtor = nullptr;
uintptr_t OwnedSet(uintptr_t s) { return site_field::Where(s, B->owned); }
bool IsOwned(uintptr_t s, const char* row) {
    const uintptr_t set = OwnedSet(s);
    return set && SetFind(set, row, strlen(row)) != set + 8;
}
// Staging3 tracks workshop items on the site, but its stock unlock routine
// skips them. Only add verified local player machines to this site's board.
// Do not edit the global logbook or infer ownership from a name alone.
const char* LocalModRow(uintptr_t s, const std::string& name) {
    if (!S3Of(B) || net::Online(s) || At<uint8_t>(s + S3Of(B)->online) || name.empty()) return nullptr;
    const uint8_t* rows = nullptr; uint32_t stock = 0;
    const uint32_t count = kit::bring::Catalog(&rows, &stock);
    if (!rows || !stock || count <= stock) return nullptr;
    std::string item = name.compare(0, 10, "delivered_") == 0 ? name.substr(10) : name;
    const char* candidate = nullptr;
    for (uint32_t i = stock; i < count; ++i) {
        const auto r = rows + 0x20 * i;
        const auto kind = *(const uint16_t*)(r + 0x18);
        if (kind != 0x100 && kind != 0x102) continue;
        const char* id = *(const char* const*)r;
        if (!id || !*id) continue;
        if (item == id) return id;
        if (IsRow(item, id)) candidate = id;
    }
    return candidate;
}
using InsertRow = void (*)(uintptr_t, const GStr*);
InsertRow InsertLocal = nullptr;

// On staging4 the unlock inlines the node copy. Use the game's unique-position lookup and
// tree insertion, and its allocator for both the node and any long name. Unown frees both.
struct Insert4 { const Build* b; uint32_t locate, insert; };
const Insert4 kInsert4[] = { { &kC0b4, 0xC92390, 0x1C63AE0 }, { &k778e, 0xD5FD80, 0x1C87460 }, { &kB9b1, 0xD65B00, 0x1C70620 }, { &kD928, 0xCF1700, 0x1B1BA30 } };
const Insert4* Insert4Of(const Build* b) { for (auto& i : kInsert4) if (i.b == b) return &i; return nullptr; }
void InsertLocal4(uintptr_t set, const GStr* key) {
    const Insert4* at = Insert4Of(B);
    if (!at) return;
    struct Position { uintptr_t existing, parent; } pos{};
    using Locate = Position* (*)(Position*, uintptr_t, const char*, uint64_t);
    using Insert = void (*)(bool, uintptr_t, uintptr_t, uintptr_t);
    using Alloc = void* (*)(size_t);
    const auto alloc = reinterpret_cast<Alloc>(g_ib + S3Of(B)->alloc);
    reinterpret_cast<Locate>(g_ib + at->locate)(&pos, set, key->p, key->n);
    if (!pos.parent || pos.existing) return;
    const uintptr_t head = set + 8;
    bool left = pos.parent == head;
    if (!left) {
        const auto parent = At<GStr>(pos.parent + 0x20);
        const int cmp = memcmp(key->p, parent.p, std::min(key->n, parent.n));
        left = cmp < 0 || (!cmp && key->n < parent.n);
    }
    static_assert(sizeof(NStr) == 0x20);
    const auto node = reinterpret_cast<uintptr_t>(alloc(0x40));
    auto& name = *reinterpret_cast<NStr*>(node + 0x20);
    name.n = key->n;
    char* text = name.buf;
    if (name.n >= sizeof name.buf) {
        text = static_cast<char*>(alloc(name.n + 1));
        memcpy(name.buf, &name.n, sizeof name.n);
    }
    memcpy(text, key->p, name.n + 1);
    name.p = text;
    reinterpret_cast<Insert>(g_ib + at->insert)(left, node, pos.parent, head);
    ++*reinterpret_cast<uint64_t*>(set + 0x28);
}
bool RegisterLocal(uintptr_t s, const char* row) {
    if (!S3Of(B) || !SetFind || !FindMine || !row || net::Online(s)) return false;
    if (IsOwned(s, row)) return true;
    const int player = At<int>(s+B->player);
    if (player != 0 || !InsertLocal) return false;
    GStr g{row, strlen(row)};
    const int i = FindMine(s, player, &g);
    if (i < 0 || uint64_t(i) >= Count(s) || !Mach(s, i)) return false;
    auto st = At<uint8_t*>(s+B->state), ow = At<uint8_t*>(s+B->owner);
    if (!st || !ow || Len(s+B->state,1) <= uint64_t(i) || Len(s+B->owner,1) <= uint64_t(i) ||
        st[i]!=2 || ow[i]!=player+1) return false;
    const char* found = LocalModRow(s, Name(Mach(s, i)));
    if (!found || strcmp(found,row)) return false;
    // Insert only after checking the delivered machine against the local catalog.
    InsertLocal(OwnedSet(s), &g);
    const bool ok = IsOwned(s,row);
    Log("kit: local station registration %s, machine %d, owner %d: %s",row,i,player+1,ok?"verified":"failed");
    return ok;
}
bool OwnBody(uintptr_t s, const char* row) {
    if (IsOwned(s, row)) return true;
    if (GuestSkips(s, "making a row yours")) return false;
    GStr g{ row, strlen(row) };
    // The staging4 unlock takes a string_view (length first). Orders and delivery still take strings.
    if (Staging4(B)) {
        struct View { uint64_t n; const char* p; } view{g.n, g.p};
        OwnGame(s, &view, false, -1);
    } else OwnGame(s, &g, false, -1);
    bool ok = IsOwned(s, row);
    if (!ok && LocalModRow(s,row)) {
        // The on-foot station order can precede the spawn. Claim retries it.
        if (RegisterLocal(s,row)) return true;
        Log("kit: %s awaiting a confirmed local owner before station registration",row);
        return false;
    }
    Log(ok ? "kit: %s is yours now (the forward station's board lists it)" : "kit: %s could not be made yours (the game does not ship it)", row);
    return ok;
}
bool Unown(uintptr_t s, const char* row) {
    if (GuestSkips(s, "taking a row off the board")) return false;
    const uintptr_t set = OwnedSet(s);
    if (!set) return false;
    const uintptr_t head = set + 8, node = SetFind(set, row, strlen(row));
    if (node == head || !node) return false;
    uintptr_t z = Unlink(node, head);
    StrDtor(z + 0x20);
    Free((void*)z, 0x40);
    *(uint64_t*)(set + 0x28) -= 1;
    return true;
}
// A machine the game counts as yours on the site: per machine index, state [site+0x15650][i] == 2 and owner
// [site+0x15668][i] == player + 1 (0xCCA5D0, which finds yours of a row past the stock 40; the spawn 0x102DDD0 sets
// the state from its order, 0x1029EF0 the owner). The kit's spawns of mods' rows come without them, so the game's
// send-back (and the board) did not see them as yours: Claim sets both (in bounds of the two byte vectors).
bool Claim(uintptr_t s, uint64_t i) {
    if (GuestSkips(s, "claiming a machine")) return false;
    const int player = At<int>(s + B->player);
    uint8_t *st = At<uint8_t*>(s + B->state), *ste = st + Len(s + B->state, 1);
    uint8_t *ow = At<uint8_t*>(s + B->owner), *owe = ow + Len(s + B->owner, 1);
    if (!st || !ow || ste < st || owe < ow || i >= (uint64_t)(ste - st) || i >= (uint64_t)(owe - ow) || player < 0 || player > 250) {
        Log("kit: machine %llu (%s) not claimed: state bytes %lld, owner bytes %lld, player %d", (unsigned long long)i,
            Name(Mach(s, i)).c_str(), st ? (long long)(ste - st) : -1, ow ? (long long)(owe - ow) : -1, player);
        return false;
    }
    if (!Mach(s,i) || (ow[i] && ow[i] != uint8_t(player+1))) return false;
    if (S3Of(B) && st[i]!=2 && LocalModRow(s,Name(Mach(s,i)))) return false;
    if (st[i] != 2 || ow[i] != (uint8_t)(player + 1)) {
        Log("kit: %s made yours on the site (state %u -> 2, owner %u -> %d)", Name(Mach(s, i)).c_str(), st[i], ow[i], player + 1);
        st[i] = 2; ow[i] = (uint8_t)(player + 1);
    }
    // what the game hung on it at spawn (a hook truck's body, <name>_tipper, seated in its hook) is yours with it: the
    // save keeps a machine with no owner only while it rides on one ("its player gone: set it down first")
    uintptr_t m = Mach(s, i);
    const std::string nm = Name(m);
    if (const char* row = LocalModRow(s, nm)) RegisterLocal(s,row);
    for (uint64_t j = 0, c = Count(s); m && !nm.empty() && j < c; j++) {
        uintptr_t x = Mach(s, j);
        if (!x || j == i || j >= (uint64_t)(ste - st) || j >= (uint64_t)(owe - ow)) continue;
        if (ow[j] && (ow[j] != uint8_t(player+1) || st[j] == 2)) continue;
        const std::string o = Name(x);
        if (o.size() <= nm.size() + 1 || o.compare(0, nm.size(), nm) != 0 || o[nm.size()] != '_') continue;
        if (o[nm.size() + 1] >= '0' && o[nm.size() + 1] <= '9') continue;         // dozer_2: a machine of its own
        if (!HasPtr(x, m) || !HasPtr(m, x)) continue;                          // dozer_large: not on it
        Log("kit: %s (on %s) made yours with it", o.c_str(), nm.c_str());
        st[j] = 2; ow[j] = (uint8_t)(player + 1);
    }
    return true;
}
// every 10 s: what rides on a machine of yours (a hook truck's body) is yours too, also in saves from before this
uint32_t g_sweepAt = 0;
void SweepBody(uintptr_t s) {
    const uint32_t t = Tick(s);
    if ((uint32_t)(t - g_sweepAt) < 600) return;          // (a site loaded at an earlier tick sweeps at once)
    g_sweepAt = t;
    if (!net::IsHost(s)) return;                          // the host's game keeps who owns what
    const int player = At<int>(s + B->player);
    uint8_t *st = At<uint8_t*>(s + B->state), *ste = st + Len(s + B->state, 1);
    uint8_t *ow = At<uint8_t*>(s + B->owner), *owe = ow + Len(s + B->owner, 1);
    if (!st || !ow || ste < st || owe < ow || player < 0 || player > 250) return;
    const uint64_t c = std::min<uint64_t>(Count(s), (uint64_t)std::min(ste - st, owe - ow));
    for (uint64_t i = 0; i < c; i++) if (st[i] == 2 && ow[i] == (uint8_t)(player + 1) && Mach(s, i)) Claim(s, i);
}
// what the game's ownership bytes say, for a send-back that found none of yours (and the "owners" test verb)
void OwnersLog(uintptr_t s, uint64_t k, const char* row) {
    const int player = At<int>(s + B->player);
    uint8_t *st = At<uint8_t*>(s + B->state), *ste = st + Len(s + B->state, 1);
    uint8_t *ow = At<uint8_t*>(s + B->owner), *owe = ow + Len(s + B->owner, 1);
    long long ns = st ? (long long)(ste - st) : -1, no = ow ? (long long)(owe - ow) : -1;
    Log("kit: owners for %s: player %d, %llu machines, state bytes %lld, owner bytes %lld, machine %lld", row ? row : "-",
        player, (unsigned long long)Count(s), ns, no, k == UINT64_MAX ? -1LL : (long long)k);
    for (uint64_t i = 0, c = Count(s); i < c; i++) {
        uintptr_t m = Mach(s, i); if (!m) continue;
        Log("kit:   %3llu %-24s state %d owner %d", (unsigned long long)i, Name(m).c_str(),
            (long long)i < ns ? st[i] : -1, (long long)i < no ? ow[i] : -1);
    }
}
// the spawner's Remove: yours of this row on the site goes back (the game's send-back), then the row is no longer
// yours (off the board; the site's next save keeps it so). One spawned before it was yours is made yours first, so
// the game sends it back.
// a machine Remove sent off the site: the game takes yours away at once, but the site's own (the ones a site starts
// with) it puts back at once as a new machine of the same name (d688: "remove: compactor, the site's own, away", and
// the board still lists it on the site). So it is looked for by name, not by pointer: there right after the send-back,
// or back within a few seconds, means it stays (a passing note says so)
struct RemoveCheck { bool on = false; std::string name, row; uint32_t until = 0; };
RemoveCheck g_rm;
bool OnSite(uintptr_t s, const std::string& name) { return !name.empty() && ByName(s, name.c_str()) != UINT64_MAX; }
bool RemoveBody(uintptr_t s, const char* row, char* out, size_t n) {
    GStr g{ row, strlen(row) };
    const int player = At<int>(s + B->player);
    const bool was = IsOwned(s, row);
    bool tmp = false, still = false;
    int i = FindMine(s, player, &g);
    if (i < 0) {                                         // one spawned before the spawner made them yours
        uint64_t k = FindOwned(s, row);
        if (k != UINT64_MAX) {
            if (!was) tmp = OwnBody(s, row);
            Claim(s, k);
            i = FindMine(s, player, &g);
        }
    }
    auto undo = [&] { if (tmp) Unown(s, row); };
    if (i >= 0) {
        Ref ref;
        if (GetRef(s, ref) && ref.seated && ref.n == (uint64_t)i) { undo(); snprintf(out, n, "get out of it first"); return false; }
        if (const char* why = SendCheck(s, player, i)) { undo(); snprintf(out, n, "not removed: %s", why); return false; }
        uintptr_t mp = Mach(s, (uint64_t)i);
        std::string nm = Name(mp);
        int r = SendBackGame(s, &g, nullptr);
        if (r == -2) { snprintf(out, n, "asked the host to send it back (only the host can remove machines)"); return false; }
        if (r < 0) { undo(); snprintf(out, n, "the game would not take it off the site"); return false; }
        Log("kit: %s (%s) sent back to be removed", nm.c_str(), row);
        still = OnSite(s, nm);
        if (still) Log("kit: %s stayed on the site after Remove: the game keeps the site's own machines (only no longer yours)", nm.c_str());
        else { g_rm.on = true; g_rm.name = nm; g_rm.row = row; g_rm.until = Tick(s) + 60 * 3; }   // back in a moment?
    }
    bool gone = Unown(s, row);
    if (i < 0 && !gone) { snprintf(out, n, "none on the site and not yours"); return false; }
    snprintf(out, n, i < 0 ? "no longer yours (off the board)" :
                     still ? "no longer yours, but it stays: the game keeps the machines a site starts with" :
                             "removed: off the site and no longer yours");
    Log("kit: %s is no longer yours (removed with the spawner)", row);
    return true;
}
// ---- several of a kind (kSeveral)
using RefuseFn = const char* (*)(uintptr_t site, int player, const GStr* row);
using VehiclesFn = int (*)(uintptr_t site);
using FeeFn = double (*)(uintptr_t site, const GStr* row);
using ChargeFn = void (*)(uintptr_t site, double fee, const GStr* row);
using MakeFn = int (*)(uintptr_t site, const GStr* row);
using GiveFn = void (*)(uintptr_t site, uint64_t machine, int player);
using SendOneFn = int (*)(uintptr_t site, int machine, void* why);
RefuseFn Refuse = nullptr; VehiclesFn Vehicles = nullptr; FeeFn Fee = nullptr; ChargeFn Charge = nullptr;
MakeFn Make = nullptr; GiveFn Give = nullptr; SendOneFn SendOne = nullptr; RowOfFn RowOf = nullptr;
int g_maxVehicles = 0;
uint32_t g_recovery = 0;                                  // the site's recovery fee, 0: not known
bool SeveralOk() { return g_maxVehicles > 0; }
void InitSeveral(const Build& b) {
    g_maxVehicles = 0; g_recovery = 0;
    const Several* v = SevOf(&b);
    if (!v) return;
    // Check both return paths, not just the list access in the prologue.
    const bool rowsOk = &b == &kC0b4 ? Is(0xCE71A7, "498b81c83501004a8b04d8488b00") && Is(0xCE71CE, "498b81c83501004a8b04d8488b4078") :
                        &b == &k778e ? Is(0xCCE787, "498b81881801004a8b04d8488b00") && Is(0xCCE7AE, "498b81881801004a8b04d8488b4078") :
                        &b == &kB9b1 ? Is(0xCD6D27, "498b81081801004a8b04d8488b00") && Is(0xCD6D4E, "498b81081801004a8b04d8488b4078") :
                        &b == &kD928 ? Is(0xC689E7, "498b81381801004a8b04d8488b00") && Is(0xC68A0E, "498b81381801004a8b04d8488b4078") : true;
    if (!rowsOk || !Is(v->refuse, v->hRefuse) || !Is(v->count, v->hCount) || !Is(v->fee, v->hFee) || !Is(v->charge, v->hCharge) ||
        !Is(v->make, v->hMake) || !Is(v->give, v->hGive) || !Is(v->sendOne, v->hSendOne) ||
        !Is(b.rowof, v->hRowOf) || !StrDtor || !SendCheck) {
        Log("kit: the game's paid deliveries are not what was expected");
        return;
    }
    Refuse = (RefuseFn)(g_ib + v->refuse); Vehicles = (VehiclesFn)(g_ib + v->count); Fee = (FeeFn)(g_ib + v->fee);
    Charge = (ChargeFn)(g_ib + v->charge); Make = (MakeFn)(g_ib + v->make); Give = (GiveFn)(g_ib + v->give);
    SendOne = (SendOneFn)(g_ib + v->sendOne); RowOf = (RowOfFn)(g_ib + b.rowof);
    g_maxVehicles = v->max;
    if (Is(v->recovery, v->hRecovery)) memcpy(&g_recovery, g_ib + v->recovery + 4, 4);
    else Log("kit: the game's recovery fee is not what was expected: no delivery near you when the station is full");
}
// a machine this just made and found no room for goes off the site again. The game's send-back bills a recovery when
// the machine is far from the station, but not when the site's fee is 0, so it is 0 for this one call
int SendBackFree(uintptr_t s, int k) {
    if (!g_recovery) return SendOne(s, k, nullptr);
    float* fee = (float*)(s + g_recovery);
    const float was = *fee;
    *fee = 0;
    int r = -1;
    __try { r = SendOne(s, k, nullptr); } __finally { *fee = was; }
    return r;
}
// a string the game writes its reason in; its long text is the game's own allocation
struct Reason {
    NStr s{};
    Reason() { s.p = s.buf; }
    ~Reason() { if (s.p != s.buf && StrDtor) StrDtor((uintptr_t)&s); }
    Reason(const Reason&) = delete; Reason& operator=(const Reason&) = delete;
    void Get(char* out, size_t n, const char* other) const {
        if (s.p && s.n && s.n < 400) snprintf(out, n, "%.*s", (int)s.n, s.p); else snprintf(out, n, "%s", other);
    }
};
bool IsMineNow(uintptr_t s, uint64_t i) {                 // the owner byte: 0 the site's, else the player + 1
    const auto ow = At<const uint8_t*>(s + B->owner);
    return ow && i < Len(s + B->owner, 1) && ow[i] == uint8_t(At<int>(s + B->player) + 1);
}
bool MatchesRow(uintptr_t s, uint64_t i, const char* row) {
    const GStr r = RowName(RowOf(s, i));
    return r.p && r.n == strlen(row) && !memcmp(r.p, row, r.n);
}
// put down beside the forward station nearest you
bool PutAtStation(uintptr_t s, uint64_t i, const Ref& ref) {
    if (!Station || !Beside || NotMine(s, i)) return false;
    alignas(32) double pos[4] = { ref.x, 0, ref.z, 0 };
    const uintptr_t st = Station(s, pos, 0);
    if (!st) return false;
    Footprint f{}; float x = 0, z = 0, yaw = 0;
    if (!GetFoot(s, i, f) || !Beside(s, st, &f, &x, &z, &yaw, 1)) return false;
    float p[3] = { x, z, yaw };
    return Put(s, i, 0, p, 1);
}
// One more of a row, by the game's rules: 1 it is here (or asked of the host), -1 out says why not.
int DeliverBody(uintptr_t s, const char* row, bool station, char* out, size_t n) {
    const NStr r = [&] { NStr t{}; t.p = row; t.n = strlen(row); return t; }();
    const GStr g{ row, strlen(row) };
    Ref ref;
    if (!GetRef(s, ref)) { snprintf(out, n, "nobody to bring it to"); return -1; }
    if (station && Station) {
        alignas(32) double at[4] = { ref.x, 0, ref.z, 0 };
        if (!Station(s, at, 0)) { snprintf(out, n, "this site has no forward station (use Bring to me)"); return -1; }
    }
    const int player = At<int>(s + B->player);
    const double fee = Fee(s, &g);
    int k = -1;
    const char* fallback = nullptr;
    bool atStation = false;
    bool ownSteps = ref.seated;
    if (!ref.seated) {
        const uint32_t rva = net::SpawnBesideRva();
        if (!rva) { snprintf(out, n, "the game's delivery was not found on this build"); return -1; }
        // The game tries the forward station first even for "Bring to me" on foot (public 27535554 and staging4).
        // Its other flag is dirtbike-only. Keep the game's paid order, then move only its new local slot.
        const bool nearPlayer = !station && !net::Online(s);
        std::vector<uint8_t> occupied;
        if (nearPlayer) {
            occupied.resize(Count(s));
            for (size_t i = 0; i < occupied.size(); ++i) occupied[i] = Mach(s, i) != 0;
        }
        Reason why;
        k = ((NativeBesideFn)(g_ib + rva))(s, &r, &why.s, 0);
        if (k == -2) { snprintf(out, n, "asked the host for it"); return 1; }
        if (k < 0) {
            // On foot the game also refuses when there is no free ground beside the forward station, however much
            // there is around you. When its rules have nothing against the order, it is made and put near you here.
            why.Get(out, n, "the game would not deliver it");
            if (!nearPlayer || !g_recovery || Refuse(s, player, &g)) return -1;
            Log("kit: %s: the game's order was refused (%s), trying near you", row, out);
            ownSteps = true;
        } else if (nearPlayer) {
            float x = 0, z = 0;
            alignas(32) double at[4] = {};             // the getter writes four
            const bool close = Mach(s, k) && SafeCentre(Mach(s, k), at) && std::hypot(at[0] - ref.x, at[2] - ref.z) <= kNearYou;
            if (close) { x = float(at[0]); z = float(at[2]); }
            else if ((size_t(k) < occupied.size() && occupied[k]) || !Mach(s, k) || !IsMineNow(s, k) || !MatchesRow(s, k, row))
                fallback = "new machine unconfirmed, left at delivery spot";
            else if (!PutNear(s, k, ref, x, z))
                fallback = "no clear spot nearby, left at delivery spot";
            Log("kit: bring %s slot %d near (%.1f, %.1f): %s (%.1f, %.1f)", row, k, ref.x, ref.z,
                fallback ? fallback : close ? "already there" : "put down", x, z);
        } else if (!station) {                            // online the game's own spot stays: say where it is
            alignas(32) double at[4] = {};             // the getter writes four
            if (Mach(s, k) && SafeCentre(Mach(s, k), at) && std::hypot(at[0] - ref.x, at[2] - ref.z) > kNearYou)
                fallback = "delivered at the station";
        }
    }
    if (ownSteps) {
        // from a seat the game only says "step out of the seat first": its own steps, put down beside your machine
        if (net::Online(s)) { snprintf(out, n, "get out of the machine first"); return -1; }
        if (const char* no = Refuse(s, player, &g)) { snprintf(out, n, "%s", no); return -1; }
        k = Make(s, &g);
        if (k < 0 || !Mach(s, k)) { snprintf(out, n, "this machine cannot be spawned"); return -1; }
        float ox = 0, oz = 0;
        // Remember which placement succeeded, including a fallback in either direction.
        if (station) atStation = PutAtStation(s, k, ref);
        const bool nearby = !atStation && PutNear(s, k, ref, ox, oz);
        if (!station && !nearby) atStation = PutAtStation(s, k, ref);
        Give(s, (uint64_t)k, player);
        if (!atStation && !nearby) {                                      // no ground for it: off the site again, nothing charged
            if (SendBackFree(s, k) >= 0) {
                snprintf(out, n, "no flat, clear ground for it %s", ref.seated ? "beside your machine" : "near you");
                return -1;
            }
            fallback = "no clear spot nearby, left where it was made"; // the game keeps it: yours, for its price
        }
        Charge(s, fee, &g);
    }
    if (station && !ref.seated) atStation = Mach(s, k) && PutAtStation(s, k, ref);
    char cost[32] = "";
    if (fee > 0) snprintf(cost, sizeof cost, " \xC2\xB7 $%.0f", fee);
    const char* placed = atStation
        ? (station ? "waiting at the station" : "no clear spot nearby, delivered at the station")
        : (station ? "no room at the station, beside you" : "delivered beside you");
    snprintf(out, n, "%s%s", fallback ? fallback : placed, cost);
    Log("kit: %s delivered as machine %d (%s)%s, $%.2f, %d of %d vehicles", row, k, Mach(s, k) ? Name(Mach(s, k)).c_str() : "-",
        atStation ? " to the station" : "", fee, Vehicles(s), g_maxVehicles);
    return 1;
}
// yours of the row nearest you that the game would send back; -1 none (out: why)
int NearestOf(uintptr_t s, const char* row, char* out, size_t n) {
    Ref ref; const bool here = GetRef(s, ref);
    const int player = At<int>(s + B->player);
    int best = -1; double bestAt = 1e30; const char* no = nullptr; bool inIt = false;
    for (uint64_t i = 0, c = Count(s); i < c; i++) {
        const uintptr_t m = Mach(s, i);
        if (!m) continue;
        if (!IsMineNow(s, i) || !MatchesRow(s, i, row)) continue;
        if (here && ref.seated && ref.n == i) { inIt = true; continue; }
        if (const char* w = SendCheck(s, player, (int)i)) { no = w; continue; }
        alignas(32) double c4[4] = {};
        const double d = here && SafeCentre(m, c4) ? std::hypot(c4[0] - ref.x, c4[2] - ref.z) : 1e29;
        if (best < 0 || d < bestAt) { best = (int)i; bestAt = d; }
    }
    if (best < 0) snprintf(out, n, "%s", no ? no : inIt ? "get out of it first" : "none of yours is on the site");
    return best;
}
bool SendNearest(uintptr_t s, const char* row, char* out, size_t n) {
    const int i = NearestOf(s, row, out, n);
    if (i < 0) return false;
    const std::string nm = Name(Mach(s, i));
    Reason why;
    const int r = SendOne(s, i, &why.s);
    if (r == -2) { snprintf(out, n, "asked the host to send it back"); return true; }
    if (r < 0) { why.Get(out, n, "the game would not send it back"); return false; }
    snprintf(out, n, "the nearest one is sent back");
    Log("kit: %s (%s), machine %d, sent back", nm.c_str(), row, i);
    return true;
}
// Remove: the nearest one goes back; the row leaves the board with your last one
bool RemoveNearest(uintptr_t s, const char* row, char* out, size_t n) {
    char why[128] = "", other[128];
    const bool sent = SendNearest(s, row, why, sizeof why);
    if (sent && !net::IsHost(s)) { snprintf(out, n, "%s", why); return true; }
    if (NearestOf(s, row, other, sizeof other) >= 0 || (!sent && strcmp(why, "none of yours is on the site"))) {
        snprintf(out, n, "%s", why); return sent;
    }
    const bool gone = SetFind && IsOwned(s, row) && Unown(s, row);
    if (!sent && !gone) { snprintf(out, n, "none on the site and not yours"); return false; }
    snprintf(out, n, sent ? "removed: off the site and no longer yours" : "no longer yours (off the board)");
    return true;
}
bool LimitBody(uintptr_t s, int* count, int* max, double* fee) {
    *count = Vehicles(s); *max = g_maxVehicles; *fee = 0;
    const uint8_t* rows = nullptr; uint32_t stock = 0;
    const uint32_t c = kit::bring::Catalog(&rows, &stock);
    for (uint32_t k = 0; rows && k < c && k < stock; k++) {   // a dirt bike is free: the first row that costs something
        const char* id = *(const char* const*)(rows + k * 0x20);
        if (!id || *(const uint16_t*)(rows + k * 0x20 + 0x18) != 0x100) continue;
        const GStr g{ id, strlen(id) };
        if ((*fee = Fee(s, &g)) > 0) break;
    }
    return true;
}
// the display name of a catalog row ("compactor" -> "Single drum roller")
std::string DisplayOf(const std::string& row) {
    const uint8_t* rows = nullptr; uint32_t stock = 0;
    uint32_t c = kit::bring::Catalog(&rows, &stock);
    for (uint32_t k = 0; rows && k < c; k++) {
        const char* nm = *(const char* const*)(rows + k * 0x20);
        const char* d = *(const char* const*)(rows + k * 0x20 + 8);
        if (nm && d && row == nm) return d;
    }
    return row;
}
void RemoveCheckBody(uintptr_t s) {
    if (!g_rm.on) return;
    if (!OnSite(s, g_rm.name)) {
        if ((int32_t)(Tick(s) - g_rm.until) > 0) { Log("kit: %s is off the site", g_rm.name.c_str()); g_rm.on = false; }
        return;
    }
    g_rm.on = false;                                      // back on the site: the game put the site's own back
    std::string d = DisplayOf(g_rm.row);
    char t[160];
    snprintf(t, sizeof t, "%s stays: the game keeps the machines a site starts with (it is no longer yours)", d.c_str());
    ml::Toast(t);
    Log("kit: %s stayed on the site after Remove: the game keeps the site's own machines (only no longer yours)", g_rm.row.c_str());
}
}  // namespace kbr

bool kit::bring::Several() { return kbr::g_ok && kbr::SeveralOk(); }
int kit::bring::Deliver(std::uintptr_t site, const char* row, bool station, char* out, std::size_t n) {
    snprintf(out, n, "the delivery failed");
    if (!Several() || !site || !row) return -1;
    __try { return kbr::DeliverBody(site, row, station, out, n); } __except (EXCEPTION_EXECUTE_HANDLER) { kbr::Log("kit: the delivery of %s failed", row); return -1; }
}
bool kit::bring::Limit(std::uintptr_t site, int* count, int* max, double* fee) {
    if (!Several() || !site) return false;
    __try { return kbr::LimitBody(site, count, max, fee); } __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
}
bool kit::bring::SendBack(std::uintptr_t site, const char* row, char* out, std::size_t n) {
    snprintf(out, n, "send back is not available in this game build");
    if (!kbr::g_ok || !site || !row || !kbr::SendBackGame) return false;
    __try { return kbr::SeveralOk() ? kbr::SendNearest(site, row, out, n) : kbr::SendBackBody(site, row, out, n); } __except (EXCEPTION_EXECUTE_HANDLER) { snprintf(out, n, "send back failed"); return false; }
}

int kit::bring::Restation(std::uintptr_t site, const char* row, const char* cls, int kind, char* out, std::size_t n) {
    if (!kbr::g_ok || !site || !row || !kbr::SendBackGame) return 0;
    __try { return kbr::RestationBody(site, row, cls, kind, out, n); } __except (EXCEPTION_EXECUTE_HANDLER) { return 0; }
}
int kit::bring::Another(std::uintptr_t site, const char* row, const char* cls, char* made, std::size_t mn, char* out, std::size_t n) {
    if (!kbr::g_ok || !site || !row) return 0;
    __try { return kbr::AnotherBody(site, row, cls, made, mn, out, n); } __except (EXCEPTION_EXECUTE_HANDLER) { snprintf(out, n, "spawning another one failed"); return -1; }
}
int kit::bring::Seated(std::uintptr_t site, const char* row, const char* cls, int kind, char* made, std::size_t mn, char* out, std::size_t n) {
    if (!kbr::g_ok || !site || !row) return 0;
    __try { return kbr::SeatedBody(site, row, cls, kind, made, mn, out, n); } __except (EXCEPTION_EXECUTE_HANDLER) { snprintf(out, n, "bringing it failed"); return -1; }
}
bool kit::bring::Own(std::uintptr_t site, const char* row) {
    if (!kbr::g_ok || !site || !row || !kbr::OwnGame) return false;
    __try { return kbr::OwnBody(site, row); } __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
}
void kit::bring::Claim(std::uintptr_t site, std::uint64_t from, std::uint64_t to) {
    if (!kbr::g_ok || !site) return;
    __try { for (std::uint64_t i = from; i < to; i++) kbr::Claim(site, i); } __except (EXCEPTION_EXECUTE_HANDLER) {}
}
bool kit::bring::ClaimRow(std::uintptr_t site, const char* row) {
    if (!kbr::g_ok || !site || !row) return false;
    __try { std::uint64_t k = kbr::FindOwned(site, row); return k != UINT64_MAX && kbr::Claim(site, k); } __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
}
bool kit::bring::Disown(std::uintptr_t site, const char* row) {
    if (!kbr::g_ok || !site || !row || !kbr::SetFind) return false;
    __try { return kbr::Unown(site, row); } __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
}
bool kit::bring::Owned(std::uintptr_t site, const char* row) {
    if (!kbr::g_ok || !site || !row || !kbr::SetFind) return false;
    __try { return kbr::IsOwned(site, row); } __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
}
bool kit::bring::Remove(std::uintptr_t site, const char* row, char* out, std::size_t n) {
    snprintf(out, n, "remove is not available in this game build");
    if (!kbr::g_ok || !site || !row || !kbr::SendBackGame || !kbr::OwnGame) return false;
    __try { return kbr::SeveralOk() ? kbr::RemoveNearest(site, row, out, n) : kbr::RemoveBody(site, row, out, n); } __except (EXCEPTION_EXECUTE_HANDLER) { snprintf(out, n, "remove failed"); return false; }
}
std::uint64_t kit::bring::Machines(std::uintptr_t site) {
    if (!kbr::g_ok || !site) return UINT64_MAX;
    __try { return kbr::Count(site); } __except (EXCEPTION_EXECUTE_HANDLER) { return UINT64_MAX; }
}
namespace kbr {
bool NamesBody(uintptr_t s, char* out, size_t n) {
    size_t at = 0; out[0] = 0;
    for (uint64_t i = 0, c = Count(s); i < c; i++) {
        uintptr_t m = Mach(s, i); char nb[64];
        if (!m || !SafeName(m, nb, sizeof nb)) continue;
        int w = snprintf(out + at, n - at, "%s\n", nb);
        if (w < 0 || (size_t)w >= n - at) return false;
        at += (size_t)w;
    }
    return true;
}
}
bool kit::bring::Names(std::uintptr_t site, char* out, std::size_t n) {
    if (!kbr::g_ok || !site || !out || n < 2) return false;
    __try { return kbr::NamesBody(site, out, n); } __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
}
bool kit::bring::OnFoot(std::uintptr_t site) {
    if (!kbr::g_ok || !site) return false;
    __try { return kbr::OnFoot(site); } __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
}
void kit::bring::Nothing(std::uintptr_t site, const char* row, const char* cls, int kind, char* out, std::size_t n) {
    snprintf(out, n, "the game did not send it (its note at the top says why)");
    if (!kbr::g_ok || !site || !row) return;
    __try { kbr::NothingBody(site, row, cls, kind, out, n); } __except (EXCEPTION_EXECUTE_HANDLER) {}
}

extern "C" uint32_t KitBeforeOrder(std::uintptr_t site, const char* row, uint32_t flags) {
    if (!kbr::g_ok || !site || !row) return flags;
    __try { return kbr::BeforeOrderBody(site, row, flags); } __except (EXCEPTION_EXECUTE_HANDLER) { return flags; }
}


namespace kbr {
// the station's order (the kit's F6 menu calls it the same way): (site, request) with the row's name at +0x00 (pointer,
// length), a second string at +0x20 (empty), +0x40 1 = bring, +0x42 1 = to the station; on its way here and now
using GameOrderFn = void (*)(uintptr_t site, void* req);
using CatalogFn = void* (*)(void* out);                  // -> { rows, count }: the station's catalog (stock rows, then the mods')
GameOrderFn GameOrder = nullptr; CatalogFn CatalogGame = nullptr;
uint32_t g_catStock = 0;
bool InitWith(uint8_t* ib, uint8_t* flag, kit::bring::LogFn log, const Build& b) {
    Log = log ? log : NoLog;
    g_ib = ib; B = &b;
    g_flag = flag ? flag : &g_noFlag;
    Foot = (FootFn)(ib + b.foot); Ring = (RingFn)(ib + b.ring); Put = (PutFn)(ib + b.put);
    Spawn = (SpawnFn)(ib + b.spawn); Centre = Is(b.centre, b.hCentre) ? (CentreFn)(ib + b.centre) : nullptr; Rot = (RotFn)(ib + b.rot);
    Free = (FreeFn)(ib + b.free);
    auto opt = [](uint32_t rva, const char* hex) { return !rva || Is(rva, hex); };   // a check this build does not have
    if (Is(b.findmine, b.hFindMine) && Is(b.sendback, b.hSendBack) && Is(b.sendcheck, b.hSendCheck)) {
        FindMine = (FindMineFn)(ib + b.findmine); SendCheck = (SendCheckFn)(ib + b.sendcheck);
        SendBackGame = (SendBackFn)(ib + b.sendback);
    } else Log("kit: the game's send-back is not what was expected: the spawner cannot send machines back");
    if (Is(b.own, b.hOwn) && Is(b.setfind, b.hSetFind) && Is(b.unlink, b.hUnlink) && Is(b.strdtor, b.hStrDtor) &&
        opt(b.ownSetAt, b.hOwnSet) && opt(b.ownCountAt, b.hOwnCount)) {   // the set at site+owned, its count at +0x28
        OwnGame = (OwnFn)(ib + b.own); SetFind = (SetFindFn)(ib + b.setfind);
        Unlink = (UnlinkFn)(ib + b.unlink); StrDtor = (StrDtorFn)(ib + b.strdtor);
    } else
        Log("kit: the game's owned list is not what was expected: the spawner cannot make machines yours or remove them");
    InsertLocal = nullptr;
    if (const Staging3* s3 = S3Of(&b))
        if (SetFind && FindMine && Is(s3->ownSite, s3->hOwnSite) &&
            Is(s3->insert,"4157415641554154555756534883ec28488b7110"))
            InsertLocal = reinterpret_cast<InsertRow>(ib+s3->insert);
    if (&b == &kC0b4 && SetFind && FindMine &&
        Is(0xCEC0E3, "b940000000e8237df800") && Is(0x1C73E10, "534883ec20b8010000004885c9480f45") &&
        Is(0xCEC140, "498d95b0fb00004989c04889442438e83c62faff") && Is(0xC92390, "415641554154555756534883ec304c8b6a10") &&
        Is(0xCEC187, "e85479f700498385d8fb000001") && Is(0x1C63AE0, "84c94c8942084889d148c74210000000"))
        InsertLocal = InsertLocal4;
    if (&b == &k778e && SetFind && FindMine &&
        Is(0xD604B4, "b9400000004c8bb658e00000e80b70f300") && Is(0x1C974D0, "534883ec20b8010000004885c9480f45") &&
        Is(0xD60510, "4c89f249895c2428") && Is(0xD5FD80, "415641554154555756534883ec304c8b6a10") &&
        Is(0xD60560, "e8fb6ef2004983462801") && Is(0x1C87460, "84c94c8942084889d148c74210000000"))
        InsertLocal = InsertLocal4;
    if (&b == &kB9b1 && SetFind && FindMine &&
        Is(0xD66234, "b9400000004c8bb6d8df0000e82ba1f100") && Is(0x1C80370, "534883ec20b8010000004885c9480f45") &&
        Is(0xD66290, "4c89f249895c2428") && Is(0xD65B00, "415641554154555756534883ec304c8b6a10") &&
        Is(0xD662E0, "e83ba3f0004983462801") && Is(0x1C70620, "84c94c8942084889d148c74210000000"))
        InsertLocal = InsertLocal4;
    if (&b == &kD928 && SetFind && FindMine &&
        Is(0xCF1D9F, "b9400000004c8bae18e00000e8302fe300") && Is(0x1B24CE0, "534883ec20b8010000004885c9480f45") &&
        Is(0xCF1E03, "4c89ea4989c04889442438e8edf8ffff") && Is(0xCF1700, "415641554154555756534883ec304c8b6a10") &&
        Is(0xCF1E40, "e8eb9be2004983452801") && Is(0x1B1BA30, "84c94c8942084889d148c74210000000"))
        InsertLocal = InsertLocal4;
    if (Staging4(&b) && !InsertLocal)
        Log("kit: staging4 local station insertion not verified, skipping local registration");
    InitSeveral(b);
    Room = Is(b.room, b.hRoom) ? (RoomFn)(ib + b.room) : nullptr;
    // the routines must be what this was written against
    bool ok = Is(b.foot, b.hFoot) && Is(b.ring, b.hRing) && Is(b.put, b.hPut) && Is(b.spawn, b.hSpawn) &&
              Is(b.centre, b.hCentre) && Is(b.rot, b.hRot) && Is(b.free, b.hFree);
    g_ok = ok;
    FootMode = Is(b.footmode, b.hFootMode) ? (FootModeFn)(ib + b.footmode) : nullptr;
    if (!FootMode) Log("kit: the game's on-foot test is not what was expected: the control mode is read instead");
    if (ok && Is(b.station, b.hStation) && Is(b.beside, b.hBeside) && Is(b.pickA, "e8") && Is(b.pickB, "e8")) {
        Station = (StationFn)(ib + b.station); Beside = (BesideFn)(ib + b.beside);
    } else Log("kit: the game's forward-station place picker is not what was expected: \"At the station\" leaves yours where it is");
    PlaceAt = (PlaceAtFn)(ib + b.placeat); Ground = (GroundFn)(ib + b.ground);
    g_cmdOk = ok && Is(b.placeat, b.hPlaceAt) && Is(b.ground, b.hGround);
    GameOrder = Is(b.gameOrder, b.hOrder) ? (GameOrderFn)(ib + b.gameOrder) : nullptr;
    // the catalog: built once by the game (its stock rows, then one per mod item); the stock rows' size is the
    // mov r8d, <bytes> at catStockAt
    if (Is(b.catalog, b.hCatalog) && Is(b.catStockAt, b.hCatStock)) {
        CatalogGame = (CatalogFn)(ib + b.catalog);
        g_catStock = *(const uint32_t*)(ib + b.catStockAt + 2) / 0x20;
    }
    {
        char exe[MAX_PATH] = ""; GetModuleFileNameA(nullptr, exe, MAX_PATH);
        std::string d = exe; d = d.substr(0, d.find_last_of("\\/") + 1);
        g_cmdPath = d + "mods\\kit_cmd.txt";
    }
    return ok;
}
}  // namespace kbr

// PlayerPos and VehicleForward are available even when the player leaves F10 off.
bool kit::bring::InitPosition(std::uint8_t* ib, const char* id) {
    kbr::g_ib = ib;
    kbr::poseSlot = 0;
    for (auto* b : kbr::kLightBuilds) {
        if (strcmp(id, b->id)) continue;
        // The game's call with a 32-byte aligned result in rcx and the machine in rdx.
        if (b == &kbr::k8bc7 && kbr::Is(0xD198FB, "4883e3e04889fa4889c5488b074889d9ff90f8000000")) kbr::poseSlot = 31;
        if (b == &kbr::kD928 && kbr::Is(0xC393DB, "4883e3e04889fa4889c5488b074889d9ff9000010000")) kbr::poseSlot = 32;
        if (!kbr::Is(b->centre, b->hCentre)) return false;
        // FigurePos needs the build even if the spawner never calls InitLight.
        kbr::B = b;
        kbr::Centre = (kbr::CentreFn)(ib + b->centre);
        return true;
    }
    return false;
}
bool kit::bring::InitLight(std::uint8_t* ib, const char* id, LogFn log) {
    const kbr::Build* bd = nullptr;
    for (const kbr::Build* x : kbr::kLightBuilds) if (id && !strcmp(id, x->id)) bd = x;
    if (!bd) return false;
    bool ok = kbr::InitWith(ib, nullptr, log, *bd);
    kbr::g_lightBuild = ok;
    kbr::Log("kit: the spawner's bring, send back and remove on game %s: %s (order %s, catalog %s with %u stock rows, send back %s, owned list %s)",
             id, ok ? "on" : "OFF", kbr::GameOrder ? "yes" : "no", kbr::CatalogGame ? "yes" : "no", kbr::g_catStock,
             kbr::SendBackGame ? "yes" : "no", kbr::OwnGame ? "yes" : "no");
    if (kbr::SevOf(bd)) {
        kbr::Log("kit: several of a kind, the game's limit and delivery prices: %s", kbr::SeveralOk() ? "yes" : "NO, the spawner stays off");
        ok = ok && kbr::SeveralOk();                      // never fall back to free copies past the game's limit
    }
    return ok && kbr::GameOrder && kbr::CatalogGame;
}
bool kit::bring::Order(std::uintptr_t site, const char* row, std::uint32_t flags) {
    if (!kbr::GameOrder || !site || !row) return false;
    __try {
        flags = KitBeforeOrder(site, row, flags);         // seated / on foot: as the kit's F6 menu did
        alignas(16) std::uint8_t req[0x50] = {};
        *(const char**)(req + 0x00) = row; *(std::uint64_t*)(req + 0x08) = strlen(row);
        *(std::uint8_t**)(req + 0x20) = req + 0x30;       // the empty second string
        *(std::uint32_t*)(req + 0x40) = flags;
        // Staging3 can also request a specific existing machine. Zero means
        // machine 0, while a catalog order leaves this selection unset.
        if (kbr::S3Of(kbr::B)) *reinterpret_cast<int32_t*>(req + 0x48) = -1;
        kbr::GameOrder(site, req);
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) { kbr::Log("kit: the order of %s failed", row); return false; }
}
std::uint32_t kit::bring::Catalog(const std::uint8_t** rows, std::uint32_t* stock) {
    *rows = nullptr; *stock = 0;
    if (!kbr::CatalogGame) return 0;
    __try {
        struct { const std::uint8_t* p; std::uint64_t n; } span = {};
        kbr::CatalogGame(&span);
        if (!span.p || span.n > 4096) return 0;
        *rows = span.p; *stock = kbr::g_catStock;
        return (std::uint32_t)span.n;
    } __except (EXCEPTION_EXECUTE_HANDLER) { return 0; }
}
bool kit::bring::MachineForward(std::uintptr_t machine, float xyz[3]) {
    if (!machine || !xyz || !kbr::poseSlot) return false;
    kbr::VehiclePose pose = {};
    __try {
        const auto fn = (*(kbr::PoseFn**)machine)[kbr::poseSlot];
        if (!fn || fn(&pose, machine) != &pose) return false;
    } __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
    const float* f = pose.axes[2];                         // local +Z in world coordinates
    const float len = std::sqrt(f[0]*f[0] + f[1]*f[1] + f[2]*f[2]);
    if (!(len > 0.99f && len < 1.01f)) return false;
    for (int i = 0; i < 3; ++i) xyz[i] = f[i] / len;
    return true;
}
bool kit::bring::FigureCentre(std::uintptr_t figure, double xyz[3]) {
    if (!figure) return false;
    alignas(32) double c[4] = {};
    __try { if (!kbr::FigurePos(figure, c)) return false; } __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
    if (!std::isfinite(c[0]) || !std::isfinite(c[1]) || !std::isfinite(c[2])) return false;
    xyz[0] = c[0]; xyz[1] = c[1]; xyz[2] = c[2];
    return true;
}
bool kit::bring::Where(std::uintptr_t site, double& x, double& z, std::uintptr_t& driven) {
    if (!kbr::g_ok || !site) return false;
    __try {
        kbr::Ref r;
        if (!kbr::GetRef(site, r)) return false;
        x = r.x; z = r.z; driven = r.seated ? r.m : 0;
        return true;
    } __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
}
void kit::bring::Tick(std::uintptr_t site) {
    if (!kbr::g_ok || !site) return;
    __try { kbr::TickBody(site); } __except (EXCEPTION_EXECUTE_HANDLER) {}
    __try { kbr::CmdTick(site); } __except (EXCEPTION_EXECUTE_HANDLER) {}
    __try { kbr::SweepBody(site); } __except (EXCEPTION_EXECUTE_HANDLER) {}
    __try { kbr::RemoveCheckBody(site); } __except (EXCEPTION_EXECUTE_HANDLER) { kbr::g_rm.on = false; }
}

// a script's world.move: the machine named `name` put down at (x, z) facing yaw (degrees), through the game's own
// put-down (ground height; what it carries comes along). 1 moved, 0 no such machine, -1 the game would not.
static int MoveToBody(std::uintptr_t site, const char* name, float x, float z, float yawDeg) {
    const std::uint64_t i = kbr::ByName(site, name);       // skips the empty slot a removed machine leaves
    if (i == UINT64_MAX) return 0;
    if (kbr::NotMine(site, i)) return -1;
    float p[3] = { x, z, yawDeg * 0.017453292f };
    bool ok = kbr::Put(site, i, 0, p, 1);
    kbr::Log("kit: %s %s by a script to (%.1f, %.1f)%s", name, ok ? "moved" : "not moved", x, z, ok ? "" : ": the game would not");
    return ok ? 1 : -1;
}
int kit::bring::MoveTo(std::uintptr_t site, const char* name, float x, float z, float yawDeg) {
    if (!kbr::g_ok || !site || !kbr::Put) return -1;
    __try { return MoveToBody(site, name, x, z, yawDeg); }
    __except (EXCEPTION_EXECUTE_HANDLER) { kbr::Log("kit: world.move(\"%s\"): failed", name); return -1; }
}

extern "C" void KitBringFrame(std::uintptr_t site) {
    kit::bring::Tick(site);
}
