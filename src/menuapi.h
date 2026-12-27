// A system menu belongs to one top-level HWND in this UI process. The
// public HMENU is a non-recycled token, never a host address. An item
// leaves the menu on DeleteMenu/RemoveMenu. It cannot name a submenu.
enum {
    InvalidMenu = 1401,
    ItemNotFound = 1456,
    MenuPosition = 0x400,
    MenuCount = 7,
    WmInitMenu = 0x116,
    WmInitMenuPopup = 0x117,
    WmUninitMenuPopup = 0x125,
    WmEnterMenuLoop = 0x211,
    WmExitMenuLoop = 0x212,
    WmMenuSelect = 0x11f,
    WmContextMenu = 0x7b,
    SystemMouseMenu = 0xf090
};
typedef struct {
    unsigned code, flags;
} SystemItem;
typedef struct {
    u64 hwnd, handle;
    unsigned count, context;
    SystemItem items[MenuCount];
} WindowMenu;
static WindowMenu window_menu;
static int publish_title_state(void);
static u64 finish_menu(unsigned choice, u32 point);
static struct {
    u64 hwnd, token;
    MenuPanel panel;
    unsigned opening, down;
} menu_input;
#include "menuobjects.h"
static void discard_menu(void) {
    memset(&window_menu, 0, sizeof window_menu);
}
static u64 menu_token(u64 hwnd, unsigned revert) {
    if (!window.hwnd || window.hwnd != hwnd)
        return error(1400);
    if (revert) {
        int drawn = window_menu.handle && desktop && workspace;
        discard_menu();
        if (menu_input.hwnd == hwnd)
            finish_menu(0, 0);
        else if (drawn)
            publish_title_state();
        return 0;
    }
    if (!(window.style & SystemMenu))
        return 0;
    WindowMenu *m = &window_menu;
    if (!m->handle) {
        if (menu_serial >= 0xffffu)
            return error(8);
        m->hwnd = hwnd;
        m->handle = 0x2c000000u | (++menu_serial << 4) | process_slot();
        static const SystemItem base[] = {{SystemRestore, 0},  {SystemMove, 0},
                                          {SystemSize, 0},     {SystemMinimize, 0},
                                          {SystemMaximize, 0}, {0, MenuSeparator | MenuDim},
                                          {SystemClose, 0}};
        _Static_assert(sizeof base == sizeof m->items, "window menu layout");
        m->count = MenuCount;
        memcpy(m->items, base, sizeof base);
    }
    return m->handle;
}
static WindowMenu *find_menu(u64 handle) {
    if (handle && handle == window_menu.handle && window_menu.hwnd == window.hwnd)
        return &window_menu;
    return 0;
}
static SystemItem *menu_find(WindowMenu *m, u32 key, int position) {
    if (position)
        return key < m->count ? &m->items[key] : 0;
    for (unsigned i = 0; i < m->count; i++)
        if (m->items[i].code == key)
            return &m->items[i];
    return 0;
}
static int authorized_command(unsigned code) {
    if (!window_menu.handle)
        return 1;
    SystemItem *item = menu_find(&window_menu, code, 0);
    return item && !(item->flags & MenuDim);
}
static void init_window_menu(WindowMenu *m) {
    int mini = !!(window.style & MinimizedStyle), zoom = !!(window.style & MaximizedStyle);
    for (unsigned i = 0; i < m->count; ++i) {
        SystemItem *item = m->items + i;
        int allow;
        switch (item->code) {
        case SystemRestore:
            allow = mini || zoom;
            break;
        case SystemMove:
            allow = !zoom;
            break;
        case SystemSize:
            allow = !zoom && !mini && (window.style & SizingBorder);
            break;
        case SystemMinimize:
            allow = !mini && (window.style & MinimizeBox);
            break;
        case SystemMaximize:
            allow = !zoom && (window.style & MaximizeBox);
            break;
        default:
            continue;
        }
        item->flags = (item->flags & ~MenuDim) | (allow ? 0 : MenuDim);
    }
}
static u32 menu_fail(u32 result, unsigned code) {
    last_error = code;
    return result;
}
// Predefined HBMMENU_POPUP_* pseudo-handles are ABI constants. No
// reference-system icons or resource pointers cross into guest memory.
static unsigned item_symbol(unsigned code) {
    switch (code) {
    case SystemClose:
        return 8;
    case SystemRestore:
        return 9;
    case SystemMaximize:
        return 10;
    case SystemMinimize:
        return 11;
    default:
        return 0;
    }
}
static int get_system_item(SystemItem *item, u64 addr) {
    enum {
        ItemState = 1,
        ItemId = 2,
        ItemSubmenu = 4,
        ItemData = 0x20,
        ItemBitmap = 0x80,
        ItemType = 0x100
    };
    u32 size = load(addr, 4);
    if (size != 80 && size != 72)
        return error(87);
    u8 *p = access_at(addr, size, R | W);
    u32 mask = decode(p + 4, 4);
    if (mask & ~(ItemState | ItemId | ItemSubmenu | ItemType | ItemBitmap | ItemData))
        return error(50);
    if (!item)
        return error(ItemNotFound);
    // Explicit Win64 MENUITEMINFOW offsets. The 72-byte layout ends at cch.
    if (mask & ItemType)
        encode(p + 8, 4, item->flags & MenuSeparator);
    if (mask & ItemState)
        encode(p + 12, 4, item->flags & ~MenuSeparator);
    if (mask & ItemId)
        encode(p + 16, 4, item->code);
    if (mask & ItemSubmenu)
        encode(p + 24, 8, 0);
    if (mask & ItemData)
        encode(p + 48, 8, 0);
    if (size == 80 && (mask & ItemBitmap))
        encode(p + 72, 8, item_symbol(item->code));
    return 1;
}
#include "appmenu.h"
#include "barinput.h"
#include "menugeometry.h"
static u64 menu_api(unsigned id, const u64 *a) {
    u64 handle = a[0];
    if (id == ApiCreateMenu || id == ApiCreatePopupMenu)
        return create_app_menu(id == ApiCreatePopupMenu);
    if (id == ApiSetMenu)
        return set_app_bar(a[0], a[1]);
    if (id == ApiGetSystemMenu)
        return menu_token(handle, (u32)a[1]);
    if (id == ApiGetMenu || id == ApiDrawMenuBar) {
        GuestWindow *owner = local_window(handle);
        if (!owner)
            return error(1400);
        if (owner->parent)
            return error(50);
        if (id == ApiGetMenu)
            return owner->control;
        if (owner->control && !publish_bar(owner->control))
            return 0;
        if (!publish_title_state())
            return 0;
        if (!owner->control || !has_caption(owner->style))
            last_error = 0;
        return 1;
    }
    AppMenu *app = app_menu(handle);
    if (id == ApiGetMenuContextHelpId || id == ApiSetMenuContextHelpId) {
        WindowMenu *system = find_menu(handle);
        if (!app && !system)
            return error(InvalidMenu);
        u32 *context = app ? &app->context : &system->context;
        if (id == ApiGetMenuContextHelpId)
            return *context;
        *context = a[1];
        return 1;
    }
    if (app)
        return app_menu_api(app, id, a);
    WindowMenu *m = find_menu(handle);
    if (id == ApiIsMenu)
        return m ? 1 : error(InvalidMenu);
    int minus = id == ApiGetMenuItemID || id == ApiGetMenuState || id == ApiGetMenuDefaultItem ||
                id == ApiGetMenuItemCount || id == ApiEnableMenuItem || id == ApiCheckMenuItem;
    if (!m)
        return menu_fail(minus ? ~0u : 0, InvalidMenu);
    if (id == ApiGetMenuItemCount)
        return m->count;
    u32 key = a[1];
    if (id == ApiGetMenuItemID || id == ApiGetSubMenu) {
        SystemItem *item = menu_find(m, key, 1);
        if (!item)
            return id == ApiGetSubMenu ? 0 : menu_fail(~0u, 87);
        return id == ApiGetSubMenu ? 0 : item->code;
    }
    u32 flags = a[2];
    if (id == ApiGetMenuItemInfoW)
        return get_system_item(menu_find(m, key, flags != 0), a[3]);
    if (id == ApiGetMenuDefaultItem) {
        for (unsigned i = 0; i < m->count; i++) {
            SystemItem item = m->items[i];
            if ((item.flags & MenuDefault) && (!(item.flags & MenuDim) || (flags & 1)))
                return key ? i : item.code;
        }
        return ~0u;
    }
    if (id == ApiSetMenuDefaultItem) {
        SystemItem *item = menu_find(m, key, flags != 0);
        for (unsigned i = 0; i < m->count; i++)
            m->items[i].flags &= ~MenuDefault;
        if (key == ~0u)
            return 1;
        if (!item || (item->flags & MenuSeparator))
            return 0;
        item->flags |= MenuDefault;
        return 1;
    }
    SystemItem *item = menu_find(m, key, flags & MenuPosition);
    if (!item)
        return minus ? ~0u : 0;
    switch (id) {
    case ApiGetMenuState:
        // The native flag word also marks the entries with system glyphs.
        return item->flags | (item_symbol(item->code) ? 0x20000000u : 0);
    case ApiEnableMenuItem: {
        u32 old = item->flags & MenuDim;
        item->flags = (item->flags & ~MenuDim) | (flags & MenuDim);
        return old;
    }
    case ApiDeleteMenu:
    case ApiRemoveMenu:
        for (unsigned i = item - m->items; i + 1 < m->count; ++i)
            m->items[i] = m->items[i + 1];
        m->count--;
        return 1;
    default:
        return menu_fail(minus ? ~0u : 0, 50);
    }
}

