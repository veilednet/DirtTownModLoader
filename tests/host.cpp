// Tiny integration host with a distinct unsupported build ID. No game code.
#include <windows.h>
#include <cstdio>
#include "../sdk/modloader.h"

static const char format[] = "mod: loaded\0, this game reads 2\0abc123def456\0" "0.2.0\0abc123def456\0.";
int main() {
    // Keep the build markers in the same read-only block for the detector.
    fwrite(format, 1, sizeof format, stdout);
    wchar_t file[MAX_PATH];
    if (!GetFullPathNameW(L"version.dll", MAX_PATH, file, nullptr)) return 1;
    auto module = LoadLibraryW(file);
    if (!module) return 2;
    auto version = (const char*(*)())GetProcAddress(module, "ModLoaderVersion");
    if (!version || strcmp(version(), "4.1.9")) return 3;
    auto info = (DWORD (WINAPI*)(LPCWSTR, LPDWORD))GetProcAddress(module, "GetFileVersionInfoSizeW");
    DWORD unused = 0;
    if (!info || !info(file, &unused)) return 4;
    auto api = (MLGetApiFn)GetProcAddress(module, "ModLoaderApi");
    if (!api || api(ML_API_VERSION + 1)) return 5;
    if (GetFileAttributesW(L"check-sdk") != INVALID_FILE_ATTRIBUTES) {
        for (int i = 1; i <= 5; ++i) if (!api(i) || !api(i)->Controlled) return 7;
        auto v = MLBind();
        if (!v || v->version != ML_API_VERSION || v->engine || v->luau || !v->Log || !v->Subscribe) return 6;
        float xyz[] = {1, 2, 3};
        if (!v->VehicleForward || v->VehicleForward(0, xyz) || v->VehicleForward(1, xyz) ||
            xyz[0] != 1 || xyz[1] != 2 || xyz[2] != 3) return 8;
    }
    Sleep(130);
    return 0;
}
