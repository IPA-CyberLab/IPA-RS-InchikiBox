// Original Win64 menus and text only. Handle identity is reduced to
// equality or liveness before a record is written.
#include "../sybase/api.h"
API H CreateMenu(void);
API H CreatePopupMenu(void);
API int DestroyMenu(H);
API int AppendMenuW(H, U, Word, const W *);
API int InsertMenuW(H, U, U, Word, const W *);
API int ModifyMenuW(H, U, U, Word, const W *);
API U CheckMenuItem(H, U, U);
API int CheckMenuRadioItem(H, U, U, U, U);
API int GetMenuStringW(H, U, W *, int, U);
API int InsertMenuItemW(H, U, int, const MenuItem *);
API int SetMenuItemInfoW(H, U, int, const MenuItem *);
API int GetMenuInfo(H, void *);
API int SetMenuInfo(H, const void *);
API int SetMenu(H, H);
enum {
    Checked = 8,
    Nested = 16,
    Divider = 0x800,
    Radio = 0x200,
    ReadState = 1,
    ReadId = 2,
    ReadSub = 4,
    ReadData = 32,
    ReadString = 64,
    ReadType = 256,
    BasicMask = ReadType | ReadState | ReadData | ReadString | ReadId | ReadSub
};
static H make_menu(int popup) {
    H m = popup ? CreatePopupMenu() : CreateMenu();
    CHECK(m, 61);
    return m;
}
static void populate(H m) {
    CHECK(AppendMenuW(m, 0, 101, L"開く(&O)") && AppendMenuW(m, Checked, 102, L"作業") &&
              AppendMenuW(m, Divider, 0, 0) && AppendMenuW(m, Gray, 103, L"保存"),
          62);
}
static void menu_entries(H m) {
    OBS(GetMenuItemCount(m));
    for (int i = 0; i < 5; i++) {
        OBS(GetMenuItemID(m, i));
        OBS(GetMenuState(m, i, ByPos));
        OBS(GetMenuStringW(m, i, 0, 0, ByPos));
    }
}
static void menu_details(H m, U key, U byPos, U size, U mask, int length) {
    W text[10];
    for (U i = 0; i < COUNT(text); i++)
        text[i] = 0x2d2d;
    MenuItem info;
    info.size = size;
    info.mask = mask;
    info.type = info.state = info.id = MARK;
    info.sub = 0;
    info.data = 0x123456789abcdef0ull;
    info.text = length < 0 ? 0 : text;
    info.cch = length < 0 ? 8 : length;
    OBS(GetMenuItemInfoW(m, key, byPos, &info));
    note(info.type);
    note(info.state);
    note(info.id);
    note(info.sub != 0);
    both(info.data);
    note(info.text == text);
    note(info.cch);
    for (U i = 0; i < COUNT(text); i += 2)
        note(text[i] | (U)text[i + 1] << 16);
}
static inline void custom_lifetime(int popup) {
    H m = make_menu(popup);
    OBS(IsMenu(m));
    OBS(GetMenuItemCount(m));
    OBS(GetMenuItemID(m, 0));
    OBS(GetSubMenu(m, 0) != 0);
    OBS(GetMenuState(m, 0, ByPos));
    OBS(GetMenuStringW(m, 0, 0, 0, ByPos));
    OBS(GetMenuDefaultItem(m, 0, 1));
    populate(m);
    menu_entries(m);
    OBS(GetMenuState(m, 101, 0));
    OBS(GetMenuState(m, 0, 0));
    OBS(GetMenuState(m, 103, 0));
    OBS(DestroyMenu(m));
    OBS(IsMenu(m));
    OBS(GetMenuItemCount(m));
    OBS(DestroyMenu(m));
    H next = make_menu(popup);
    OBS(next != m);
    OBS(IsMenu(m));
    OBS(DestroyMenu(next));
    done();
}
static inline void flags(U mode, int empty) {
    H m = make_menu(1);
    OBS(AppendMenuW(m, mode, 444, empty == 2 ? 0 : empty ? L"" : L"表示"));
    menu_entries(m);
    menu_details(m, 0, 1, 80, BasicMask, 10);
    OBS(CheckMenuItem(m, 0, ByPos | Checked));
    OBS(GetMenuState(m, 0, ByPos));
    OBS(SetMenuDefaultItem(m, 0, 1));
    OBS(GetMenuDefaultItem(m, 1, 1));
    OBS(EnableMenuItem(m, 0, ByPos | 2));
    OBS(GetMenuState(m, 0, ByPos));
    OBS(EnableMenuItem(m, 0, ByPos | 1));
    OBS(GetMenuState(m, 0, ByPos));
    OBS(EnableMenuItem(m, 0, ByPos));
    OBS(GetMenuState(m, 0, ByPos));
    OBS(DestroyMenu(m));
    done();
}
static inline void strings(U key, U mode) {
    H m = make_menu(1);
    populate(m);
    OBS(GetMenuStringW(m, key, 0, 0, mode));
    for (int cap = 0; cap <= 8; cap++) {
        W text[10];
        for (U i = 0; i < COUNT(text); i++)
            text[i] = 0x4141;
        OBS(GetMenuStringW(m, key, text, cap, mode));
        for (U i = 0; i < COUNT(text); i += 2)
            note(text[i] | (U)text[i + 1] << 16);
    }
    OBS(DestroyMenu(m));
    done();
}
static inline void retrieve(U key, U pos, U size, U mask) {
    H m = make_menu(1);
    populate(m);
    menu_details(m, key, pos, size, mask, -1);
    menu_details(m, key, pos, size, mask, 0);
    menu_details(m, key, pos, size, mask, 1);
    menu_details(m, key, pos, size, mask, 4);
    menu_details(m, key, pos, size, mask, 10);
    OBS(DestroyMenu(m));
    done();
}
static inline void alter(U mode, U key, int change) {
    H m = make_menu(1);
    populate(m);
    OBS(SetMenuDefaultItem(m, 102, 0));
    if (change)
        OBS(ModifyMenuW(m, key, mode | Checked | Disabled, 901, L"変更"));
    else
        OBS(InsertMenuW(m, key, mode | Checked | Disabled, 901, L"項目"));
    menu_entries(m);
    OBS(GetMenuDefaultItem(m, 1, 1));
    OBS(GetMenuDefaultItem(m, 0, 1));
    OBS(GetMenuState(m, 901, 0));
    OBS(DeleteMenu(m, 901, 0));
    OBS(RemoveMenu(m, 0, ByPos));
    menu_entries(m);
    OBS(DestroyMenu(m));
    done();
}
static inline void checks(U mode, U start, U end, U item) {
    H m = make_menu(1);
    populate(m);
    OBS(CheckMenuRadioItem(m, start, end, item, mode));
    menu_entries(m);
    for (U i = 0; i < 4; i++) {
        MenuItem info;
        info.size = 80;
        info.mask = ReadType | ReadState;
        OBS(GetMenuItemInfoW(m, i, 1, &info));
        note(info.type);
        note(info.state);
    }
    OBS(CheckMenuItem(m, item, mode | Checked));
    OBS(GetMenuState(m, item, mode));
    OBS(CheckMenuItem(m, item, mode));
    OBS(GetMenuState(m, item, mode));
    OBS(CheckMenuItem(m, 4000, mode));
    OBS(DestroyMenu(m));
    done();
}
static inline void nested(int action) {
    H bar = make_menu(0), sub = make_menu(1), leaf = make_menu(1);
    populate(leaf);
    OBS(AppendMenuW(sub, 0, 9, L"最近"));
    OBS(AppendMenuW(sub, Nested, (Word)leaf, L"一覧"));
    OBS(AppendMenuW(bar, Nested, (Word)sub, L"文書"));
    OBS(AppendMenuW(bar, 0, 10, L"終了"));
    OBS(GetSubMenu(bar, 0) == sub);
    OBS(GetSubMenu(sub, 1) == leaf);
    OBS(GetMenuItemID(bar, 0));
    OBS(GetMenuItemID(sub, 1));
    OBS(GetMenuState(bar, 0, ByPos));
    OBS(GetMenuState(sub, 1, ByPos));
    OBS(GetMenuState(bar, 102, 0));
    OBS(GetMenuStringW(bar, 102, 0, 0, 0));
    OBS(CheckMenuItem(bar, 101, Checked));
    OBS(GetMenuState(leaf, 101, 0));
    OBS(EnableMenuItem(bar, 102, Disabled));
    OBS(GetMenuState(leaf, 102, 0));
    OBS(SetMenuDefaultItem(bar, 102, 0));
    OBS(GetMenuDefaultItem(leaf, 0, 1));
    OBS(DeleteMenu(bar, 103, 0));
    OBS(GetMenuItemCount(leaf));
    if (action == 0)
        OBS(DeleteMenu(bar, 0, ByPos));
    if (action == 1)
        OBS(RemoveMenu(bar, 0, ByPos));
    if (action == 2)
        OBS(DestroyMenu(sub));
    if (action == 3)
        OBS(ModifyMenuW(bar, 0, ByPos, 55, L"閉じる"));
    OBS(GetSubMenu(bar, 0) == sub);
    OBS(GetMenuItemCount(bar));
    OBS(IsMenu(sub));
    OBS(IsMenu(leaf));
    OBS(DestroyMenu(bar));
    OBS(IsMenu(sub));
    OBS(IsMenu(leaf));
    if (IsMenu(sub))
        DestroyMenu(sub);
    if (IsMenu(leaf))
        DestroyMenu(leaf);
    done();
}
static inline void item_change(int insert, U mask, U size) {
    H m = make_menu(1);
    populate(m);
    W label[] = L"新規";
    MenuItem info;
    info.size = size;
    info.mask = mask;
    info.type = Radio;
    info.state = Checked | Disabled;
    info.id = 510;
    info.sub = 0;
    info.data = 0xa321bcdedcba7890ull;
    info.text = label;
    info.cch = 1;
    if (insert)
        OBS(InsertMenuItemW(m, 1, 1, &info));
    else
        OBS(SetMenuItemInfoW(m, 102, 0, &info));
    label[0] = 0x3000;
    OBS(GetMenuItemCount(m));
    menu_details(m, 1, 1, 80, BasicMask, 10);
    OBS(GetMenuState(m, 1, ByPos));
    OBS(GetMenuState(m, 510, 0));
    OBS(GetMenuState(m, 102, 0));
    OBS(GetMenuDefaultItem(m, 0, 1));
    OBS(DestroyMenu(m));
    done();
}
typedef struct {
    U size, mask, style, height;
    H brush;
    U context;
    Word data;
} MenuInfo;
_Static_assert(sizeof(MenuInfo) == 40, "MENUINFO Win64");
static void menu_snapshot(H m, U size) {
    MenuInfo i;
    i.size = size;
    i.mask = 31;
    i.style = i.height = i.context = MARK;
    i.brush = 0;
    i.data = 0x55aa555678ULL;
    OBS(GetMenuInfo(m, &i));
    note(i.style);
    note(i.height);
    note(i.context);
    note(i.brush != 0);
    both(i.data);
}
static inline void menu_object(U size, U mask) {
    H m = make_menu(0), child = make_menu(1);
    OBS(AppendMenuW(m, Nested, (Word)child, L"項目"));
    menu_snapshot(m, size);
    MenuInfo i;
    i.size = size;
    i.mask = mask;
    i.style = 0x08000000;
    i.height = 75;
    i.brush = 0;
    i.context = 32;
    i.data = 0x1234abcde9876543ull;
    OBS(SetMenuInfo(m, &i));
    menu_snapshot(m, size);
    menu_snapshot(child, size);
    menu_snapshot(m, 40);
    OBS(DestroyMenu(m));
    done();
}
static void rect_menu(H h, H m) {
    Rect r;
    OBS(GetMenu(h) == m);
    OBS(IsMenu(m));
    CHECK(GetClientRect(h, &r), 63);
    add_rect(&r);
    CHECK(GetWindowRect(h, &r), 64);
    add_rect(&r);
}
static inline void attach(U style, int use_create, int detach) {
    H bar = make_menu(0), sub = make_menu(1);
    populate(sub);
    CHECK(AppendMenuW(bar, Nested, (Word)sub, L"編集") && AppendMenuW(bar, 0, 10, L"閉じる"), 65);
    setup(parent_name, basic, 0, 0);
    H h = CreateWindowExW(0, parent_name, L"作業の記録", style, 64, 48, 420, 260, 0,
                          use_create ? bar : 0, owner(), 0);
    CHECK(h, 66);
    rect_menu(h, bar);
    OBS(SetMenu(h, bar));
    rect_menu(h, bar);
    OBS(DrawMenuBar(h));
    rect_menu(h, bar);
    if (detach) {
        OBS(SetMenu(h, 0));
        rect_menu(h, bar);
    }
    OBS(DestroyWindow(h));
    OBS(IsMenu(bar));
    OBS(IsMenu(sub));
    if (IsMenu(bar))
        DestroyMenu(bar);
    CHECK(UnregisterClassW(parent_name, owner()), 67);
    done();
}
