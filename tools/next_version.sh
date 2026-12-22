#!/bin/bash
# Следующий номер версии по последнему тегу vX.Y.Z:
#
#   bash tools/next_version.sh patch    1.3.2 → 1.3.3   (исправления, мелочи)
#   bash tools/next_version.sh minor    1.3.2 → 1.4.0   (новые возможности)
#   bash tools/next_version.sh major    1.3.2 → 2.0.0   (большие перемены)
#   bash tools/next_version.sh 1.5.0    ровно такой номер
#
# Печатает номер без «v». Один и тот же расчёт и для tools/release.sh (с
# компьютера), и для кнопки «Run workflow» на GitHub (с телефона).
set -euo pipefail
KIND="${1:?что выпускаем: patch, minor, major или номер вроде 1.3.2}"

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
    echo "Не понял, какую версию: '$KIND'. Нужно patch, minor, major или номер вроде 1.3.2" >&2; exit 1
fi
if git rev-parse -q --verify "refs/tags/v$VERSION" >/dev/null; then
    echo "Версия $VERSION уже есть. Возьми следующую (patch сам посчитает)." >&2; exit 1
fi
echo "$VERSION"
