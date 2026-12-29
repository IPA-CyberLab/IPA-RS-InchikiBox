enum { MenuDim = 3, MenuSeparator = 0x800, MenuDefault = 0x1000 };
static unsigned menu_serial;
// Application-owned HMENU objects live solely in the UI process. The owner
// graph is a forest. One slot may be reused, but its handle never is.
enum {
    AppMenus = 16,
    AppRows = 32,
    AppLabelBytes = 192,
    MenuChecked = 8,
    MenuPopup = 16,
    MenuRadio = 0x200,
    ReadMenuState = 1,
    ReadMenuId = 2,
    ReadSubMenu = 4,
    ReadMenuChecks = 8,
    ReadMenuData = 32,
    ReadMenuString = 64,
    ReadMenuBitmap = 128,
    ReadMenuType = 256
};
typedef struct {
    u64 sub, data;
    u32 code, kind, state, length;
    u8 text[AppLabelBytes];
} AppItem;
typedef struct {
    u64 handle, parent, data;
    u32 style, height, context, count;
    int popup, retired, measured;
    AppItem item[AppRows];
} AppMenu;
// Backed by the process's private WorkerMemory. No broker or
// non-executing image inspector needs space for an HMENU tree.
static AppMenu *app_menus;
static AppMenu *menu_object(u64 handle) {
    if (!handle)
        return 0;
    for (unsigned i = 0; i < AppMenus; ++i)
        if (app_menus[i].handle == handle)
            return &app_menus[i];
    return 0;
}
// A menu may lose its public handle before its owner releases the
// final reference. Reclamation must still reach the entire subtree.
static AppMenu *app_menu(u64 handle) {
    AppMenu *m = menu_object(handle);
    return m && !m->retired ? m : 0;
}
static u64 create_app_menu(int popup) {
    for (unsigned i = 0; i < AppMenus; i++) {
        AppMenu *m = &app_menus[i];
        if (m->handle)
            continue;
        if (menu_serial >= 0xffffu)
            break;
        m->popup = popup;
        m->handle = 0x2d000000u | (++menu_serial << 4) | process_slot();
        return m->handle;
    }
    return error(8);
}
static void free_menu_tree(AppMenu *m) {
    for (unsigned i = 0; i < m->count; i++) {
        AppMenu *child = menu_object(m->item[i].sub);
        if (child)
            free_menu_tree(child);
    }
    memset(m, 0, sizeof *m);
}
