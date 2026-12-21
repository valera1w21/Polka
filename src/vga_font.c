#include <windows.h>
#include <stdlib.h>
#include "vga_font.h"

#define PSF1_MAGIC0     0x36
#define PSF1_MAGIC1     0x04
#define PSF1_MODE512    0x01
#define PSF1_MODEHASTAB 0x02
#define PSF1_SEPARATOR  0xFFFF   /* конец списка символов одной картинки */
#define PSF1_STARTSEQ   0xFFFE   /* дальше составные последовательности — пропускаем */
#define MAX_GLYPHS      512
#define MAX_MAP         4096

typedef struct { WORD code; WORD glyph; } MapEntry;

static BYTE     g_glyphs[MAX_GLYPHS][VGA_H];
static MapEntry g_map[MAX_MAP];
static int      g_map_count;
static BOOL     g_loaded;
static const BYTE g_empty[VGA_H];

static int compare_map(const void *a, const void *b)
{
    const MapEntry *x = a, *y = b;
    return (int)x->code - (int)y->code;
}

BOOL vga_font_parse(const BYTE *data, DWORD size)
{
    if (size < 4 || data[0] != PSF1_MAGIC0 || data[1] != PSF1_MAGIC1 || data[3] != VGA_H)
        return FALSE;
    BYTE mode = data[2];
    DWORD glyphs = (mode & PSF1_MODE512) ? 512 : 256;
    DWORD pos = 4 + glyphs * VGA_H;
    if (!(mode & PSF1_MODEHASTAB) || size < pos)
        return FALSE;
    CopyMemory(g_glyphs, data + 4, glyphs * VGA_H);

    /* Таблица Юникода: для каждой картинки — список символов (UCS-2), конец 0xFFFF. */
    g_map_count = 0;
    for (DWORD g = 0; g < glyphs && pos + 2 <= size; g++) {
        BOOL sequence = FALSE;
        while (pos + 2 <= size) {
            WORD code = (WORD)(data[pos] | (data[pos + 1] << 8));
            pos += 2;
            if (code == PSF1_SEPARATOR)
                break;
            if (code == PSF1_STARTSEQ) {
                sequence = TRUE;
                continue;
            }
            if (!sequence && g_map_count < MAX_MAP) {
                g_map[g_map_count].code = code;
                g_map[g_map_count].glyph = (WORD)g;
                g_map_count++;
            }
        }
    }
    qsort(g_map, (size_t)g_map_count, sizeof g_map[0], compare_map);
    g_loaded = g_map_count > 0;
    return g_loaded;
}

BOOL vga_font_load(void)
{
    if (g_loaded)
        return TRUE;
    HRSRC res = FindResourceW(NULL, MAKEINTRESOURCEW(2), MAKEINTRESOURCEW(10) /* RT_RCDATA */);
    HGLOBAL data = res ? LoadResource(NULL, res) : NULL;
    return data && vga_font_parse(LockResource(data), SizeofResource(NULL, res));
}

static const BYTE *find(wchar_t ch)
{
    MapEntry key = { (WORD)ch, 0 };
    const MapEntry *hit = bsearch(&key, g_map, (size_t)g_map_count, sizeof g_map[0], compare_map);
    return hit ? g_glyphs[hit->glyph] : NULL;
}

const BYTE *vga_glyph(wchar_t ch)
{
    if (!g_loaded)
        return g_empty;
    const BYTE *g = find(ch);
    if (!g)
        g = find(L'?');
    return g ? g : g_empty;
}
