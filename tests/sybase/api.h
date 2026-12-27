// Only structural observations on the test process's own menu. No
// installed text, images, arbitrary handles or pointer values are exported.
#include "../ncbase/api.h"
API H GetSystemMenu(H, int);
API H GetMenu(H);
API int IsMenu(H);
API int GetMenuItemCount(H);
API U GetMenuItemID(H, int);
API U GetMenuState(H, U, U);
API H GetSubMenu(H, int);
API U GetMenuDefaultItem(H, U, U);
API int SetMenuDefaultItem(H, U, U);
API int EnableMenuItem(H, U, U);
API int DeleteMenu(H, U, U);
API int RemoveMenu(H, U, U);
API int DrawMenuBar(H);
API int GetMenuItemInfoW(H, U, int, void *);
enum {
    ByPos = 0x400,
    Gray = 1,
    Disabled = 2,
    Reset = 0xf120,
    Move = 0xf010,
    Size = 0xf000,
    Minimize = 0xf020,
    Maximize = 0xf030,
    Close = 0xf060,
    InitPopup = 0x117
};
static inline void essentials(H h, H m) {
    OBS(GetMenu(h) != 0);
    OBS(IsMenu(m));
    OBS(GetMenuItemCount(m));
    OBS(GetMenuDefaultItem(m, 0, 0));
    OBS(GetMenuDefaultItem(m, 1, 1));
}
static inline void list(H m) {
    for (int i = 0; i < 8; i++) {
        OBS(GetMenuItemID(m, i));
        OBS(GetMenuState(m, i, ByPos));
        OBS(GetSubMenu(m, i) != 0);
    }
}
static inline void commands(H m) {
    const U ids[] = {Reset, Move, Size, Minimize, Maximize, Close, 0, 0x1f};
    for (U i = 0; i < COUNT(ids); i++)
        OBS(GetMenuState(m, ids[i], 0));
}
static inline void inspect(U style, U ex, U show, int init) {
    H h = framed(style, ex, basic);
    if (show)
        ShowWindow(h, show);
    SetLastError(MARK);
    H m = GetSystemMenu(h, 0);
    note(m != 0);
    note(GetLastError());
    OBS(GetSystemMenu(h, 0) == m);
    if (init && m)
        OBS(SendMessageW(h, InitPopup, (Word)m, 0x10000));
    essentials(h, m);
    list(m);
    commands(m);
    finish_frame(h);
}
static inline void lifetime(int first) {
    H h = framed(MainStyle, 0, basic);
    if (first)
        OBS(GetSystemMenu(h, 1) != 0);
    H m = GetSystemMenu(h, 0);
    OBS(IsMenu(m));
    OBS(GetSystemMenu(h, 0) == m);
    OBS(GetSystemMenu(h, 1) != 0);
    OBS(IsMenu(m));
    OBS(GetMenuItemCount(m));
    H next = GetSystemMenu(h, 0);
    OBS(next != 0);
    OBS(next == m);
    essentials(h, next);
    CHECK(DestroyWindow(h), 80);
    OBS(IsMenu(next));
    OBS(GetMenuItemCount(next));
    OBS(GetMenu(h) != 0);
    OBS(GetSystemMenu(h, 0) != 0);
    OBS(GetSystemMenu(h, 1) != 0);
    OBS(DrawMenuBar(h));
    CHECK(UnregisterClassW(parent_name, owner()), 81);
    done();
}
static inline void change(U item, U how) {
    H h = framed(MainStyle, 0, basic);
    H m = GetSystemMenu(h, 0);
    U modes[] = {Gray, Gray, Disabled, Disabled | Gray, 0, 0};
    for (U i = 0; i < COUNT(modes); i++) {
        OBS(EnableMenuItem(m, item, how | modes[i]));
        OBS(GetMenuState(m, item, how));
        OBS(GetMenuState(m, Close, 0));
    }
    OBS(EnableMenuItem(m, item, how | Gray));
    OBS(DrawMenuBar(h));
    OBS(SendMessageW(h, InitPopup, (Word)m, 0x10000));
    OBS(GetMenuState(m, item, how));
    commands(m);
    OBS(GetSystemMenu(h, 1) != 0);
    H again = GetSystemMenu(h, 0);
    commands(again);
    finish_frame(h);
}
static inline void erase_item(U item, U flags, int remove) {
    H h = framed(MainStyle, 0, basic);
    H m = GetSystemMenu(h, 0);
    if (remove) {
        OBS(RemoveMenu(m, item, flags));
    } else {
        OBS(DeleteMenu(m, item, flags));
    }
    essentials(h, m);
    list(m);
    commands(m);
    OBS(EnableMenuItem(m, Close, Gray));
    OBS(DrawMenuBar(h));
    OBS(GetSystemMenu(h, 1) != 0);
    H again = GetSystemMenu(h, 0);
    OBS(GetMenuItemCount(again));
    OBS(GetMenuState(again, Close, 0));
    finish_frame(h);
}
static inline void def_item(U item, U by_pos) {
    H h = framed(MainStyle, 0, basic);
    H m = GetSystemMenu(h, 0);
    essentials(h, m);
    OBS(SetMenuDefaultItem(m, item, by_pos));
    essentials(h, m);
    commands(m);
    OBS(EnableMenuItem(m, item, Gray | (by_pos ? ByPos : 0)));
    OBS(GetMenuDefaultItem(m, 0, 1));
    essentials(h, m);
    OBS(SetMenuDefaultItem(m, ~0u, 0));
    essentials(h, m);
    finish_frame(h);
}
typedef struct {
    U size, mask, type, state, id;
    H sub, checked, unchecked;
    Word data;
    W *text;
    U cch;
    H bitmap;
} MenuItem;
_Static_assert(sizeof(MenuItem) == 80, "Win64 MENUITEMINFOW");
static inline void item_info(int by_pos, U size) {
    H h = framed(MainStyle, 0, basic);
    H m = GetSystemMenu(h, 0);
    const U ids[] = {Reset, Move, Size, Minimize, Maximize, 0, Close, 0x5e};
    for (U i = 0; i < COUNT(ids); i++) {
        MenuItem info;
        info.size = size;
        info.mask = 0x187; // ftype, state, ID, submenu and bitmap. No string.
        info.type = info.state = info.id = MARK;
        info.sub = info.bitmap = 0;
        OBS(GetMenuItemInfoW(m, by_pos ? i : ids[i], by_pos, &info));
        note(info.type);
        note(info.state);
        note(info.id);
        note(info.sub != 0);
        note(info.bitmap != 0);
    }
    finish_frame(h);
}
