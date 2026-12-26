#include <windows.h>
#include <stdlib.h>
#include <strsafe.h>
#include "model.h"
#include "groups.h"
#include "lang.h"

void model_init(Model *m)
{
    ZeroMemory(m, sizeof *m);
    model_set_mode(m, PANES_TABS);
}

void model_free(Model *m)
{
    for (int p = 0; p < PANE_MAX; p++)
        free(m->idx[p]);
    ZeroMemory(m, sizeof *m);
}

void model_set_mode(Model *m, PaneMode mode)
{
    m->mode = mode;
    m->pane_count = mode == PANES_TABS ? TAB_COUNT : GROUP_COUNT;
    m->pane = mode == PANES_TABS ? TAB_GAMES : GROUP_GAMES;
    m->pos = 0;
    ZeroMemory(m->scroll, sizeof m->scroll);
}

const wchar_t *model_pane_title(const Model *m, int pane)
{
    if (m->mode == PANES_GROUPS)
        return group_name(pane);
    switch (pane) {
    case TAB_NEW:    return TR(L"Новое");
    case TAB_RECENT: return TR(L"Недавние");
    case TAB_ALL:    return m->query[0] ? TR(L"Найдено") : TR(L"Все");
    default:         return group_name(pane - TAB_GAMES);
    }
}

static void lower_copy(const wchar_t *src, wchar_t *dst, int cap)
{
    StringCchCopyW(dst, (size_t)cap, src);
    CharLowerBuffW(dst, (DWORD)lstrlenW(dst));
}

int model_match(const wchar_t *name, const wchar_t *query)
{
    wchar_t n[128], q[64];
    if (!query[0])
        return 1;
    lower_copy(name, n, 128);
    lower_copy(query, q, 64);
    for (const wchar_t *p = n; (p = wcsstr(p, q)) != NULL; p++)
        if (p == n || !IsCharAlphaNumericW(p[-1]))
            return 2;
    return wcsstr(n, q) ? 1 : 0;
}

static BOOL ensure_cap(Model *m, int need)
{
    if (need <= m->cap)
        return TRUE;
    int cap = need < 64 ? 64 : need;
    for (int p = 0; p < PANE_MAX; p++) {
        int *grown = realloc(m->idx[p], (size_t)cap * sizeof(int));
        if (!grown)
            return FALSE;
        m->idx[p] = grown;
    }
    m->cap = cap;
    return TRUE;
}

static void add(Model *m, int pane, int item) { m->idx[pane][m->count[pane]++] = item; }

/* В найденном сначала то, что совпало с начала слова, потом остальное.
   Свежее из Загрузок сюда не идёт — у него своё место (add_new). */
static void add_all_matches(Model *m, const ItemList *list, int pane, int want_group)
{
    for (int pass = 2; pass >= 1; pass--)
        for (int i = 0; i < list->count; i++) {
            if (list->items[i].source == SRC_NEW)
                continue;
            if (want_group >= 0 && list->items[i].group != want_group)
                continue;
            int score = m->query[0] ? model_match(list->items[i].name, m->query) : 2;
            if (score == pass)
                add(m, pane, i);
        }
}

/* Свежее из Загрузок — самое новое первым. */
static void add_new(Model *m, const ItemList *list, int pane)
{
    int first = m->count[pane];
    for (int i = 0; i < list->count; i++)
        if (list->items[i].source == SRC_NEW && model_match(list->items[i].name, m->query))
            add(m, pane, i);
    for (int a = first + 1; a < m->count[pane]; a++)          /* вставками по времени: их мало */
        for (int b = a; b > first && list->items[m->idx[pane][b]].time > list->items[m->idx[pane][b - 1]].time; b--) {
            int t = m->idx[pane][b];
            m->idx[pane][b] = m->idx[pane][b - 1];
            m->idx[pane][b - 1] = t;
        }
}

void model_build(Model *m, const ItemList *list, wchar_t recent[][MAX_PATH], int recent_count)
{
    int keep = model_selected(m);
    wchar_t keep_path[MAX_PATH] = L"";
    if (keep >= 0 && keep < list->count)
        StringCchCopyW(keep_path, MAX_PATH, list->items[keep].path);

    ZeroMemory(m->count, sizeof m->count);
    if (!ensure_cap(m, list->count + 1))
        return;

    if (m->mode == PANES_GROUPS) {
        for (int g = 0; g < GROUP_COUNT; g++) {
            if (g == GROUP_OTHER)
                add_new(m, list, g);
            add_all_matches(m, list, g, g);
        }
    } else {
        add_new(m, list, TAB_NEW);
        for (int r = 0; r < recent_count; r++)
            for (int i = 0; i < list->count; i++)
                if (lstrcmpiW(list->items[i].path, recent[r]) == 0 && model_match(list->items[i].name, m->query)) {
                    add(m, TAB_RECENT, i);
                    break;
                }
        for (int g = 0; g < GROUP_COUNT; g++)
            add_all_matches(m, list, TAB_GAMES + g, g);
        add_all_matches(m, list, TAB_ALL, -1);
    }

    /* Выбор — на тот же значок, если он остался в этой колонке. */
    m->pos = m->count[m->pane] ? (m->pos < m->count[m->pane] ? m->pos : m->count[m->pane] - 1) : 0;
    if (keep_path[0])
        for (int k = 0; k < m->count[m->pane]; k++)
            if (lstrcmpiW(list->items[m->idx[m->pane][k]].path, keep_path) == 0)
                m->pos = k;
}

