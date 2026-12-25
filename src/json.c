#include <windows.h>
#include <string.h>
#include "json.h"

static const char *skip_space(const char *p)
{
    while (*p == ' ' || *p == '\t' || *p == '\r' || *p == '\n')
        p++;
    return p;
}

/* p стоит на открывающей кавычке. Вернёт закрывающую или NULL, если строка оборвана. */
static const char *string_end(const char *p)
{
    for (p++; *p; p++) {
        if (*p == '\\' && p[1])
            p++;                                  /* экранированный знак — не конец */
        else if (*p == '"')
            return p;
    }
    return NULL;
}

/* Значение ключа верхнего уровня: указатель на его первый знак или NULL.
   Строки и вложенные объекты пропускаются целиком, поэтому такое же слово
   внутри чужого значения ключом не считается. */
static const char *find_value(const char *text, const char *key)
{
    size_t key_len = strlen(key);
    int depth = 0;
    for (const char *p = text; *p; p++) {
        if (*p == '"') {
            const char *end = string_end(p);
            if (!end)
                return NULL;
            const char *after = skip_space(end + 1);
            if (depth == 1 && *after == ':' && (size_t)(end - p - 1) == key_len && !memcmp(p + 1, key, key_len))
                return skip_space(after + 1);
            p = end;
        } else if (*p == '{' || *p == '[') {
            depth++;
        } else if (*p == '}' || *p == ']') {
            depth--;
        }
    }
    return NULL;
}

static int hex_digit(char c)
{
    return c >= '0' && c <= '9' ? c - '0' : c >= 'a' && c <= 'f' ? c - 'a' + 10 : c >= 'A' && c <= 'F' ? c - 'A' + 10 : -1;
}

/* Один знак UTF-8 → его номер; *p сдвигается за него. Битое — знак вопроса. */
static unsigned utf8_next(const char **p)
{
    const unsigned char *s = (const unsigned char *)*p;
    unsigned c = s[0];
    int more = c < 0x80 ? 0 : (c & 0xE0) == 0xC0 ? 1 : (c & 0xF0) == 0xE0 ? 2 : (c & 0xF8) == 0xF0 ? 3 : -1;
    if (more < 0) {
        (*p)++;
        return L'?';
    }
    if (more)
        c &= 0x3Fu >> more;                       /* из первого байта — только биты самого знака */
    for (int i = 1; i <= more; i++) {
        if ((s[i] & 0xC0) != 0x80) {
            (*p) += i;
            return L'?';
        }
        c = (c << 6) | (s[i] & 0x3F);
    }
    (*p) += more + 1;
    return c;
}

static void put(wchar_t *out, size_t cap, size_t *n, unsigned code)
{
    if (code >= 0x10000 && code <= 0x10FFFF) {     /* за пределами основной плоскости — пара */
        code -= 0x10000;
        if (*n + 2 < cap) {
            out[(*n)++] = (wchar_t)(0xD800 + (code >> 10));
            out[(*n)++] = (wchar_t)(0xDC00 + (code & 0x3FF));
        }
    } else if (*n + 1 < cap) {
        out[(*n)++] = (wchar_t)(code > 0x10FFFF ? L'?' : code);
    }
}

BOOL json_string(const char *text, const char *key, wchar_t *out, size_t cap)
{
    const char *p = find_value(text, key);
    size_t n = 0;
    if (cap)
        out[0] = 0;
    if (!p || *p != '"' || !cap)
        return FALSE;
    const char *end = string_end(p);
    if (!end)
        return FALSE;
    for (p++; p < end; ) {
        if (*p != '\\') {
            put(out, cap, &n, utf8_next(&p));
            continue;
        }
        char e = p[1];
        p += 2;
        if (e == 'u') {
            unsigned code = 0;
            int i = 0;
            for (; i < 4 && hex_digit(p[i]) >= 0; i++)
                code = code * 16 + (unsigned)hex_digit(p[i]);
            p += i;
            if (n + 1 < cap)
                out[n++] = (wchar_t)code;         /* пары \uD83D\uDE00 так и ложатся двумя половинками */
        } else {
            put(out, cap, &n, e == 'n' ? L'\n' : e == 't' ? L'\t' : e == 'r' ? L'\r' :
                              e == 'b' ? L'\b' : e == 'f' ? L'\f' : (unsigned char)e);
        }
    }
    out[n] = 0;
    return TRUE;
}

BOOL json_bool(const char *text, const char *key, BOOL fallback)
{
    const char *p = find_value(text, key);
    if (p && !strncmp(p, "true", 4))
        return TRUE;
    if (p && !strncmp(p, "false", 5))
        return FALSE;
    return fallback;
}

BOOL json_has(const char *text, const char *key) { return find_value(text, key) != NULL; }

BOOL json_array_has(const char *text, const char *key, const char *value)
{
    const char *p = find_value(text, key);
    size_t len = strlen(value);
    if (!p || *p != '[')
        return FALSE;
    int depth = 0;
    for (; *p; p++) {
        if (*p == '"') {
            const char *end = string_end(p);
            if (!end)
                return FALSE;
            if (depth == 1 && (size_t)(end - p - 1) == len && !memcmp(p + 1, value, len))
                return TRUE;
            p = end;
        } else if (*p == '[' || *p == '{') {
            depth++;
        } else if (*p == ']' || *p == '}') {
            if (--depth == 0)
                return FALSE;                     /* массив кончился */
        }
    }
    return FALSE;
}
