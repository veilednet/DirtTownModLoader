// world.remove_log's queue: a request never reaches another log or another site. Fake site, no game code.
#include "../src/luau_bridge.cpp"
#undef NDEBUG
#include <cassert>

namespace ml {
bool ListsCounted() { return true; }
std::uint64_t ListOf(std::uintptr_t, std::size_t, std::uintptr_t*) { return 0; }
int MachineCount(std::uintptr_t) { return 0; }
std::uintptr_t Machine(std::uintptr_t, int) { return 0; }
bool MachinePos(std::uintptr_t, double*) { return false; }
}

namespace {
struct Tree { std::int32_t kind; std::uint8_t standing, bare; std::uint32_t body; float at[3]; };
struct Site { Tree* trees; std::uint64_t count; };
int removed = 0; std::uint64_t removedAt = 99;
Site* now = nullptr;
void* Bounds(float* box, std::uintptr_t, std::uint32_t body) {
    for (std::uint64_t i = 0; i < now->count; i++) if (now->trees[i].body == body)
        for (int k = 0; k < 3; k++) { box[k] = now->trees[i].at[k] - 1; box[4 + k] = now->trees[i].at[k] + 1; }
    return box;
}
float Mass(std::uintptr_t, std::uint32_t) { return 100; }
void Remove(std::uintptr_t, std::uint64_t i, std::uint32_t) { removed++; removedAt = i; }
std::uint32_t Rva(void* f) { return (std::uint32_t)((std::uintptr_t)f - (std::uintptr_t)GetModuleHandleW(nullptr)); }
void Quiet(const char*, ...) {}
std::size_t Waiting() { return luau::g_spawns.size(); }
}
int main() {
    using namespace luau;
    Log = Quiet; g_ready = true; g_ib = (decltype(g_ib))GetModuleHandleW(nullptr);
    InitializeCriticalSection(&g_spawnCs); g_spawnCsInit = true;
    g_lf.ok = true; g_lf.trees = 0; g_lf.stride = sizeof(Tree); g_lf.standing = offsetof(Tree, standing); g_lf.bare = offsetof(Tree, bare);
    g_lf.body = offsetof(Tree, body); g_lf.species = 0x100;
    g_lf.boundsFn = Rva((void*)&Bounds); g_lf.massFn = Rva((void*)&Mass); g_lf.removeFn = Rva((void*)&Remove);
    Tree wood[2] = { { 0, 1, 0, 7, { 5, 0, 5 } }, { 0, 0, 0, 7, { 10, 2, 20 } } };       // one stands, one lies
    alignas(16) static std::uint8_t a[0x200] = {}, b[0x200] = {};
    now = (Site*)a; now->trees = wood; now->count = 2;
    auto site = (std::uintptr_t)a, other = (std::uintptr_t)b;
    LogRead r;
    assert(LogById(site, 7, &r) && r.pos[0] == 10 && r.pos[1] == 2 && r.pos[2] == 20 && !LogById(site, 8, &r));
    // the log where it was, rolled a little: goes
    wood[1].at[0] = 12;
    assert(RemoveLogNow(site, "7", 10, 2, 20) == 1 && removed == 1 && removedAt == 1);
    // the same id somewhere else, higher up, or gone: stays
    assert(RemoveLogNow(site, "7", 300, 2, 20) == 0 && RemoveLogNow(site, "7", 12, 40, 20) == 0 && RemoveLogNow(site, "8", 12, 2, 20) == 0);
    assert(removed == 1);
    // another site drops what was asked for on the old one, and keeps loader.spawn
    SetSite(site);
    auto fill = [] { g_spawns.clear(); g_spawns.push_back({ "dozer", false }); for (int m = 1; m <= 4; m++) g_spawns.push_back({ "7", false, m }); };
    fill(); SetSite(site); assert(Waiting() == 5);                                       // the same site: all wait on
    SetSite(other); assert(Waiting() == 1 && g_spawns[0].move == 0 && g_spawns[0].item == "dozer");
    fill(); DropSiteRequests(); assert(Waiting() == 1);                                  // a frame without a site
    puts("Felled log queue checks passed");
}
