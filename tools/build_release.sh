#!/bin/bash
# Сборка Polka.exe для выпуска (её запускает GitHub, см. .github/workflows/release.yml).
# То же, что build.bat, только на Linux и с номером версии из тега:
#     bash tools/build_release.sh 1.3.0
set -euo pipefail
VERSION="${1:?укажи версию, например 1.3.0}"
# Только цифры и точки: номер идёт прямо в код программы, лишние знаки туда не пустим.
if ! [[ "$VERSION" =~ ^[0-9]+(\.[0-9]+){1,3}$ ]]; then
    echo "Странная версия: '$VERSION'. Нужно вроде 1.3.0" >&2
    exit 1
fi
Z="${PYTHON:-python3} -m ziglang"
mkdir -p build
# Тот же номер — в «Свойства» файла: 1.3.2 → 1,3,2,0.
IFS=. read -r V1 V2 V3 V4 <<< "$VERSION"
RC_VERSION="${V1:-0},${V2:-0},${V3:-0},${V4:-0}"
$Z rc /nologo /i res /d "POLKA_RC_VERSION=$RC_VERSION" /d "POLKA_RC_TEXT=\"$VERSION\"" /fo build/app.res res/app.rc
$Z cc -target x86_64-windows-gnu -std=c11 -O2 -s -fstack-protector-strong -Wall -Wextra \
  -DUNICODE -D_UNICODE -municode "-DPOLKA_VERSION_STR=\"$VERSION\"" \
  -o build/Polka.exe src/*.c \
  build/app.res -Wl,--subsystem,windows \
  -lshell32 -lshlwapi -lole32 -luuid -lcomctl32 -lcomdlg32 \
  -lwindowscodecs -ladvapi32 -lgdi32 -luser32 -lkernel32
ls -l build/Polka.exe