// The channel carries a selection of built-in actions. All drawing and
// screen clipping stays in the broker. No guest pointers or strings.
static const unsigned system_codes[SystemRows] = {
    SystemRestore, SystemMove, SystemSize, SystemMinimize, SystemMaximize, 0, SystemClose};
static void mask_window_menu(MenuPanel *panel) {
    unsigned mask = 0, disabled = 0;
    for (unsigned i = 0; i < SystemRows; i++) {
        SystemItem *item = menu_find(&window_menu, system_codes[i], 0);
        if (!item)
            continue;
        mask |= 1u << i;
        if (item->flags & MenuDim)
            disabled |= 1u << i;
    }
    panel->mask = window_menu.handle ? mask : MenuMask;
    panel->disabled = disabled;
    if (panel->selected && !(panel->mask & (1u << (panel->selected - 1))))
        panel->selected = 0;
}
static int publish_title_state(void) {
    int showing = menu_input.hwnd && menu_input.hwnd == window.hwnd;
    MenuPanel view = showing ? menu_input.panel : (MenuPanel){0};
    mask_window_menu(&view);
    if (showing) {
        view.rect = menu_bounds(view.mask, view.rect.x, view.rect.y);
        menu_input.panel = view;
    }
    Message req = {.op = SetWindowMenu,
                   .value = window.hwnd,
                   .a = view.mask | (view.disabled << 8) | view.selected << 16,
                   .b = pair16(view.rect.x, view.rect.y),
                   .c = showing};
    return !!rpc(&req);
}
