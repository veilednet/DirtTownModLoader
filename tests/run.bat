@echo off
setlocal
cd /d "%~dp0.."
call tools\vsenv.bat || exit /b 1
if not exist build\v4\version.dll call build.bat
if not exist build\v4\version.dll exit /b 1
cl /nologo /W3 /EHsc /std:c++20 /MT /Fobuild\v4\host.obj /Febuild\v4\host.exe tests\host.cpp || exit /b 1
cl /nologo /W3 /EHsc /std:c++20 /MT /Fobuild\v4\catalog.obj /Febuild\v4\catalog.exe tests\catalog.cpp || exit /b 1
build\v4\catalog.exe || exit /b 1
cl /nologo /O2 /Gy /MT /EHsc /std:c++20 /DNOMINMAX /D_CRT_SECURE_NO_WARNINGS /Fobuild\v4\local_board.obj /Febuild\v4\local_board.exe tests\local_board.cpp /link /OPT:REF || exit /b 1
build\v4\local_board.exe || exit /b 1
cl /nologo /O2 /MT /EHsc /std:c++20 /DNOMINMAX /D_CRT_SECURE_NO_WARNINGS /Fobuild\v4\felled_logs.obj /Febuild\v4\felled_logs.exe tests\felled_logs.cpp /link user32.lib || exit /b 1
build\v4\felled_logs.exe || exit /b 1
python -B tests\checker.py || exit /b 1
python -B tests\integration.py %*
exit /b %errorlevel%
