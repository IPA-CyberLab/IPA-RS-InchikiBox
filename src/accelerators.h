#include "acceltable.h"
static AppItem *accelerator_item(u64 bar, unsigned command, AppMenu **owner) {
    if (!bar || window.control != bar)
        return 0;
    *owner = app_menu(bar);
    return *owner ? locate_command(owner, command, 0) : 0;
}
static void menu_accelerator(u64 hwnd, u64 bar, u32 code) {
    // Windows initializes the top-level drop even for a command in a
    // grandchild. A menu callback may change the tree or destroy the HWND.
    call_window(WmInitMenu, bar, 0);
    AppMenu *m;
    if (window.hwnd != hwnd || !accelerator_item(bar, code, &m))
        return;
    u64 popup = 0;
    while (m->parent) {
        popup = m->handle;
        m = app_menu(m->parent);
        if (!m)
            return;
    }
    if (popup) {
        unsigned i = 0;
        while (i < m->count && m->item[i].sub != popup)
            i++;
        if (m->handle != bar || i == m->count)
            return;
        call_window(WmInitMenuPopup, popup, i);
    }
    AppItem *item = accelerator_item(bar, code, &m);
    if (window.hwnd == hwnd && item && !(item->state & MenuDim) && !window.disabled &&
        !capture_window && !(window.style & MinimizedStyle))
        call_window(WmCommand, 0x10000u | code, 0);
    if (popup && window.hwnd == hwnd && app_menu(popup))
        call_window(WmUninitMenuPopup, popup, 0);
}
static void invoke_accel(u64 hwnd, unsigned command) {
    u64 bar = window.control;
    AppMenu *owner;
    AppItem *item = accelerator_item(bar, command, &owner);
    if (item) {
        menu_accelerator(hwnd, bar, command);
        return;
    } else if ((command & 0xf000) == 0xf000 && (window.style & SystemMenu)) {
        u64 system = menu_token(hwnd, 0);
        if (system && menu_find(&window_menu, command, 0)) {
            if (window.disabled || capture_window)
                return;
            call_window(WmInitMenu, system, 0);
            if (find_menu(system))
                call_window(WmInitMenuPopup, system, 0x10000);
            if (find_menu(system) && authorized_command(command))
                call_window(WmSystemCommand, command, 0x10000);
            return;
        }
    }
    call_window(WmCommand, 0x10000u | command, 0);
}
static u64 translate_key(u64 hwnd, KeyTable *table, u64 message, int ansi) {
    if (!hwnd || hwnd != window.hwnd)
        return error(1400);
    if (window.owner != running)
        return error(5);
    if (!message)
        return error(87);
    const u8 *msg = access_at(message, 48, R);
    u32 type = decode(msg + 8, 4), key = decode(msg + 16, 2);
    int character = type == Character || type == WmSysChar;
    if (!character && type != WmKeyDown && type != WmSysKeyDown)
        return 0;
    if (ansi && character && !ansi_key(key, &key))
        return 0;
    const u8 *state = queues[running].keys;
    unsigned mods = (state[16] & 128 ? AccelShift : 0) | (state[17] & 128 ? AccelControl : 0) |
                    (state[18] & 128 ? AccelAlt : 0);
    for (unsigned i = 0; i < table->count; i++) {
        KeyBinding b = table->entries[i];
        if (b.key != key || character == !!(b.flags & AccelVirtual))
            continue;
        unsigned mask = character ? AccelAlt : AccelShift | AccelControl | AccelAlt;
        if ((mods ^ b.flags) & mask)
            continue;
        invoke_accel(hwnd, b.command);
        return 1;
    }
    return 0;
}
static u64 accelerator_api(unsigned id, const u64 *a) {
    if (id == ApiLoadAcceleratorsW || id == ApiLoadAcceleratorsA) {
        UiResource r;
        if (!ui_resource(a[0], a[1], id == ApiLoadAcceleratorsW, AccelResource, &r))
            return 0;
        if (!r.size || r.size % 8)
            return error(13);
        return create_table(r.data, r.size / 8, r.address, 0);
    }
    if (id == ApiCreateAcceleratorTableW || id == ApiCreateAcceleratorTableA) {
        int n = (int)a[1];
        if (n <= 0 || !a[0])
            return error(87);
        if (n > AccelLimit)
            return error(8);
        return create_table(access_at(a[0], 6 * n, R), n, 0, id == ApiCreateAcceleratorTableA);
    }
    int translate = id == ApiTranslateAcceleratorW || id == ApiTranslateAcceleratorA;
    KeyTable *t = key_table(a[translate ? 1 : 0]);
    if (!t)
        return error(InvalidAccel);
    if (translate)
        return translate_key(a[0], t, a[2], id == ApiTranslateAcceleratorA);
    if (id == ApiDestroyAcceleratorTable) {
        if (--t->references)
            return 0;
        memset(t, 0, sizeof *t);
        return 1;
    }
    return copy_table(t, a[1], (int)a[2], id == ApiCopyAcceleratorTableA);
}
