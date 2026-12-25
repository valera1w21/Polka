#include <windows.h>
#include <strsafe.h>
#include <stdlib.h>
#include "order.h"
#include "groups.h"
#include "settings.h"

/* Имя значения в реестре для группы: «0», «1», «2». */
static void group_value(int group, wchar_t *out, size_t cap)
{
    StringCchPrintfW(out, cap, L"%d", group);
}

/* Значок, у которого бывает своё место: свежее из Загрузок («Новое») стоит
   по времени, его не расставляют. */
static BOOL placeable(const Item *item) { return item->source != SRC_NEW; }

/* Каким по счёту путь стоит в списке (строки подряд, в конце пустая). */
static int rank_in(const wchar_t *list, const wchar_t *path)
{
    int rank = 0;
    for (const wchar_t *p = list; p && *p; p += lstrlenW(p) + 1, rank++)
        if (lstrcmpiW(p, path) == 0)
            return rank;
    return ORDER_NONE;
}

void order_apply(ItemList *list)
{
    for (int group = 0; group < GROUP_COUNT; group++) {
        wchar_t name[8];
        group_value(group, name, ARRAYSIZE(name));
        wchar_t *saved = settings_sub_get_list(SUB_ORDER, name);
        for (int i = 0; i < list->count; i++) {
            Item *item = &list->items[i];
            if (item->group == group)
                item->order = saved && placeable(item) ? rank_in(saved, item->path) : ORDER_NONE;
        }
        free(saved);
    }
}

void order_place(ItemList *list, const wchar_t *path, int group, const wchar_t *before)
{
    if (group < 0 || group >= GROUP_COUNT || !path || !path[0])
        return;
    BOOL before_self = before && lstrcmpiW(before, path) == 0;   /* «перед самим собой» — остаться где стоял */

    /* Новый порядок группы: её значки как стоят сейчас, без path, а path — перед before. */
    const wchar_t **seq = calloc((size_t)list->count + 2, sizeof *seq);
    if (!seq)
        return;
    int n = 0, at = -1;                            /* at — куда в этом порядке встанет path */
    for (int i = 0; i < list->count; i++) {
        const Item *item = &list->items[i];
        if (item->group != group || !placeable(item))
            continue;
        if (lstrcmpiW(item->path, path) == 0) {
            if (before_self)
                at = n;
            continue;
        }
        if (at < 0 && !before_self && before && before[0] && lstrcmpiW(item->path, before) == 0)
            at = n;
        seq[n++] = item->path;
    }
    if (at < 0)
        at = n;                                    /* before не задан или его в группе нет — в конец */
    for (int k = n; k > at; k--)
        seq[k] = seq[k - 1];
    seq[at] = path;
    n++;

    wchar_t name[8];
    group_value(group, name, ARRAYSIZE(name));
    settings_sub_set_list(SUB_ORDER, name, seq, n);

    /* То же самое — значкам в памяти, чтобы полка показала новый порядок сразу. */
    for (int i = 0; i < list->count; i++) {
        Item *item = &list->items[i];
        if (!placeable(item))
            continue;
        if (lstrcmpiW(item->path, path) == 0)
            item->group = group;
        if (item->group != group)
            continue;
        item->order = ORDER_NONE;
        for (int k = 0; k < n; k++)
            if (seq[k] == item->path || lstrcmpiW(seq[k], item->path) == 0) {
                item->order = k;
                break;
            }
    }
    free(seq);
}

void order_reset(void)
{
    settings_sub_clear(SUB_ORDER);
}