BOOL model_select_path(Model *m, const ItemList *list, const wchar_t *path)
{
    for (int k = 0; path[0] && k < m->count[m->pane]; k++)
        if (lstrcmpiW(list->items[m->idx[m->pane][k]].path, path) == 0) {
            m->pos = k;
            return TRUE;
        }
    return FALSE;
}

int model_item(const Model *m, int pane, int pos)
{
    if (pane < 0 || pane >= m->pane_count || pos < 0 || pos >= m->count[pane])
        return -1;
    return m->idx[pane][pos];
}

int model_selected(const Model *m) { return model_item(m, m->pane, m->pos); }

static int clampi(int v, int lo, int hi) { return v < lo ? lo : v > hi ? hi : v; }

void model_select(Model *m, int pane, int pos)
{
    if (pane < 0 || pane >= m->pane_count)
        return;
    m->pane = pane;
    m->pos = m->count[pane] ? clampi(pos, 0, m->count[pane] - 1) : 0;
}

void model_next_pane(Model *m, int dir)
{
    int row_pos = m->pos;
    m->pane = (m->pane + dir + m->pane_count) % m->pane_count;
    m->pos = m->count[m->pane] ? clampi(row_pos, 0, m->count[m->pane] - 1) : 0;
}

void model_move(Model *m, int dx, int dy, int per_row)
{
    int n = m->count[m->pane];
    if (per_row < 1)
        per_row = 1;

    /* В колонках (Классика, DOS) стрелка вбок у края переходит в соседнюю колонку. */
    if (dx && m->mode == PANES_GROUPS) {
        int col = n ? m->pos % per_row : 0;
        BOOL at_edge = n == 0 || (dx < 0 ? col == 0 : (col == per_row - 1 || m->pos == n - 1));
        if (at_edge) {
            int row = n ? m->pos / per_row : 0;
            int target = (m->pane + dx + m->pane_count) % m->pane_count;
            int tn = m->count[target];
            int tpos = row * per_row + (dx < 0 ? per_row - 1 : 0);
            m->pane = target;
            m->pos = tn ? clampi(tpos, 0, tn - 1) : 0;
            return;
        }
    }
    if (n == 0)
        return;
    int next = m->pos + dx + dy * per_row;
    if (dy > 0 && next >= n)
        next = (m->pos / per_row == (n - 1) / per_row) ? m->pos : n - 1;  /* последний ряд — стоим */
    m->pos = clampi(next, 0, n - 1);
}

void model_home_end(Model *m, BOOL end)
{
    int n = m->count[m->pane];
    m->pos = (end && n) ? n - 1 : 0;
}

void model_ensure_visible(Model *m, int per_row, int rows)
{
    if (per_row < 1) per_row = 1;
    if (rows < 1) rows = 1;
    int row = m->pos / per_row;
    int *top = &m->scroll[m->pane];
    if (row < *top) *top = row;
    if (row >= *top + rows) *top = row - rows + 1;
    int total = (m->count[m->pane] + per_row - 1) / per_row;
    *top = clampi(*top, 0, total > rows ? total - rows : 0);
}

BOOL model_scroll(Model *m, int pane, int rows_delta, int per_row, int rows)
{
    if (pane < 0 || pane >= m->pane_count)
        return FALSE;
    if (per_row < 1) per_row = 1;
    int total = (m->count[pane] + per_row - 1) / per_row;
    int top = clampi(m->scroll[pane] + rows_delta, 0, total > rows ? total - rows : 0);
    if (top == m->scroll[pane])
        return FALSE;
    m->scroll[pane] = top;
    return TRUE;
}

static void after_query_change(Model *m)
{
    m->pos = 0;
    ZeroMemory(m->scroll, sizeof m->scroll);
    if (m->mode == PANES_TABS && m->query[0])
        m->pane = TAB_ALL;                  /* поиск идёт по всем группам */
}

BOOL model_type(Model *m, wchar_t ch)
{
    size_t len = (size_t)lstrlenW(m->query);
    if (ch < L' ' || len + 1 >= ARRAYSIZE(m->query))
        return FALSE;
    if (ch == L' ' && len == 0)
        return FALSE;                       /* пробел в начале ничего не ищет */
    m->query[len] = ch;
    m->query[len + 1] = 0;
    after_query_change(m);
    return TRUE;
}

BOOL model_backspace(Model *m)
{
    size_t len = (size_t)lstrlenW(m->query);
    if (!len)
        return FALSE;
    m->query[len - 1] = 0;
    after_query_change(m);
    return TRUE;
}

BOOL model_clear_query(Model *m)
{
    if (!m->query[0])
        return FALSE;
    m->query[0] = 0;
    after_query_change(m);
    return TRUE;
}
