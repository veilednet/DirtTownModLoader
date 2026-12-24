@echo off
rem Builds build\v4\version.dll (the Dirt Town Mod Loader) with MSVC.
setlocal
call "%~dp0tools\vsenv.bat" || exit /b 1
cd /d "%~dp0"
rem /Brepro: no build time in the DLL, so the same source and compiler give the same file every time
if not exist build\v4 mkdir build\v4
if not exist build\v4\imgui mkdir build\v4\imgui
set IMGUI=third_party\imgui-1.92.9-docking
set FLAGS=/nologo /Brepro /O2 /MT /EHsc /std:c++20 /DNDEBUG /DNOMINMAX /D_CRT_SECURE_NO_WARNINGS /DWIN32_LEAN_AND_MEAN /DUNICODE /D_UNICODE /I%IMGUI% /DIMGUI_USER_CONFIG="\"../../src/loader_imconfig.h\""
rem Dear ImGui (the game's version, drawn in the game's own context: kit_spawner.cpp); only rebuilt when missing
if not exist build\v4\imgui\imgui_widgets.obj (
  cl %FLAGS% /W1 /c /Fobuild\v4\imgui\ %IMGUI%\imgui.cpp %IMGUI%\imgui_draw.cpp %IMGUI%\imgui_tables.cpp %IMGUI%\imgui_widgets.cpp || (echo BUILD FAILED & exit /b 1)
)
rc /nologo /fo build\v4\version.res src\version.rc || (echo BUILD FAILED & exit /b 1)
ml64 /nologo /c /Fobuild\v4\kit_thunks.obj src\kit_thunks.asm || (echo BUILD FAILED & exit /b 1)
cl %FLAGS% /W3 /Fobuild\v4\ src\loader.cpp src\manifest.cpp src\kit.cpp src\kit_bring.cpp src\kit_light.cpp src\kit_spawner.cpp src\ml_api.cpp src\mod_config.cpp src\mod_dirs.cpp src\official.cpp src\kit_notice.cpp src\luau_bridge.cpp src\inspector.cpp /LD /Fe:build\v4\version.dll ^
  build\v4\kit_thunks.obj build\v4\imgui\imgui.obj build\v4\imgui\imgui_draw.obj build\v4\imgui\imgui_tables.obj build\v4\imgui\imgui_widgets.obj build\v4\version.res /link /Brepro /DEF:src\version.def user32.lib bcrypt.lib
if errorlevel 1 (echo BUILD FAILED & exit /b 1)
echo built build\v4\version.dll
