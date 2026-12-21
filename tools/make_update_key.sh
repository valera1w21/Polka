#!/bin/bash
# Создать пару ключей для подписи обновлений. Запускать ОДИН раз (через make_update_key.bat).
#
#   секретный ключ  → %USERPROFILE%\polka-update-key.pem (НЕ в папке проекта!)
#                     и в буфер обмена — вставить в секрет GitHub POLKA_SIGN_KEY
#   открытый ключ   → res/update-key.txt — его можно и нужно коммитить
set -euo pipefail
cd "$(dirname "$0")/.."
SECRET="${USERPROFILE:-$HOME}/polka-update-key.pem"

if [ -f "$SECRET" ]; then
    echo "Ключ уже есть: $SECRET"
    echo "Если создать новый, СТАРЫЕ Полки не примут обновления — их придётся один раз скачать руками."
    read -r -p "Всё равно создать новый? (y = да, n = нет) " answer
    case "$answer" in
        y|Y|yes|д|Д|да|Да|н|Н) ;;      # «н» — это «y» в русской раскладке
        *) echo "Ничего не менял."; exit 0 ;;
    esac
fi

openssl ecparam -name prime256v1 -genkey -noout -out "$SECRET"
# Открытый ключ в виде DER кончается на 04‖X‖Y — берём последние 64 байта (X‖Y) в hex.
openssl ec -in "$SECRET" -pubout -outform DER 2>/dev/null | tail -c 64 | od -An -v -tx1 | tr -d ' \n' > res/update-key.txt
echo >> res/update-key.txt

if command -v clip.exe >/dev/null 2>&1; then
    clip.exe < "$SECRET"
    copied="Секретный ключ уже в буфере обмена."
    have_clip=1
else
    copied="Скопируй содержимое $SECRET целиком."
    have_clip=0
fi
cat <<MSG

Готово.
  Секретный ключ: $SECRET   (никому не давай и не клади в проект)
  Открытый ключ:  res/update-key.txt   (этот коммить)

Дальше:
  1. github.com/valera1w21/Polka → Settings → Secrets and variables → Actions
     → New repository secret. Имя: POLKA_SIGN_KEY. Значение: Ctrl+V.
     $copied
  2. git add res/update-key.txt && git commit -m "Ключ для обновлений" && git push
MSG

# Секрет в буфере обмена — лишний риск: его увидит любая программа, а журнал
# буфера (Win+V) может его запомнить. Поэтому после вставки буфер чистим.
if [ "$have_clip" = 1 ]; then
    echo
    read -r -p "Вставил секрет в GitHub? Нажми Enter — очищу буфер обмена. " _
    printf ' ' | clip.exe
    echo "Буфер очищен. Если включён журнал буфера (Win+V) — удали там эту запись."
fi
