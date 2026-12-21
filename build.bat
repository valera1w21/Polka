@echo off
rem Build Polka with Zig. No Visual Studio needed.
rem
rem   1. Install Zig once. Open a terminal (Win+X, then "Terminal") and run:
rem          winget install -e --id zig.zig
rem      Or download the Windows zip from https://ziglang.org/download/ and
rem      unpack it next to this file (so that a folder "zig..." with zig.exe
rem      inside it sits beside build.bat).
rem   2. Double-click this file. Result: build\Polka.exe
rem
rem This file is ASCII-only on purpose: cmd.exe garbles other alphabets.

setlocal
cd /d "%~dp0"

rem ---- Find zig.exe: a "zig..." folder next to this file (or one level deeper,
rem      which is what "Extract all" produces), then PATH, then where winget puts it.
set "ZIG="
for /d %%D in (zig*) do (
    if exist "%%D\zig.exe" set "ZIG=%%~fD\zig.exe"
    pushd "%%D"
    for /d %%E in (zig*) do if exist "%%E\zig.exe" set "ZIG=%%~fE\zig.exe"
    popd
)
if not defined ZIG (
    zig version >nul 2>nul
    if not errorlevel 1 set "ZIG=zig"
)
if not defined ZIG call :look_in_winget "%LOCALAPPDATA%\Microsoft\WinGet"
if not defined ZIG call :look_in_winget "%ProgramFiles%\WinGet"

if not defined ZIG (
    echo [build] Zig was not found.
    echo         Install it:   winget install -e --id zig.zig
    echo         then run build.bat again.
    echo         Or unpack the Zig zip from ziglang.org/download into this folder.
    goto failed
)
echo [build] using "%ZIG%"

rem ---- A running program cannot be replaced.
tasklist /FI "IMAGENAME eq Polka.exe" 2>nul | findstr /I /C:"Polka.exe" >nul 2>nul
if not errorlevel 1 (
    echo [build] Polka.exe is running right now, so it cannot be replaced.
    echo         Close it: right click on its icon near the clock, then the last menu item. Run build.bat again.
    goto failed
)

if not exist build mkdir build

echo [build] resources...
"%ZIG%" rc /nologo /i res /fo build\app.res res\app.rc
if errorlevel 1 goto failed

echo [build] program... the first run can take a few minutes, later runs are fast.
"%ZIG%" cc -target x86_64-windows-gnu -std=c11 -O2 -s -Wall -Wextra -DUNICODE -D_UNICODE -municode ^
    -o build\Polka.exe ^
    src\main.c src\model.c src\items.c src\steam.c src\picture.c src\classify.c src\desktop.c src\trigger.c src\settings.c src\draw.c src\theme_main.c src\theme_classic.c src\theme_dos.c src\vga_font.c src\calc.c src\winsettings.c src\apps.c src\filesearch.c src\search.c src\update.c src\update_window.c src\smooth.c src\ui.c src\settings_window.c ^
    build\app.res ^
    -Wl,--subsystem,windows ^
    -lwinhttp -lbcrypt -lshell32 -lshlwapi -lole32 -luuid -lcomctl32 -lcomdlg32 -ldwmapi -lmsimg32 -lwindowscodecs -ladvapi32 -lgdi32 -luser32 -lkernel32
if errorlevel 1 goto failed

echo.
echo [build] done: %~dp0build\Polka.exe
pause
exit /b 0

:failed
echo.
echo [build] FAILED. Nothing outside this folder was changed.
echo         Copy the text above and send it to whoever helps you.
pause
exit /b 1

rem ---- winget keeps Zig in its own folder (passed here as the first argument).
rem      A new program may not see it in PATH until the next sign-in, so look
rem      there directly.
:look_in_winget
set "WINGET_DIR=%~1"
if exist "%WINGET_DIR%\Links\zig.exe" set "ZIG=%WINGET_DIR%\Links\zig.exe"
if defined ZIG exit /b 0
if not exist "%WINGET_DIR%\Packages" exit /b 0
pushd "%WINGET_DIR%\Packages"
for /d %%D in (zig.zig_*) do (
    pushd "%%D"
    for /d %%E in (zig*) do if exist "%%E\zig.exe" set "ZIG=%%~fE\zig.exe"
    popd
)
popd
exit /b 0
