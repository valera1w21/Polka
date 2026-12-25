#include <windows.h>
#include <stdlib.h>
#include "filetext.h"

char *filetext_read(const wchar_t *path, DWORD max_bytes, DWORD *size)
{
    /* Файл может быть открыт своей программой (Steam пишет свои записи на ходу) —
       читаем, не мешая ей. */
    HANDLE f = CreateFileW(path, GENERIC_READ, FILE_SHARE_READ | FILE_SHARE_WRITE, NULL,
                           OPEN_EXISTING, 0, NULL);
    if (f == INVALID_HANDLE_VALUE)
        return NULL;
    DWORD bytes = GetFileSize(f, NULL), got = 0;
    char *buf = (bytes != INVALID_FILE_SIZE && bytes <= max_bytes) ? malloc((size_t)bytes + 1) : NULL;
    if (buf && ReadFile(f, buf, bytes, &got, NULL)) {
        buf[got] = 0;
        if (size)
            *size = got;
    } else {
        free(buf);
        buf = NULL;
    }
    CloseHandle(f);
    return buf;
}

BOOL filetext_write(const wchar_t *path, const char *bytes, DWORD size)
{
    HANDLE f = CreateFileW(path, GENERIC_WRITE, 0, NULL, CREATE_ALWAYS, FILE_ATTRIBUTE_NORMAL, NULL);
    if (f == INVALID_HANDLE_VALUE)
        return FALSE;
    DWORD put = 0;
    BOOL ok = WriteFile(f, bytes, size, &put, NULL) && put == size;
    CloseHandle(f);
    if (!ok)
        DeleteFileW(path);                        /* половину файла не оставляем */
    return ok;
}
