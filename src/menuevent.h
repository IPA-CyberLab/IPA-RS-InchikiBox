// UI tracking in the owning thread. Never dispatch an action named in a
// peer's message as if it came from the local menu.
static int live_menu(u64 hwnd, u64 token) {
    return hwnd && window.hwnd == hwnd && menu_input.hwnd == hwnd && menu_input.token == token &&
           find_menu(token);
}
static u64 finish_menu(unsigned choice, u32 point) {
    u64 hwnd = menu_input.hwnd, token = menu_input.token;
    menu_input.hwnd = 0;
    menu_input.token = 0;
    if (!hwnd || window.hwnd != hwnd)
        return 0;
    int closed = publish_title_state();
    if (capture_window == hwnd)
        release_pointer();
    if (!closed || window.hwnd != hwnd || menu_input.hwnd || window.destroying)
        return 0;
    call_window(WmMenuSelect, 0xffff0000u, 0);
    if (window.hwnd == hwnd && !menu_input.hwnd && find_menu(token))
        call_window(WmUninitMenuPopup, token, 0x20000000);
    if (window.hwnd == hwnd && !menu_input.hwnd)
        call_window(WmExitMenuLoop, 0, 0);
    if (window.hwnd != hwnd || menu_input.hwnd || !find_menu(token) || !choice ||
        choice > SystemRows || window.disabled || !window.active || !window.front)
        return 0;
    u32 code = system_codes[choice - 1];
    if (code && authorized_command(code))
        call_window(WmSystemCommand, code, point);
    return 0;
}
static void highlight_item(unsigned choice) {
    if (choice == menu_input.panel.selected)
        return;
    menu_input.panel.selected = choice;
    if (!publish_title_state()) {
        finish_menu(0, 0);
        return;
    }
    if (choice) {
        unsigned flags = 0x2000 | 0x80; // MF_SYSMENU and MF_HILITE
        if (menu_input.panel.disabled & (1u << (choice - 1)))
            flags |= MenuDim;
        call_window(WmMenuSelect, pair16(system_codes[choice - 1], flags), window_menu.handle);
    }
}
static unsigned next_item(int direction) {
    unsigned current = menu_input.panel.selected;
    for (unsigned i = 0; i < SystemRows; i++) {
        if (direction > 0)
            current = current == SystemRows ? 1 : current + 1;
        else
            current = current <= 1 ? SystemRows : current - 1;
        if (current != DividerRow + 1 && (menu_input.panel.mask & (1u << (current - 1))))
            return current;
    }
    return 0;
}
static u64 open_menu(int keyboard, u32 point, int button_down) {
    u64 hwnd = window.hwnd;
    if (!workspace || !hwnd || window.disabled || !window.active || !window.front ||
        !window.shown || !(window.style & SystemMenu) || !has_caption(window.style) ||
        menu_input.hwnd || tracking.hwnd || capture_window || (window.style & MinimizedStyle))
        return error(50);
    u64 token = menu_token(hwnd, 0);
    if (!token)
        return 0;
    take_pointer(&window);
    if (window.hwnd != hwnd || capture_window != hwnd || !find_menu(token))
        return 0;
    menu_input.hwnd = hwnd;
    menu_input.token = token;
    menu_input.opening = button_down;
    menu_input.down = 0;
    menu_input.panel = (MenuPanel){0};
    // Opening a real menu refreshes the state. A synthetic notification
    // sent by the program does not itself start menu tracking.
    init_window_menu(&window_menu);
    call_window(WmEnterMenuLoop, 0, 0);
    if (live_menu(hwnd, token))
        call_window(WmInitMenu, token, 0);
    if (live_menu(hwnd, token))
        call_window(WmInitMenuPopup, token, 0x10000);
    if (!live_menu(hwnd, token))
        return 0;
    if (capture_window != hwnd || !window_menu.count)
        return finish_menu(0, 0);
    int x = (short)point, y = (short)(point >> 16);
    if (button_down || keyboard) {
        x = window.box.x;
        y = window.box.y;
    }
    mask_window_menu(&menu_input.panel);
    menu_input.panel.rect = menu_bounds(menu_input.panel.mask, x, y);
    if (!publish_title_state())
        return finish_menu(0, 0);
    if (keyboard)
        highlight_item(next_item(1));
    return 0;
}
static int menu_input_event(u32 message, u32 key, u32 point) {
    if (!menu_input.hwnd)
        return 0;
    if (menu_input.hwnd != window.hwnd || menu_input.hwnd != capture_window || !window.active ||
        !window.front || window.disabled || message == 0x1f) {
        finish_menu(0, 0);
        return 1;
    }
    if (message == WmKeyDown || message == Character) {
        if (key == 27)
            finish_menu(0, 0);
        else if (key == 13 || key == 32)
            finish_menu(menu_input.panel.selected, point);
        else if (key == 38 || key == 40)
            highlight_item(next_item(key == 40 ? 1 : -1));
        else {
            static const u8 shortcuts[SystemRows] = {'R', 'M', 'S', 'N', 'X', 0, 'C'};
            if (key >= 'a' && key <= 'z')
                key -= 32;
            for (unsigned i = 0; i < SystemRows; i++)
                if (key && shortcuts[i] == key && (menu_input.panel.mask & (1u << i))) {
                    finish_menu(i + 1, point);
                    break;
                }
        }
    } else if (message >= 0x200 && message <= 0x205) {
        MenuPanel panel = menu_input.panel;
        unsigned row = menu_row(&panel, (short)point, (short)(point >> 16), 0);
        if (row == DividerRow + 1)
            row = 0;
        int press = message == 0x201 || message == 0x204,
            release = message == 0x202 || message == 0x205;
        if (press && !row) {
            finish_menu(0, 0);
            return 1;
        }
        if (press)
            menu_input.down = row;
        if (release && menu_input.opening && !row) {
            menu_input.opening = 0;
            return 1;
        }
        u64 token = menu_input.token, hwnd = menu_input.hwnd;
        highlight_item(row);
        if (release && live_menu(hwnd, token)) {
            int execute = row && (menu_input.opening || menu_input.down == row);
            menu_input.opening = menu_input.down = 0;
            finish_menu(execute ? row : 0, point);
        }
    }
    return 1;
}
