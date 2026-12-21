#include <windows.h>
#include <math.h>
#include <strsafe.h>
#include "calc.h"

/* Разбор «сверху вниз»: выражение = слагаемые, слагаемое = множители, и т.д.
   Каждая функция съедает свой кусок строки и двигает указатель p. */
typedef struct { const wchar_t *p; BOOL bad; } Parser;

static double expr(Parser *s);

static void skip_spaces(Parser *s)
{
    while (*s->p == L' ' || *s->p == L'\t')
        s->p++;
}

static double number(Parser *s)
{
    double value = 0, scale = 0;
    BOOL digits = FALSE;
    for (;; s->p++) {
        wchar_t c = *s->p;
        if (c >= L'0' && c <= L'9') {
            digits = TRUE;
            if (scale > 0) { value += (c - L'0') * scale; scale /= 10; }
            else value = value * 10 + (c - L'0');
        } else if ((c == L'.' || c == L',') && scale <= 0) {
            scale = 0.1;
        } else {
            break;
        }
    }
    if (!digits)
        s->bad = TRUE;
    return value;
}

static double primary(Parser *s)
{
    skip_spaces(s);
    if (*s->p == L'(') {
        s->p++;
        double v = expr(s);
        skip_spaces(s);
        if (*s->p == L')') s->p++;
        else s->bad = TRUE;
        return v;
    }
    return number(s);
}

static double unary(Parser *s)
{
    skip_spaces(s);
    if (*s->p == L'-') { s->p++; return -unary(s); }
    if (*s->p == L'+') { s->p++; return unary(s); }
    return primary(s);
}

static double power(Parser *s)
{
    double base = unary(s);
    skip_spaces(s);
    if (*s->p == L'^') {
        s->p++;
        return pow(base, power(s));      /* 2^3^2 = 2^9, как принято */
    }
    return base;
}

static double term(Parser *s)
{
    double v = power(s);
    for (;;) {
        skip_spaces(s);
        wchar_t op = *s->p;
        if (op != L'*' && op != L'/' && op != L'%' && op != L'×' && op != L'÷')
            return v;
        s->p++;
        double r = power(s);
        if (op == L'*' || op == L'×') v *= r;
        else if (r == 0) s->bad = TRUE;
        else if (op == L'%') v = fmod(v, r);
        else v /= r;
    }
}

static double expr(Parser *s)
{
    double v = term(s);
    for (;;) {
        skip_spaces(s);
        if (*s->p == L'+') { s->p++; v += term(s); }
        else if (*s->p == L'-') { s->p++; v -= term(s); }
        else return v;
    }
}

BOOL calc_eval(const wchar_t *text, double *result)
{
    BOOL digit = FALSE, op = FALSE;
    for (const wchar_t *c = text; *c; c++) {
        if (*c >= L'0' && *c <= L'9') digit = TRUE;
        else if (wcschr(L"+-*/%^×÷", *c)) op = TRUE;
        else if (!wcschr(L" .,()", *c)) return FALSE;   /* буквы — это уже не пример */
    }
    if (!digit || !op)
        return FALSE;
    Parser s = { text, FALSE };
    double v = expr(&s);
    skip_spaces(&s);
    if (s.bad || *s.p || !isfinite(v))
        return FALSE;
    *result = v;
    return TRUE;
}

void calc_format(double value, wchar_t *out, size_t cap)
{
    if (fabs(value) < 1e-12)
        value = 0;
    StringCchPrintfW(out, cap, L"%.12g", value);
}
