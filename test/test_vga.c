/* Проверка шрифта VGA для вида DOS: символы есть, стоят в своих клетках, рамки смыкаются. */
#include <windows.h>
#include <stdio.h>
#include "../src/vga_font.h"

static int failed;
#define CHECK(cond, what) do { if (cond) printf("PASS %s\n", what); else { printf("FAIL %s\n", what); failed++; } } while (0)

static int leftmost(const BYTE *g)  { int m = 8; for (int y = 0; y < VGA_H; y++) for (int x = 0; x < 8; x++) if (g[y] & (0x80 >> x) && x < m) m = x; return m; }
static int rightmost(const BYTE *g) { int m = -1; for (int y = 0; y < VGA_H; y++) for (int x = 0; x < 8; x++) if (g[y] & (0x80 >> x) && x > m) m = x; return m; }
static int blank(const BYTE *g)     { for (int y = 0; y < VGA_H; y++) if (g[y]) return 0; return 1; }

int main(void)
{
    static BYTE buf[65536];
    FILE *f = fopen("res\\vga16.psf", "rb");
    if (!f) f = fopen("..\\res\\vga16.psf", "rb");
    size_t n = f ? fread(buf, 1, sizeof buf, f) : 0;
    if (f) fclose(f);
    CHECK(n > 4 && vga_font_parse(buf, (DWORD)n), "font parsed");

    const BYTE *q = vga_glyph(L'?');
    const wchar_t *need = L"AZaz09Яяёй.,:;|│─═║╔╗╚╝╟╢┴▒█";
    int missing = 0;
    for (const wchar_t *c = need; *c; c++)
        if (vga_glyph(*c) == q && *c != L'?') { printf("  missing U+%04X\n", *c); missing++; }
    CHECK(missing == 0, "latin, digits, cyrillic, box drawing are in the font");
    CHECK(vga_glyph(L'中') == q && vga_glyph(0x1F600 & 0xFFFF) == q, "unknown char -> '?'");
    CHECK(blank(vga_glyph(L' ')) && !blank(vga_glyph(L'A')), "space is empty, A is not");
    CHECK(vga_glyph(L'A') != vga_glyph(L'B'), "A and B differ");

    /* То, что ломалось в TTF: узкие символы должны стоять в середине клетки. */
    CHECK(leftmost(vga_glyph(L'i')) >= 2 && leftmost(vga_glyph(L'l')) >= 2 && leftmost(vga_glyph(L'.')) >= 2,
          "narrow chars (i l .) are centered, not pushed left");
    /* Рамки смыкаются с соседними клетками: линии доходят до краёв. */
    CHECK(leftmost(vga_glyph(L'═')) == 0 && rightmost(vga_glyph(L'═')) == 7, "═ touches both cell edges");
    CHECK(rightmost(vga_glyph(L'╔')) == 7 && leftmost(vga_glyph(L'╗')) == 0, "╔ and ╗ connect to ═");
    CHECK(leftmost(vga_glyph(L'─')) == 0 && rightmost(vga_glyph(L'─')) == 7, "─ touches both cell edges");

    printf(failed ? "FAILED: %d\n" : "ALL OK\n", failed);
    return failed;
}
