/* Проверки своего порядка значков (order.c) и сортировки списка.
   Работают в своём разделе реестра и убирают его за собой. */
#include <windows.h>
#include <stdio.h>
#include "../src/groups.h"
#include "../src/items.h"
#include "../src/order.h"
#include "../src/settings.h"

static int failed;
#define CHECK(cond, what) do { if (cond) printf("PASS %s\n", what); else { printf("FAIL %s\n", what); failed++; } } while (0)

static Item *add(ItemList *l, const wchar_t *name, int group, ItemSource source)
{
    Item *it = items_push(l);
    lstrcpyW(it->name, name);
    wsprintfW(it->path, L"C:\\x\\%s", name);
    it->group = group;
    it->source = source;
    return it;
}

/* Полка как после первого запуска: три группы, никто ничего не переставлял. */
static void fill(ItemList *l)
{
    l->count = 0;
    add(l, L"Terraria", GROUP_GAMES, SRC_STEAM); add(l, L"Deadlock", GROUP_GAMES, SRC_STEAM);
    add(l, L"Portal 2", GROUP_GAMES, SRC_STEAM); add(l, L"Half-Life 2", GROUP_GAMES, SRC_DESKTOP);
    add(l, L"VS Code", GROUP_CODE, SRC_DESKTOP); add(l, L"Ghidra", GROUP_CODE, SRC_PIN);
    add(l, L"Firefox", GROUP_OTHER, SRC_DESKTOP); add(l, L"Discord", GROUP_OTHER, SRC_DESKTOP);
    add(l, L"setup.exe", GROUP_OTHER, SRC_NEW);
    order_apply(l);
    items_sort(l);
}

/* Имена группы по порядку, через запятую. */
static const wchar_t *names(const ItemList *l, int group)
{
    static wchar_t out[400];
    out[0] = 0;
    for (int i = 0; i < l->count; i++)
        if (l->items[i].group == group && l->items[i].source != SRC_NEW) {
            if (out[0]) lstrcatW(out, L",");
            lstrcatW(out, l->items[i].name);
        }
    return out;
}

#define P(name) L"C:\\x\\" name

