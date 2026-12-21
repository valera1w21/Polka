/* Обновление через GitHub Releases.

   Как это устроено:
   1. Ты ставишь тег (например v1.3.0) — GitHub сам собирает Polka.exe
      и подписывает его твоим секретным ключом (файл .github/workflows/release.yml).
   2. Полка раз в 6 часов спрашивает GitHub: какой выпуск последний?
   3. Если новее — показывает окно «Есть обновление». Нажал «Обновить» —
      скачивает Polka.exe и подпись, ПРОВЕРЯЕТ ПОДПИСЬ открытым ключом,
      который вшит в программу, и только тогда заменяет себя.

   Подпись — как печать нотариуса: прочитать файл может каждый, а подделать
   его так, чтобы Полка приняла, может только тот, у кого секретный ключ.
   Секретный ключ лежит только у тебя и в секретах GitHub, в коде его нет.

   Вся работа с сетью идёт в отдельном потоке; окну приходят сообщения. */
#pragma once
#include <windows.h>

typedef struct {
    wchar_t version[32];        /* «1.3.0» (без буквы v) */
    wchar_t notes[2048];        /* что нового — текст из тега */
    wchar_t exe_url[512];
    wchar_t sig_url[512];       /* Polka.exe.sig2 — подпись exe вместе с номером версии */
} UpdateInfo;

enum {
    UPDATE_NONE = 0,            /* у тебя последняя версия */
    UPDATE_AVAILABLE = 1,       /* есть новая: lParam = UpdateInfo* (получатель free) */
    UPDATE_ERROR = 2,           /* не удалось спросить GitHub: lParam = текст ошибки (static) */
};

/* Спросить GitHub про последний выпуск. Ответ: PostMessage(hwnd, msg, UPDATE_*, lParam). */
BOOL update_check_start(HWND hwnd, UINT msg);

/* Скачать, проверить подпись, положить рядом новый exe и переименовать.
   Пока качает: PostMessage(hwnd, progress_msg, проценты 0..100, 0).
   В конце: PostMessage(hwnd, done_msg, TRUE/FALSE, текст ошибки (static) или 0). */
BOOL update_install_start(HWND hwnd, UINT progress_msg, UINT done_msg, const UpdateInfo *info);

BOOL update_busy(void);

/* Сравнить версии «1.10.0» и «1.9.2» по числам: <0, 0, >0. */
int update_compare(const wchar_t *a, const wchar_t *b);

/* Проверить подпись ECDSA P-256 (SHA-256) — pub: X‖Y, sig: r‖s, по 64 байта. */
BOOL update_verify(const BYTE *data, DWORD size, const BYTE sig[64], const BYTE pub[64]);

/* То же, но подписан exe вместе с номером версии («\nPOLKA-VERSION:1.3.0»
   дописано в конец): старый подписанный exe не выдать за новую версию. */
BOOL update_verify_version(const BYTE *exe, DWORD size, const wchar_t *version, const BYTE sig[64], const BYTE pub[64]);

/* Открытый ключ из ресурса программы (res/update-key.txt, 128 hex-знаков).
   FALSE — ключ ещё не создан (файл-заглушка). */
BOOL update_public_key(BYTE pub[64]);

/* Убрать Polka.old.exe, оставшийся после прошлого обновления. */
void update_cleanup_old(void);

/* Проверить подпись скачанного exe и поставить его вместо нашего
   (Polka.exe → Polka.old.exe, новый → Polka.exe). NULL — получилось, иначе текст ошибки. */
const wchar_t *update_apply(BYTE *exe, DWORD exe_size, const wchar_t *version, const BYTE *sig, DWORD sig_size);

/* Разбор ответа GitHub (вынесено отдельно — для проверок). */
BOOL update_parse_release(const char *json, UpdateInfo *out);
