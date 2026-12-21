#!/bin/bash
# Сборка Polka.exe для выпуска (её запускает GitHub, см. .github/workflows/release.yml).
# То же, что build.bat, только на Linux и с номером версии из тега:
#     bash tools/build_release.sh 1.3.0
set -euo pipefail
VERSION="${1:?укажи версию, например 1.3.0}"
Z="python3 -m ziglang"
mkdir -p build
$Z rc /nologo /i res /fo build/app.res res/app.rc
$Z cc -target x86_64-windows-gnu -std=c11 -O2 -s -Wall -Wextra \
  -DUNICODE -D_UNICODE -municode "-DPOLKA_VERSION_STR=\"$VERSION\"" \
  -o build/Polka.exe \
  src/main.c src/model.c src/items.c src/steam.c src/picture.c src/classify.c src/desktop.c src/trigger.c \
  src/settings.c src/draw.c src/theme_main.c src/theme_classic.c src/theme_dos.c src/vga_font.c src/calc.c \
  src/winsettings.c src/apps.c src/filesearch.c src/search.c src/update.c src/update_window.c src/smooth.c src/ui.c src/settings_window.c \
  build/app.res -Wl,--subsystem,windows \
  -lwinhttp -lbcrypt -lshell32 -lshlwapi -lole32 -luuid -lcomctl32 -lcomdlg32 -ldwmapi -lmsimg32 \
  -lwindowscodecs -ladvapi32 -lgdi32 -luser32 -lkernel32
ls -l build/Polka.exe
