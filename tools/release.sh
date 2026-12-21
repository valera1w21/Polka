#!/bin/bash
# Выпустить новую версию:   bash tools/release.sh 1.3.0 "Что нового: ..."
# Ставит тег v1.3.0 с описанием и отправляет на GitHub. Дальше GitHub сам
# соберёт Polka.exe, подпишет и выложит в Releases — Полки увидят обновление.
set -euo pipefail
VERSION="${1:?укажи версию, например 1.3.0}"
NOTES="${2:?напиши в кавычках, что нового}"
cd "$(dirname "$0")/.."
if grep -q none res/update-key.txt; then
    echo "Сначала создай ключи: tools/make_update_key.bat"; exit 1
fi
if [ -n "$(git status --porcelain)" ]; then
    echo "Есть незакоммиченные изменения — сначала git commit."; exit 1
fi
git tag -a "v$VERSION" -m "$NOTES"
git push origin "v$VERSION"
echo "Тег v$VERSION отправлен. Сборка идёт тут: https://github.com/valera1w21/Polka/actions"