int main(void)
{
    ItemList l = {0};
    settings_use_root(L"Software\\Polka.Test.Order");
    settings_delete_root();

    fill(&l);
    CHECK(!lstrcmpW(names(&l, GROUP_GAMES), L"Deadlock,Half-Life 2,Portal 2,Terraria"), "untouched group is alphabetical");
    CHECK(l.items[0].order == ORDER_NONE, "nobody has a place of their own yet");

    order_place(&l, P(L"Terraria"), GROUP_GAMES, P(L"Deadlock"));
    items_sort(&l);
    CHECK(!lstrcmpW(names(&l, GROUP_GAMES), L"Terraria,Deadlock,Half-Life 2,Portal 2"), "move to the front");
    CHECK(l.items[0].order == 0 && l.items[3].order == 3, "the whole group is numbered");
    CHECK(!lstrcmpW(names(&l, GROUP_CODE), L"Ghidra,VS Code") && !lstrcmpW(names(&l, GROUP_OTHER), L"Discord,Firefox"),
          "other groups stay alphabetical");

    order_place(&l, P(L"Terraria"), GROUP_GAMES, P(L"Portal 2"));
    items_sort(&l);
    CHECK(!lstrcmpW(names(&l, GROUP_GAMES), L"Deadlock,Half-Life 2,Terraria,Portal 2"), "move to the middle");
    order_place(&l, P(L"Deadlock"), GROUP_GAMES, NULL);
    items_sort(&l);
    CHECK(!lstrcmpW(names(&l, GROUP_GAMES), L"Half-Life 2,Terraria,Portal 2,Deadlock"), "no 'before' means the end");
    order_place(&l, P(L"Terraria"), GROUP_GAMES, P(L"Terraria"));
    items_sort(&l);
    CHECK(!lstrcmpW(names(&l, GROUP_GAMES), L"Half-Life 2,Terraria,Portal 2,Deadlock"), "'before itself' keeps the place");
    order_place(&l, P(L"Terraria"), GROUP_GAMES, P(L"Portal 2"));
    items_sort(&l);
    CHECK(!lstrcmpW(names(&l, GROUP_GAMES), L"Half-Life 2,Terraria,Portal 2,Deadlock"), "'before the next one' keeps the place");
    order_place(&l, P(L"Terraria"), GROUP_GAMES, L"C:\\x\\Nobody");
    items_sort(&l);
    CHECK(!lstrcmpW(names(&l, GROUP_GAMES), L"Half-Life 2,Portal 2,Deadlock,Terraria"), "unknown 'before' means the end");

    /* Запомнилось: тот же список, прочитанный заново, встаёт так же. */
    ItemList again = {0};
    fill(&again);
    CHECK(!lstrcmpW(names(&again, GROUP_GAMES), L"Half-Life 2,Portal 2,Deadlock,Terraria"), "the order survives a rescan");
    CHECK(items_same(&l, &again), "rescan gives exactly what is on screen");

    /* Новая игра, которую никто не расставлял, — в конец; несколько таких — по алфавиту. */
    add(&again, L"Balatro", GROUP_GAMES, SRC_STEAM);
    add(&again, L"Among Us", GROUP_GAMES, SRC_STEAM);
    order_apply(&again);
    items_sort(&again);
    CHECK(!lstrcmpW(names(&again, GROUP_GAMES), L"Half-Life 2,Portal 2,Deadlock,Terraria,Among Us,Balatro"),
          "newcomers go to the end, alphabetically");
    CHECK(!items_same(&l, &again), "a different list is noticed");

    /* В другую группу и сразу на своё место. */
    order_place(&l, P(L"Portal 2"), GROUP_CODE, P(L"VS Code"));
    items_sort(&l);
    CHECK(!lstrcmpW(names(&l, GROUP_CODE), L"Ghidra,Portal 2,VS Code"), "into another group, between its icons");
    CHECK(!lstrcmpW(names(&l, GROUP_GAMES), L"Half-Life 2,Deadlock,Terraria"), "and gone from the old group");

    /* Свежее из Загрузок своего места не получает и порядок «Остального» не портит. */
    order_place(&l, P(L"Firefox"), GROUP_OTHER, P(L"Discord"));
    items_sort(&l);
    const Item *fresh = items_find(&l, P(L"setup.exe"));
    CHECK(!lstrcmpW(names(&l, GROUP_OTHER), L"Firefox,Discord") && fresh && fresh->order == ORDER_NONE,
          "downloads are not numbered");
    /* Свежее, которое только что закрепили: в памяти оно ещё «Новое», но место ему уже запомнено. */
    order_place(&l, P(L"setup.exe"), GROUP_OTHER, P(L"Discord"));
    ItemList pinned = {0};
    fill(&pinned);
    Item *was_new = (Item *)items_find(&pinned, P(L"setup.exe"));
    was_new->source = SRC_PIN;                     /* при перечитывании оно уже обычный значок */
    order_apply(&pinned);
    items_sort(&pinned);
    CHECK(!lstrcmpW(names(&pinned, GROUP_OTHER), L"Firefox,setup.exe,Discord"), "a pinned download lands where it was dropped");

    /* Одинаковые имена — всегда в одном и том же порядке (иначе полка дёргалась бы). */
    ItemList twins = {0};
    Item *b = add(&twins, L"notepad", GROUP_OTHER, SRC_DESKTOP);
    Item *a = add(&twins, L"notepad", GROUP_OTHER, SRC_DESKTOP);
    lstrcpyW(a->path, L"C:\\a\\notepad.lnk");
    lstrcpyW(b->path, L"C:\\b\\notepad.lnk");
    items_sort(&twins);
    CHECK(!lstrcmpW(twins.items[0].path, L"C:\\a\\notepad.lnk"), "same names are ordered by path");

    order_reset();
    fill(&again);
    CHECK(!lstrcmpW(names(&again, GROUP_GAMES), L"Deadlock,Half-Life 2,Portal 2,Terraria") && again.items[0].order == ORDER_NONE,
          "reset: alphabetical again");

    settings_delete_root();
    items_free(&l); items_free(&again); items_free(&pinned); items_free(&twins);
    printf(failed ? "FAILED: %d\n" : "ALL OK\n", failed);
    return failed;
}
