@echo off
rem Builds wrapper\build\ddraw\Release\ddraw.dll, the language launcher BugsBunny.exe and the test tool deskrun.exe
rem (32-bit), and copies the DLL, the launcher and the default BugsBunnyRevived.ini into game\ (made by
rem python tools\build.py). Needs Visual Studio 2022 with the C++ desktop tools.
setlocal
set "CMAKE=%ProgramFiles%\Microsoft Visual Studio\2022\Community\Common7\IDE\CommonExtensions\Microsoft\CMake\CMake\bin\cmake.exe"
if not exist "%CMAKE%" set CMAKE=cmake
cd /d "%~dp0"
if not exist wrapper\build\CMakeCache.txt (
    "%CMAKE%" -S wrapper -B wrapper\build -A Win32 || exit /b 1
)
"%CMAKE%" --build wrapper\build --config Release -- /m /v:minimal || exit /b 1
if exist game\bin\bugs.exe (
    copy /y wrapper\build\ddraw\Release\ddraw.dll game\bin\ >nul
    copy /y wrapper\build\launcher\Release\BugsBunny.exe game\ >nul
    if not exist game\BugsBunnyRevived.ini copy /y wrapper\BugsBunnyRevived.ini game\ >nul
    echo game\ updated
) else (
    echo game\ not built yet: run python tools\build.py
)
