// Only windows and menus created by this process. Sample points across
// the owner as well as outside its frame, without sending system input.
#include "../mbbase/api.h"
API H LoadMenuIndirectW(const void *);
static inline void hidden_hits(U mode, U kind) {
    H h = open_bar(mode);
    H m = kind == 0 ? drop : kind == 1 ? make_menu(1) : bar;
    if (kind == 1)
        CHECK(AppendMenuW(m, 0, 291, L"設定"), 73);
    Rect r;
    CHECK(GetWindowRect(h, &r), 74);
    int w = r.right - r.x, height = r.bottom - r.y;
    int xs[] = {-1, 0, 2, 7, 8, 19, w / 2, w - 1, w};
    int ys[] = {-1, 0, 29, 31, 50, 51, 78, height - 1, height};
    SetLastError(MARK);
    for (U i = 0; i < COUNT(ys); i++)
        for (U j = 0; j < COUNT(xs); j++)
            note(MenuItemFromPoint(h, m, (Point){r.x + xs[j], r.y + ys[i]}));
    note(GetLastError());
    if (kind == 1)
        CHECK(DestroyMenu(m), 75);
    end_geometry(h);
}
static inline void closed_items(U mode, U kind) {
    H h = open_bar(mode);
    H m = kind == 0 ? drop : kind == 1 ? make_menu(1) : bar;
    if (kind == 1)
        CHECK(AppendMenuW(m, 0, 291, L"設定"), 73);
    Rect outer;
    CHECK(GetWindowRect(h, &outer), 74);
    for (int pass = 0; pass < 2; pass++) {
        for (U which = 0; which < 4; which++) {
            Rect r = {1, 2, 3, 4};
            SetLastError(MARK);
            int ok = GetMenuItemRect(pass ? 0 : h, m, which, &r);
            note(ok);
            note(GetLastError());
            if (ok) {
                note(r.x == outer.x + 8);
                note(r.y - outer.y);
                note(r.right > r.x);
                note(r.bottom - r.y);
            } else
                add_rect(&r);
        }
    }
    if (kind == 1)
        CHECK(DestroyMenu(m), 75);
    end_geometry(h);
}
static inline void popup_identity(int from_template) {
    static const W words[] = {0, 0, 0x90, 'M', 0, 0x90, 'N', 0, 0x80, 33, 'C', 0};
    H root = from_template ? LoadMenuIndirectW(words) : make_menu(0);
    CHECK(root, 76);
    if (!from_template) {
        H a = make_menu(1), b = make_menu(1);
        CHECK(AppendMenuW(b, 0, 33, L"C") && AppendMenuW(a, Nested, (Word)b, L"N") &&
                  AppendMenuW(root, Nested, (Word)a, L"M"),
              77);
    }
    H m = root;
    for (int i = 0; i < 2; i++) {
        H child = GetSubMenu(m, 0);
        CHECK(child && child != m, 78);
        MenuItem info;
        info.size = sizeof info;
        info.mask = ReadId | ReadSub;
        info.sub = 0;
        info.id = MARK;
        OBS(GetMenuItemInfoW(m, 0, 1, &info));
        note(info.sub == child);
        note(info.id == (U)(Word)child);
        note(info.id == 0);
        OBS(GetMenuItemID(m, 0));
        m = child;
    }
    OBS(GetMenuItemID(m, 0));
    OBS(DestroyMenu(root));
    done();
}
