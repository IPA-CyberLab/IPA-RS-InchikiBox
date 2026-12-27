// Track one menu on the owning UI thread. All values surviving an
// application callback are handles, indices or immutable copies.
enum { WmMenuCommand = 0x126, WmBarCommand = 0x111, NotifyByPosition = 0x08000000 };
enum { TrackRightButton = 2, TrackNoNotify = 0x80, TrackReturn = 0x100, TrackNoAnimation = 0x4000 };
static struct {
    int active, initializing, cancel, failed;
    u32 result;
} popup_loop;
static u32 new_menu_cycle(void) {
    static u32 serial;
    if (!++serial)
        ++serial;
    return serial;
}
static int bar_alive(u32 cycle) {
    int popup = bar_session.index == ContextPanel;
    return cycle && cycle == bar_session.cycle && window.hwnd == bar_session.hwnd &&
           (popup ? popup_loop.initializing || !popup_loop.cancel
                  : window.control == bar_session.handle) &&
           window.hwnd == capture_window && !window.disabled && window.front && window.active &&
           app_menu(bar_session.handle);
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
static int retain_bar(u32 cycle) {
    if (bar_alive(cycle))
        return 1;
    if (cycle && cycle == bar_session.cycle)
        end_bar(0);
    return 0;
}
static u64 pane_token(unsigned depth) {
    return depth ? bar_session.panes[depth - 1].token : bar_session.handle;
}
static unsigned pane_selection(unsigned depth) {
    return depth ? bar_session.panes[depth - 1].selected : bar_session.index;
}
static int linked_path(u64 bar, unsigned index, const TrackedPane *panes, unsigned depth) {
    unsigned start = 0;
    if (index == ContextPanel) {
        if (!depth || panes[0].token != bar || !app_menu(bar))
            return 0;
        start++;
        index = panes[0].selected;
    }
    for (unsigned i = start; i < depth; i++) {
        AppItem *p = command_at(bar, index);
        AppMenu *sub = app_menu(panes[i].token);
        if (!selectable(p) || p->sub != panes[i].token || !sub || sub->parent != bar)
            return 0;
        bar = panes[i].token;
        index = panes[i].selected;
    }
    return 1;
}
static int draw_choices(void) {
    unsigned depth = bar_session.depth;
    if (!linked_path(bar_session.handle, bar_session.index, bar_session.panes, depth))
        return error(InvalidMenu);
    Message req = {.op = SetMenuPanel,
                   .value = window.hwnd,
                   .a = bar_session.index,
                   .b = depth ? bar_session.panes[0].selected : 0,
                   .c = depth ? depth - 1 : 0};
    if (req.a == ContextPanel) {
        encode(req.data, 4, bar_session.anchor);
        req.data[4] = bar_session.flags & DropAlign;
        req.n = DropAnchorBytes;
    }
    for (unsigned i = 0; i < depth; i++) {
        if (i) {
            if (req.n == FileBytes)
                return error(8);
            req.data[req.n++] = bar_session.panes[i].selected;
        }
        AppMenu *m = app_menu(bar_session.panes[i].token);
        if (!m || !pack_labels(&req, m))
            return 0;
    }
    if (!unpack_path(&bar_session.drawn, &current_bar, window.box, req.a, req.b, req.c, req.data,
                     req.n))
        return error(50);
    if (!desktop && req.a == ContextPanel)
        return 1; // No visual surface. Only the owner's message queue is available.
    return !!rpc(&req);
}
static u64 end_bar(int execute) {
    u64 hwnd = bar_session.hwnd, bar = bar_session.handle;
    unsigned depth = bar_session.depth, index = bar_session.index;
    int context = index == ContextPanel;
    u32 flags = bar_session.flags;
    u64 token = pane_token(depth);
    unsigned pos = pane_selection(depth);
    AppItem *p = command_at(token, pos);
    u32 code = p ? p->code : 0;
    execute = execute && selectable(p) && !p->sub;
    TrackedPane panes[DropDepth];
    memcpy(panes, bar_session.panes, depth * sizeof *panes);
    memset(&bar_session, 0, sizeof bar_session);
    if (!hwnd || hwnd != window.hwnd)
        return 0;
    Message req = {.op = SetMenuPanel, .value = hwnd};
    int hidden = (context && !desktop) || rpc(&req) != 0;
    if (context && !hidden)
        popup_loop.failed = 1;
    if (capture_window == hwnd)
        release_pointer();
    if (window.hwnd != hwnd || bar_session.hwnd || window.destroying)
        return 0;
    if (!(flags & TrackNoNotify)) {
        for (unsigned i = depth; i && window.hwnd == hwnd && !bar_session.hwnd; i--)
            if (app_menu(panes[i - 1].token))
                call_window(WmUninitMenuPopup, panes[i - 1].token, 0);
    }
    // WM_MENUSELECT is sent even for TPM_NONOTIFY.
    if (window.hwnd == hwnd && !bar_session.hwnd)
        call_window(WmMenuSelect, 0xffff0000u, 0);
    if (!(flags & TrackNoNotify) && window.hwnd == hwnd && !bar_session.hwnd)
        call_window(WmExitMenuLoop, context, 0);
    // The application may have edited or detached any ancestor during
    // the uninitialization messages. Do not dispatch through stale links.
    if (hidden && execute && window.hwnd == hwnd && !bar_session.hwnd &&
        (context ? !popup_loop.cancel : window.control == bar) && !window.disabled &&
        window.front && window.active && linked_path(bar, index, panes, depth)) {
        p = command_at(token, pos);
        AppMenu *menu = app_menu(token);
        if (menu && selectable(p) && p->code == code && !p->sub) {
            if (flags & TrackReturn) {
                popup_loop.result = code;
                return 0;
            }
            int ok = menu->style & NotifyByPosition ? post(hwnd, WmMenuCommand, pos - 1, token)
                                                    : post(hwnd, WmBarCommand, code & 0xffffu, 0);
            if (context && !ok)
                popup_loop.failed = 1816;
            return ok;
        }
    }
    return 0;
}
static void publish_choice(u32 cycle) {
    u64 token = pane_token(bar_session.depth);
    unsigned pos = pane_selection(bar_session.depth);
    AppItem *p = command_at(token, pos);
    if (p) {
        u32 flags = p->state | p->kind | 0x80u | (p->sub ? MenuPopup : 0);
        call_window(WmMenuSelect, pair16(p->sub ? pos - 1 : p->code, flags), token);
    }
    if (retain_bar(cycle) && !draw_choices()) {
        if (bar_session.index == ContextPanel)
            popup_loop.failed = 1;
        end_bar(0);
    }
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
// Reduce one open path at a time. An application callback can start
// its own loop, in which case the old cycle cannot make any more changes.
static int unwind_panes(u32 cycle, unsigned depth) {
    while (bar_session.depth > depth) {
        u64 token = pane_token(bar_session.depth);
        bar_session.depth--;
        if (!(bar_session.flags & TrackNoNotify) && app_menu(token))
            call_window(WmUninitMenuPopup, token, 0);
        if (!retain_bar(cycle))
            return 0;
    }
    if (!linked_path(bar_session.handle, bar_session.index, bar_session.panes, depth)) {
        end_bar(0);
        return 0;
    }
    return 1;
}
static void expand_pane(u32 cycle, int direction) {
    unsigned depth = bar_session.depth;
    unsigned pos = pane_selection(depth);
    u64 parent = pane_token(depth);
    AppItem *p = command_at(parent, pos);
    if (!selectable(p) || !p->sub) {
        publish_choice(cycle);
        return;
    }
    if (depth == DropDepth) {
        end_bar(0);
        error(8);
        return;
    }
    u64 child = p->sub;
    if (!(bar_session.flags & TrackNoNotify))
        call_window(WmInitMenuPopup, child, pos - 1);
    if (!retain_bar(cycle))
        return;
    p = command_at(parent, pos);
    if (bar_session.depth != depth || !selectable(p) || p->sub != child || !app_menu(child)) {
        end_bar(0);
        return;
    }
    bar_session.panes[depth] = (TrackedPane){child, direction ? step_menu(child, 0, direction) : 0};
    bar_session.depth++;
    publish_choice(cycle);
}
static void select_header(unsigned index, int open, int direction) {
    u32 cycle = bar_session.cycle;
    if (!index || !retain_bar(cycle) || !unwind_panes(cycle, 0))
        return;
    AppItem *p = command_at(bar_session.handle, index);
    if (!p || (p->kind & MenuSeparator)) {
        end_bar(0);
        return;
    }
    bar_session.index = index;
    if (open)
        expand_pane(cycle, direction);
    else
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
    if (!workspace || !hwnd || !token || popup_loop.active || window.disabled || !window.active ||
        !window.front || !window.shown || (window.style & MinimizedStyle) || window.destroying ||
        capture_window || menu_input.hwnd || tracking.hwnd || bar_session.hwnd)
        return error(50);
    unsigned index = keyboard ? (point ? find_shortcut(token, point) : step_menu(token, 0, 1))
                              : (unsigned)bar_index(&current_bar, window.box, (short)point,
                                                    (short)(point >> 16));
    if (!index)
        return 0;
    take_pointer(&window);
    if (window.hwnd != hwnd || window.control != token || capture_window != hwnd)
        return 0;
    u32 cycle = new_menu_cycle();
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
    if (bar_alive(cycle) && keyboard && point && !bar_session.depth)
        return end_bar(1);
    return 0;
}
static void activate_choice(u32 cycle) {
    unsigned depth = bar_session.depth;
    AppItem *p = command_at(pane_token(depth), pane_selection(depth));
    if (!selectable(p))
        return;
    if (p->sub)
        expand_pane(cycle, 1);
    else
        end_bar(1);
}
static void bar_key(u32 key) {
    u32 cycle = bar_session.cycle;
    unsigned index = bar_session.index, depth = bar_session.depth;
    u64 bar = bar_session.handle, token = pane_token(depth);
    unsigned row = pane_selection(depth);
    AppItem *p = command_at(token, row);
    if ((key == 27 && depth > (unsigned)(index == ContextPanel)) || (key == 37 && depth > 1)) {
        if (unwind_panes(cycle, depth - 1))
            publish_choice(cycle);
    } else if (key == 27 || key == 121)
        end_bar(0);
    else if (key == 39 && depth && selectable(p) && p->sub)
        expand_pane(cycle, 1);
    else if (key == 37 || key == 39) {
        if (index != ContextPanel)
            select_header(step_menu(bar, index, key == 37 ? -1 : 1), depth != 0, 1);
    } else if (key == 38 || key == 40) {
        int dir = key == 38 ? -1 : 1;
        if (!depth)
            select_header(index, 1, dir);
        else {
            bar_session.panes[depth - 1].selected = step_menu(token, row, dir);
            publish_choice(cycle);
        }
    } else if (key == 13 || key == 32)
        activate_choice(cycle);
    else {
        unsigned hit = find_shortcut(token, key);
        if (!hit)
            return;
        if (depth) {
            bar_session.panes[depth - 1].selected = hit;
            publish_choice(cycle);
            if (retain_bar(cycle))
                activate_choice(cycle);
        } else {
            select_header(hit, 1, 1);
            if (bar_alive(cycle) && !bar_session.depth)
                activate_choice(cycle);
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
    int pressed = message == 0x201 || message == 0x204,
        released = message == 0x202 || message == 0x205;
    unsigned row = 0, depth = bar_session.drawn.count;
    // The last opened pane is in front even when fitting on screen has
    // forced it to the left, on top of another ancestor or the bar.
    for (; depth; depth--) {
        const MenuPane *pane = bar_session.drawn.panes + depth - 1;
        PopupBox box = pane->box;
        if ((u32)x - (u32)box.x < box.w && (u32)y - (u32)box.y < box.h) {
            row = drop_index(&pane->labels, box, x, y, 0);
            if (row && pane->labels.items[row - 1].flags & LabelDivider)
                row = 0;
            break;
        }
    }
    int context = bar_session.index == ContextPanel;
    if (context && !(bar_session.flags & TrackRightButton) &&
        (message == 0x204 || message == 0x205))
        return 1;
    unsigned index = depth || context ? 0 : bar_index(&current_bar, window.box, x, y);
    if (index) {
        if (index != bar_session.index || (pressed && !bar_session.depth))
            select_header(index, 1, 0);
        else if (pressed && bar_session.depth) {
            end_bar(0);
            return 1;
        }
        if (bar_alive(cycle) && released) {
            bar_session.opening = 0;
            if (!bar_session.depth)
                end_bar(1);
        }
        return 1;
    }
    if (!depth) {
        if (pressed || released)
            end_bar(0);
        return 1;
    }
    if (depth > bar_session.depth)
        return 1;
    if (depth < bar_session.depth && row == pane_selection(depth)) {
        if (released)
            bar_session.opening = 0;
        return 1;
    }
    if (!unwind_panes(cycle, depth))
        return 1;
    u64 token = pane_token(depth);
    if (pressed) {
        bar_session.pressed = token;
        bar_session.down = row;
    }
    if (row != pane_selection(depth)) {
        bar_session.panes[depth - 1].selected = row;
        publish_choice(cycle);
        if (!retain_bar(cycle))
            return 1;
    }
    AppItem *p = command_at(token, row);
    if (selectable(p) && p->sub) {
        expand_pane(cycle, 0);
        if (bar_alive(cycle) && released)
            bar_session.opening = 0;
    } else if (released && selectable(p))
        end_bar(bar_session.opening || (bar_session.pressed == token && bar_session.down == row));
    else if (released)
        bar_session.opening = 0;
    return 1;
}
