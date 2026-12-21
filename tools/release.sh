#!/bin/bash
# Выпустить новую версию. Номер считать самому не надо:
#
#   bash tools/release.sh patch "Значки"            1.3.1 → 1.3.2   (исправления, мелочи)
#   bash tools/release.sh minor "Окно настроек"     1.3.2 → 1.4.0   (новые возможности)
#   bash tools/release.sh major "Всё по-новому"     1.4.0 → 2.0.0   (большие перемены)
#   bash tools/release.sh 1.5.0 "..."               ровно такой номер
#
# Первая строка описания станет названием выпуска («Полка 1.3.2 — Значки»),
# всё описание — текстом «Что нового» в окне обновления. Дальше GitHub сам
# соберёт Polka.exe, подпишет и выложит — Полки увидят обновление.
set -euo pipefail
KIND="${1:?что выпускаем: patch, minor, major или номер вроде 1.3.2}"
NOTES="${2:?напиши в кавычках, что нового}"
cd "$(dirname "$0")/.."

if grep -q none res/update-key.txt; then
    echo "Сначала создай ключи: tools/make_update_key.bat"; exit 1
fi
if [ -n "$(git status --porcelain)" ]; then
    echo "Есть незакоммиченные изменения — сначала git commit."; exit 1
fi

git fetch --tags --quiet origin
LAST="$(git tag --list 'v[0-9]*' --sort=-v:refname | head -n1)"
LAST="${LAST#v}"
LAST="${LAST:-0.0.0}"
IFS=. read -r MAJOR MINOR PATCH <<< "$LAST"
PATCH="${PATCH:-0}"
case "$KIND" in
    patch) VERSION="$MAJOR.$MINOR.$((PATCH + 1))" ;;
    minor) VERSION="$MAJOR.$((MINOR + 1)).0" ;;
    major) VERSION="$((MAJOR + 1)).0.0" ;;
    *)     VERSION="$KIND" ;;
esac
if ! [[ "$VERSION" =~ ^[0-9]+\.[0-9]+\.[0-9]+$ ]]; then
    echo "Не понял, какую версию: '$KIND'. Нужно patch, minor, major или номер вроде 1.3.2"; exit 1
fi
if git rev-parse -q --verify "refs/tags/v$VERSION" >/dev/null; then
    echo "Версия $VERSION уже есть. Возьми следующую (patch сам посчитает)."; exit 1
fi

echo "Было: $LAST  →  выпускаю: $VERSION — $NOTES"
git tag -a "v$VERSION" -m "$NOTES"
git push origin "v$VERSION"
echo "Тег v$VERSION отправлен. Сборка идёт тут: https://github.com/valera1w21/Polka/actions"
