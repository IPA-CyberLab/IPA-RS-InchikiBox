API H LoadAcceleratorsW(H, const W *);
API int TranslateAcceleratorW(H, H, Message *);
API int CopyAcceleratorTableW(H, void *, int);
API int DestroyAcceleratorTable(H);
typedef struct {
    int x, y;
} ProbePoint;
API int GetMenuItemRect(H, H, U, Rect *);
API int MenuItemFromPoint(H, H, ProbePoint);
static H shortcuts;
#ifdef CARD_CONTEXT
static H context_root;
#endif
static H popup_history[3];
static U depth;
static void open_resources(H instance) {
    shortcuts = LoadAcceleratorsW(instance, L"CARDKEYS");
    CHECK(shortcuts && CopyAcceleratorTableW(shortcuts, 0, 0) == 5, 87);
    bar = GetMenu(main_window);
    file_menu = GetSubMenu(bar, 0);
    edit_menu = GetSubMenu(bar, 1);
    view_menu = GetSubMenu(GetSubMenu(GetSubMenu(bar, 2), 0), 0);
    CHECK(bar && file_menu && edit_menu && view_menu && GetMenuItemID(view_menu, 3) == Starred, 88);
    CHECK(SetMenuDefaultItem(file_menu, StoreCard, 0), 89);
    static MenuInfo info;
    info.size = sizeof info;
    info.mask = 16;
    info.style = 0x08000000;
    CHECK(SetMenuInfo(edit_menu, &info), 90);
}
static void check_item(U index) {
    Rect r;
    CHECK(GetMenuItemRect(main_window, bar, index, &r), 91);
    ProbePoint p = {(r.x + r.right) / 2, (r.y + r.bottom) / 2};
    CHECK(MenuItemFromPoint(main_window, bar, p) == (int)index, 92);
}
static void check_tracking(U msg, H menu, Word index) {
    if (msg == 0x117 && !(index >> 16)) {
        H parent = depth ? popup_history[depth - 1] : bar;
#ifdef CARD_CONTEXT
        if (!depth && context_root)
            CHECK(menu == context_root && !index, 102);
        else
#endif
            CHECK(depth < 3 && GetSubMenu(parent, (W)index) == menu, 93);
        popup_history[depth++] = menu;
    } else if (msg == 0x125 && depth)
        CHECK(popup_history[--depth] == menu, 94);
    else if (msg == 0x212)
        CHECK(depth == 0, 95);
}
