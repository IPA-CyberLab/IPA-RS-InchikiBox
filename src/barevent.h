// Track one menu on the owning UI thread. All values surviving an
// application callback are handles, indices or immutable copies.
enum { WmMenuCommand = 0x126, WmBarCommand = 0x111, NotifyByPosition = 0x08000000 };
static int bar_alive(u32 cycle) {
    return cycle && cycle == bar_session.cycle && window.hwnd == bar_session.hwnd &&
           window.control == bar_session.handle && window.hwnd == capture_window &&
           !window.disabled && window.front && window.active && app_menu(window.control);
}
static int draw_choices(void) {
    Message req = {.op = SetMenuPanel,
                   .value = window.hwnd,
                   .a = bar_session.index,
                   .b = bar_session.selected};
    MenuLabels *choices = &bar_session.choices;
    choices->count = 0;
    if (bar_session.sub) {
        AppMenu *menu = app_menu(bar_session.sub);
        if (!menu || !pack_labels(&req, menu) || !unpack_labels(choices, req.data, req.n))
            return 0;
    }
    return !!rpc(&req);
}
static int menu_shortcut(const AppItem *p, u32 key) {
    if (key >= 'a' && key <= 'z')
        key -= 32;
    for (unsigned i = 0; i + 2 < p->length; i += 2) {
        if (decode(p->text + i, 2) != '&')
            continue;
        i += 2;
        u32 c = decode(p->text + i, 2);
        if (c == '&')
            continue;
        if (c >= 'a' && c <= 'z')
            c -= 32;
        return c == key;
    }
    return 0;
}
static AppItem *command_at(u64 token, unsigned pos) {
    AppMenu *menu = app_menu(token);
    return menu && pos && pos <= menu->count ? menu->item + pos - 1 : 0;
}
static int selectable(const AppItem *p) {
    return p && !(p->kind & MenuSeparator) && !(p->state & MenuDim);
}
static u64 end_bar(int execute) {
    u64 hwnd = bar_session.hwnd, bar = bar_session.handle, sub = bar_session.sub;
    u64 token = sub ? sub : bar;
    unsigned pos = sub ? bar_session.selected : bar_session.index;
    AppItem *p = command_at(token, pos);
    u32 code = p ? p->code : 0;
    execute = execute && selectable(p) && !p->sub;
    memset(&bar_session, 0, sizeof bar_session);
    if (!hwnd || hwnd != window.hwnd)
        return 0;
    Message req = {.op = SetMenuPanel, .value = hwnd};
    int hidden = rpc(&req) != 0;
    if (capture_window == hwnd)
        release_pointer();
    if (window.hwnd != hwnd || bar_session.hwnd || window.destroying)
        return 0;
    call_window(WmMenuSelect, 0xffff0000u, 0);
    if (sub && window.hwnd == hwnd && !bar_session.hwnd && app_menu(sub))
        call_window(WmUninitMenuPopup, sub, 0);
    if (window.hwnd == hwnd && !bar_session.hwnd)
        call_window(WmExitMenuLoop, 0, 0);
    if (hidden && execute && window.hwnd == hwnd && !bar_session.hwnd && window.control == bar &&
        !window.disabled && window.front && window.active) {
        p = command_at(token, pos);
        AppMenu *menu = app_menu(token);
        if (menu && selectable(p) && p->code == code && !p->sub && (!sub || menu->parent == bar)) {
            if (menu->style & NotifyByPosition)
                return post(hwnd, WmMenuCommand, pos - 1, token);
            return post(hwnd, WmBarCommand, code & 0xffffu, 0);
        }
    }
    return 0;
}
static void publish_choice(u32 cycle) {
    u64 token = bar_session.sub ? bar_session.sub : bar_session.handle;
    unsigned pos = bar_session.sub ? bar_session.selected : bar_session.index;
    AppItem *p = command_at(token, pos);
    if (p) {
        u32 flags = p->state | p->kind | 0x80u | (p->sub ? MenuPopup : 0);
        call_window(WmMenuSelect, pair16(p->sub ? pos - 1 : p->code, flags), token);
    }
    if (bar_session.cycle == cycle && (!bar_alive(cycle) || !draw_choices()))
        end_bar(0);
}
static unsigned step_menu(u64 token, unsigned current, int direction) {
    AppMenu *m = app_menu(token);
    if (!m)
        return 0;
    for (unsigned i = 0; i < m->count; i++) {
        if (direction > 0)
            current = current >= m->count ? 1 : current + 1;
        else
            current = current <= 1 || current > m->count ? m->count : current - 1;
        if (!(m->item[current - 1].kind & MenuSeparator))
            return current;
    }
    return 0;
}
static void select_header(unsigned index, int open, int direction) {
    u32 cycle = bar_session.cycle;
    u64 bar = bar_session.handle, sub = bar_session.sub;
    if (!index || !bar_alive(cycle))
        return;
    if (sub) {
        bar_session.sub = 0;
        bar_session.selected = 0;
        if (app_menu(sub))
            call_window(WmUninitMenuPopup, sub, 0);
        if (!bar_alive(cycle))
            return;
    }
    AppItem *p = command_at(bar, index);
    if (!p || (p->kind & MenuSeparator)) {
        end_bar(0);
        return;
    }
    bar_session.index = index;
    if (open && selectable(p) && p->sub) {
        sub = p->sub;
        call_window(WmInitMenuPopup, sub, index - 1);
        if (!bar_alive(cycle))
            return;
        p = command_at(bar, index);
        if (!selectable(p) || p->sub != sub) {
            end_bar(0);
            return;
        }
        bar_session.sub = sub;
        if (direction)
            bar_session.selected = step_menu(sub, 0, direction);
    }
    publish_choice(cycle);
}
static unsigned find_shortcut(u64 token, u32 key) {
    AppMenu *menu = app_menu(token);
    if (menu)
        for (unsigned i = 0; i < menu->count; i++)
            if (menu_shortcut(menu->item + i, key))
                return i + 1;
    return 0;
}
static u64 open_bar(int keyboard, u32 point) {
    u64 hwnd = window.hwnd, token = window.control;
    if (!workspace || !hwnd || !token || window.disabled || !window.active || !window.front ||
        !window.shown || (window.style & MinimizedStyle) || window.destroying || capture_window ||
        menu_input.hwnd || tracking.hwnd || bar_session.hwnd)
        return error(50);
    unsigned index = keyboard ? (point ? find_shortcut(token, point) : step_menu(token, 0, 1))
                              : (unsigned)bar_index(&current_bar, window.box, (short)point,
                                                    (short)(point >> 16));
    if (!index)
        return 0;
    take_pointer(&window);
    if (window.hwnd != hwnd || window.control != token || capture_window != hwnd)
        return 0;
    static u32 next_cycle;
    if (!++next_cycle)
        ++next_cycle;
    u32 cycle = next_cycle;
    bar_session.hwnd = hwnd;
    bar_session.handle = token;
    bar_session.cycle = cycle;
    bar_session.opening = !keyboard;
    call_window(WmEnterMenuLoop, 0, 0);
    if (bar_alive(cycle))
        call_window(WmInitMenu, token, 0);
    if (!bar_alive(cycle))
        return bar_session.cycle == cycle ? end_bar(0) : 0;
    if (!publish_bar(token))
        return end_bar(0);
    select_header(index, !keyboard || point, keyboard ? 1 : 0);
    if (bar_alive(cycle) && keyboard && point && !bar_session.sub)
        return end_bar(1);
    return 0;
}
static void bar_key(u32 key) {
    u32 cycle = bar_session.cycle;
    unsigned index = bar_session.index;
    u64 sub = bar_session.sub, bar = bar_session.handle;
    if (key == 27 && sub) {
        select_header(index, 0, 0);
    } else if (key == 27 || key == 121)
        end_bar(0);
    else if (key == 37 || key == 39) {
        select_header(step_menu(bar, index, key == 37 ? -1 : 1), sub != 0, 1);
    } else if (key == 38 || key == 40) {
        int dir = key == 38 ? -1 : 1;
        if (!sub)
            select_header(index, 1, dir);
        else {
            bar_session.selected = step_menu(sub, bar_session.selected, dir);
            publish_choice(cycle);
        }
    } else if (key == 13 || key == 32) {
        AppItem *p = command_at(sub ? sub : bar, sub ? bar_session.selected : index);
        if (!sub && selectable(p) && p->sub)
            select_header(index, 1, 1);
        else if (selectable(p))
            end_bar(1);
    } else {
        unsigned hit = find_shortcut(sub ? sub : bar, key);
        if (!hit)
            return;
        if (sub) {
            bar_session.selected = hit;
            publish_choice(cycle);
            if (bar_alive(cycle))
                end_bar(1);
        } else {
            select_header(hit, 1, 1);
            if (bar_alive(cycle) && !bar_session.sub)
                end_bar(1);
        }
    }
}
static int bar_event(u32 message, u32 key, u32 point) {
    u32 cycle = bar_session.cycle;
    if (!cycle)
        return 0;
    if (!bar_alive(cycle) || message == 0x1f) {
        end_bar(0);
        return 1;
    }
    if (message == WmKeyDown || message == Character) {
        bar_key(key);
        return 1;
    }
    if (message < 0x200 || message > 0x205)
        return 1;
    int x = (short)point, y = (short)(point >> 16);
    unsigned index = bar_index(&current_bar, window.box, x, y);
    int pressed = message == 0x201 || message == 0x204,
        released = message == 0x202 || message == 0x205;
    if (index) {
        if (index != bar_session.index || (pressed && !bar_session.sub))
            select_header(index, 1, 0);
        else if (pressed && bar_session.sub) {
            end_bar(0);
            return 1;
        }
        if (bar_alive(cycle) && released) {
            bar_session.opening = 0;
            if (!bar_session.sub)
                end_bar(1);
        }
        return 1;
    }
    unsigned row = 0;
    if (bar_session.sub) {
        const MenuLabels *menu = &bar_session.choices;
        PopupBox box = bar_drop_bounds(&current_bar, bar_session.index, menu, window.box);
        row = drop_index(menu, box, x, y, 0);
        if (row && (menu->items[row - 1].flags & LabelDivider))
            row = 0;
    }
    if (pressed && !row) {
        end_bar(0);
        return 1;
    }
    if (pressed)
        bar_session.down = row;
    if (row != bar_session.selected) {
        bar_session.selected = row;
        publish_choice(cycle);
    }
    if (released && bar_alive(cycle))
        end_bar(row && (bar_session.opening || bar_session.down == row));
    return 1;
}
