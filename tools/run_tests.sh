#!/bin/bash
# Собрать и прогнать проверки из test/ (test_*.c) и сверить перевод:
#     bash tools/run_tests.sh
# На Windows (Git Bash) проверки запускаются как есть, на Linux — через Wine
# (так же их гоняет GitHub при каждом изменении: .github/workflows/tests.yml).
#
# Проверки собираются со всеми файлами src/, КРОМЕ главного окна (main.c и
# его части — список ниже). Так заодно проверяется, что остальные модули от
# главного окна не зависят: если кто-то из них полезет в общее состояние
# Полки (app.h), сборка проверок сломается. Это защита от «спагетти».
set -euo pipefail
cd "$(dirname "$0")/.."

APP_PARTS='main|shelf|shelf_data|actions|menus|input|drag|settings_page|app_update'

if command -v zig >/dev/null 2>&1; then Z=zig; else Z="${PYTHON:-python3} -m ziglang"; fi
case "$(uname -s)" in
    MINGW*|MSYS*|CYGWIN*) RUN=() ;;
    *)  RUN=("${WINE:-wine}")
        command -v "${RUN[0]}" >/dev/null 2>&1 || { echo "Нужен Wine (sudo apt install wine wine64)" >&2; exit 1; } ;;
esac

LIB=()
for f in src/*.c; do
    [[ "$(basename "$f" .c)" =~ ^($APP_PARTS)$ ]] || LIB+=("$f")
done

mkdir -p build/test
$Z rc /nologo /i res /fo build/test/app.res res/app.rc

failed=0

# Перевод: у каждой надписи есть английская пара, вставки сходятся (tools/check_lang.py).
PY="${PYTHON:-python3}"
command -v "$PY" >/dev/null 2>&1 || PY=python
echo "== перевод"
if command -v "$PY" >/dev/null 2>&1; then
    "$PY" tools/check_lang.py | sed 's/^/   /' || failed=1
else
    echo "   пропущено: нет Python (на GitHub эта проверка идёт всегда)"
fi

for t in test/test_*.c; do
    name=$(basename "$t" .c)
    echo "== $name"
    $Z cc -target x86_64-windows-gnu -std=c11 -O1 -fstack-protector-strong -Wall -Wextra -DUNICODE -D_UNICODE \
        -o "build/test/$name.exe" "$t" "${LIB[@]}" build/test/app.res \
        -lshell32 -lshlwapi -lole32 -luuid -lcomctl32 -lcomdlg32 -lwindowscodecs -ladvapi32 -lgdi32 -luser32 -lkernel32
    out=$("${RUN[@]}" "build/test/$name.exe" 2>&1 | tr -d '\r') || true
    echo "$out" | grep -E '^FAIL' || true
    pass=$(echo "$out" | grep -c '^PASS' || true)
    fail=$(echo "$out" | grep -c '^FAIL' || true)
    echo "   прошло: $pass, не прошло: $fail"
    [ "$fail" -eq 0 ] && [ "$pass" -gt 0 ] || failed=1
done

if [ "$failed" -ne 0 ]; then
    echo "ЕСТЬ ОШИБКИ" >&2
    exit 1
fi
echo "Все проверки прошли."
