// Fixture of shared_hook.py: hooks the camera call next to the loader's own camera event and makes the call once,
// with the game's camera function replaced by a stub. Only for a throwaway process: the game's code is overwritten.
#include "modloader.h"
#include <stdlib.h>
#include <string.h>

typedef uint64_t (*CamFn)(uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t, uint64_t);
static const MLApi* ml;
static CamFn g_origA, g_origB;
static char g_order[16];
static int g_n;
static uint64_t g_seen;

static void Note(char c) { if (g_n < 15) g_order[g_n++] = c; }
static void OnCamera(uintptr_t cam) { Note('e'); g_seen = cam; }
static uint64_t HookA(uint64_t a, uint64_t b, uint64_t c, uint64_t d, uint64_t e, uint64_t f, uint64_t g) {
    Note('a'); uint64_t r = g_origA(a, b, c, d, e, f, g); Note('A'); return r;
}
static uint64_t HookB(uint64_t a, uint64_t b, uint64_t c, uint64_t d, uint64_t e, uint64_t f, uint64_t g) {
    Note('b'); uint64_t r = g_origB(a, b, c, d, e, f, g); Note('B'); return r;
}
static uint32_t Env(const char* name) { char t[32] = ""; GetEnvironmentVariableA(name, t, sizeof t); return strtoul(t, 0, 16); }

BOOL WINAPI DllMain(HINSTANCE, DWORD why, LPVOID) {
    if (why != DLL_PROCESS_ATTACH || !(ml = MLBind())) return TRUE;
    const char* me = "shared_hook";
    uint32_t site = Env("HOOK_SITE"), fn = Env("HOOK_FN"), late = Env("HOOK_REFUSED"), lateFn = Env("HOOK_REFUSED_FN");
    void* none = 0;
    int event = ml->Subscribe(me, ML_CAMERA, (void*)&OnCamera);
    int wrong = ml->HookCall(me, site, fn + 16, (void*)&HookA, (void**)&g_origA);
    int a = ml->HookCall(me, site, fn, (void*)&HookA, (void**)&g_origA);
    int b = ml->HookCall(me, site, fn, (void*)&HookB, (void**)&g_origB);
    int refused = ml->HookCall(me, late, lateFn, (void*)&HookA, &none);
    ml->Log(me, "event %d, wrong target %d, hooks %d %d, loader's HUD call %d", event, wrong, a, b, refused);
    if (!a || !b) return TRUE;
    // mov rax, [rsp+38h] (the 7th argument); add rax, r9; ret
    static const uint8_t stub[] = { 0x48, 0x8B, 0x44, 0x24, 0x38, 0x4C, 0x01, 0xC8, 0xC3 };
    DWORD old;
    VirtualProtect(ml->game + fn, sizeof stub, PAGE_EXECUTE_READWRITE, &old);
    memcpy(ml->game + fn, stub, sizeof stub);
    FlushInstructionCache(GetCurrentProcess(), ml->game + fn, sizeof stub);
    uint8_t* at = ml->game + site;
    CamFn call = (CamFn)(at + 5 + *(int32_t*)(at + 1));    // where the game's call goes now
    uint64_t r = call(1, 2, 3, 4, 5, 6, 700);
    ml->Log(me, "order %s, event saw %llu, returned %llu", g_order, (unsigned long long)g_seen, (unsigned long long)r);
    return TRUE;
}
