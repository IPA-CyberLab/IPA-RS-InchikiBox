// The parent launches a process once per tool. Closing a tool destroys its
// window. Its queue sleeps on the same process's named reopen event. No
// polling or timers are required while disconnected or waiting for input.
static void announce(U action) {
    H home = FindWindowW(classes[Home], 0);
    if (home)
        PostMessageW(home, action, App, (Word)window);
}
static void close_tool(void) {
    if (!window)
        return;
    ready = pressed = 0;
    CHECK(DestroyWindow(window), 7);
    window = 0;
    announce(Departed);
}
static Word procedure(H h, U event, Word w, Word l) {
    if (event == Quit) {
        if (App == Home) {
            closing = 1;
            CHECK(SetEvent(stop_event), 8);
        } else
            close_tool();
        return 0;
    }
    if (event == 15 && ready) {
        Paint p;
        H dc = BeginPaint(h, &p);
        CHECK(dc && SetBkMode(dc, 1), 9);
        paint(dc, area());
        CHECK(EndPaint(h, &p), 10);
        return 0;
    }
    if (ready && event == 0x201) {
        int target = hit((short)l, (short)(l >> 16));
        if (target) {
            SetCapture(h);
            if (GetCapture() == h) {
                pressed = target;
                refresh();
            }
        }
        return 0;
    }
    if (ready && event == 0x202 && pressed) {
        int action = pressed;
        pressed = 0;
        if (GetCapture() == h)
            CHECK(ReleaseCapture(), 11);
        if (action == hit((short)l, (short)(l >> 16)))
            choose(action);
        refresh();
        return 0;
    }
    if (event == 0x215 && pressed) {
        pressed = 0;
        refresh();
    }
    if (ready && event == 5 && w != 1)
        refresh();
    if (ready && custom(event, w, l))
        return 0;
    return DefWindowProcW(h, event, w, l);
}
static void display(void) {
    if (!window) {
        int x = X, y = Y, h = Height;
        if (tall) {
            // Reserve the full right column for the longer document.
            x = App == Paper ? 574 : App == Calculator ? 254 : App == Month ? 78 : X;
            y = App == Home ? 197 : App == Month ? 362 : 6;
            if (App == Paper)
                h = 708;
        }
        window = CreateWindowExW(0, classes[App], label[App], 0x00cf0000, x, y, Width, h, 0, 0,
                                 instance, 0);
        CHECK(window, 12);
        setup();
        ready = 1;
        ShowWindow(window, 5);
    } else if (IsIconic(window))
        ShowWindow(window, 9);
    refresh();
    if (App != Home)
        announce(Arrived);
    else
        SetForegroundWindow(window);
}
void start(void) {
    static Class c;
    tall = GetSystemMetrics(0) >= 1024 && GetSystemMetrics(1) >= 720;
    instance = c.instance = GetModuleHandleW(0);
    c.name = classes[App];
    c.proc = procedure;
    CHECK(RegisterClassW(&c), 13);
    stop_event = CreateEventW(0, 1, 0, events[Home]);
    CHECK(stop_event, 14);
    H wait[2];
    wait[0] = stop_event;
    U count = 1;
    if (App != Home) {
        wait[1] = CreateEventW(0, 0, 0, events[App]);
        CHECK(wait[1], 15);
        count++;
    }
    display();
    while (!closing) {
        U reason = MsgWaitForMultipleObjectsEx(count, wait, 0xffffffffu, 0x4ff, 4);
        if (reason == 0)
            break;
        if (count == 2 && reason == 1) {
            display();
            continue;
        }
        CHECK(reason == count, 16);
        Message m;
        while (!closing && PeekMessageW(&m, 0, 0, 0, 1)) {
#ifdef DESK_CAPTIONS
            if (ready && m.msg == 256 && m.wp == 27 && field) {
                end_rename(0);
                refresh();
                continue;
            }
#endif
            if (m.msg == 18 || (m.msg == 256 && m.wp == 27)) {
                closing = 1;
                CHECK(SetEvent(stop_event), 17);
                break;
            }
            if (m.msg == 256 && ready) {
                int ctrl = GetKeyState(17) < 0;
                if (App != Home && ctrl && m.wp == 'W') {
                    close_tool();
                    continue;
                }
                if (shortcut(m.wp, ctrl)) {
                    refresh();
                    continue;
                }
            }
            TranslateMessage(&m);
            DispatchMessageW(&m);
        }
    }
    closing = 1;
    if (window) {
        ready = 0;
        CHECK(DestroyWindow(window), 18);
    }
    finish();
    while (count)
        CHECK(CloseHandle(wait[--count]), 19);
    ExitProcess(0);
}
