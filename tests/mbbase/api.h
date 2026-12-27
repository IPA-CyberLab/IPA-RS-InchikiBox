// Compare screen-coordinate relationships and ownership. Glyph widths
// are measured by the rendering environment, not assumed from a font.
#include "../msbase/api.h"
typedef struct {
    U size;
    Rect rect;
    H menu, popup;
    U flags;
} BarInfo;
API H GetActiveWindow(void);
_Static_assert(sizeof(BarInfo) == 48 && sizeof(Point) == 8, "Win64 MENUBARINFO and POINT");
API int GetMenuBarInfo(H, int, int, BarInfo *);
API int GetMenuItemRect(H, H, U, Rect *);
API int MenuItemFromPoint(H, H, Point);
static H bar, drop;
static void make_bar(void) {
    bar = make_menu(0);
    drop = make_menu(1);
    CHECK(AppendMenuW(drop, 0, 91, L"返信") && AppendMenuW(drop, Checked, 92, L"表示"), 71);
    CHECK(AppendMenuW(bar, Nested, (Word)drop, L"文書(&F)") &&
              AppendMenuW(bar, Gray, 22, L"送る") && AppendMenuW(bar, 0, 23, L"閉じる"),
          72);
}
static H open_bar(U mode) {
    make_bar();
    setup(parent_name, basic, 0, 0);
    H h = CreateWindowExW(0, parent_name, L"項目の座標", MainStyle, 58, 49, 418, 233, 0,
                          mode == 3 ? 0 : bar, owner(), 0);
    CHECK(h, 73);
    if (mode != 2)
        ShowWindow(h, 8);
    if (mode == 1)
        CHECK(MoveWindow(h, 123, 101, 498, 313, 0), 74);
    if (mode == 4)
        CHECK(SetMenu(h, 0), 75);
    return h;
}
static void end_geometry(H h) {
    if (!GetMenu(h))
        DestroyMenu(bar);
    finish_frame(h);
}
static void item_bounds(H h, H m, U index, U mode) {
    Rect r = {1, 2, 3, 4};
    SetLastError(MARK);
    int ok = GetMenuItemRect(mode == 5 ? 0 : h, m, index, &r);
    note(ok);
    note(GetLastError());
    if (!ok) {
        add_rect(&r);
        return;
    }
    Rect outer;
    CHECK(GetWindowRect(h, &outer), 76);
    note(r.x >= outer.x && r.right <= outer.right);
    note(r.y - outer.y);
    note(r.bottom - r.y);
    note(r.right > r.x);
    note(r.x == outer.x + 8);
    int x = (r.x + r.right) / 2, y = (r.y + r.bottom) / 2;
    const Point points[] = {{x, y},        {r.x, r.y},   {r.right - 1, r.bottom - 1},
                            {r.x - 1, y},  {r.right, y}, {x, r.y - 1},
                            {x, r.bottom}, {0, 0}};
    for (U i = 0; i < COUNT(points); ++i)
        OBS(MenuItemFromPoint(mode == 5 ? 0 : h, m, points[i]));
    for (U i = 0; i < COUNT(points); ++i) {
        U pt = (W)points[i].x | ((U)points[i].y << 16);
        note(SendMessageW(h, NcHit, 0, pt));
    }
}
static inline void item_geometry(U mode, U index, U child) {
    H h = open_bar(mode);
    item_bounds(h, child ? drop : bar, index, mode);
    if (mode == 0) {
        CHECK(RemoveMenu(bar, 1, ByPos) && DrawMenuBar(h), 77);
        item_bounds(h, child ? drop : bar, index, mode);
    }
    end_geometry(h);
}
static void bar_details(H h, int object, int index, U size) {
    BarInfo b;
    b.size = size;
    b.rect = (Rect){1, 2, 3, 4};
    b.menu = b.popup = 0;
    b.flags = 0;
    SetLastError(MARK);
    int ok = GetMenuBarInfo(h, object, index, &b);
    note(ok);
    note(GetLastError());
    note(b.size);
    note(b.menu == bar ? 1 : b.menu == drop ? 2 : b.menu ? 3 : 0);
    note(b.popup != 0);
    note(b.flags & 3);
    if (!ok) {
        add_rect(&b.rect);
        return;
    }
    Rect outer;
    CHECK(GetWindowRect(h, &outer), 78);
    Rect r = b.rect;
    note(r.x == outer.x + 8);
    note(r.y - outer.y);
    note(r.bottom - r.y);
    note(r.right > r.x);
    note(r.right == outer.right - 8);
    Point center = {(r.x + r.right) / 2, (r.y + r.bottom) / 2};
    note(SendMessageW(h, NcHit, 0, (W)center.x | ((U)center.y << 16)));
}
static inline void bar_geometry(U mode, int object, U size) {
    H h = open_bar(mode);
    for (int i = 0; i <= 4; i++)
        bar_details(h, object, i, size);
    end_geometry(h);
}
static inline void active_move(U show, U styled) {
    H h = framed(styled ? MainStyle : Popup, 0, basic);
    ShowWindow(h, show);
    OBS(GetActiveWindow() == h);
    for (int draw = 0; draw < 2; draw++) {
        OBS(MoveWindow(h, 40, 24, 203, 109, draw));
        OBS(MoveWindow(h, -12, 10, 213, 113, draw));
        OBS(MoveWindow(h, 62, 53, 213, 113, draw));
        OBS(MoveWindow(h, 62, 53, 190, 107, draw));
    }
    finish_frame(h);
}
