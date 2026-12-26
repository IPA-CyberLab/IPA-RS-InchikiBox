// All motion, hit-testing in the header and cancellation are guest code.
API int ClientToScreen(H, Size *);
API int GetWindowRect(H, Rect *);
API int SetWindowPos(H, H, int, int, int, int, U);
API int GetSystemMetrics(int);
static int start_x, start_y, screen_w, screen_h, dragging;
static Size grab;
static Rect initial;
static void place(int x, int y) {
    if (x < -216)
        x = -216;
    if (y < 0)
        y = 0;
    if (x > screen_w - 48)
        x = screen_w - 48;
    if (y > screen_h - 40)
        y = screen_h - 40;
    Rect r;
    CHECK(SetWindowPos(window, 0, x, y, 0, 0, 0x15), 52);
    CHECK(GetWindowRect(window, &r) && r.x == x && r.y == y && r.right - x == 512 &&
              r.bottom - y == WindowHeight,
          53);
}
static int drag(U msg, Word detail) {
    Size cursor = {(short)detail, (short)(detail >> 16)};
    if (!dragging) {
        if (pressed || (msg != 0x201 && msg != 0x204) || (U)cursor.x >= 263 || (U)cursor.y >= 48)
            return 0;
        if (msg == 0x204) {
            place(start_x, start_y);
            return 1;
        }
        CHECK(GetWindowRect(window, &initial), 54);
        SetCapture(window);
        CHECK(GetCapture() == window, 55);
        grab = cursor;
        dragging = 1;
        return 1;
    }
    if (msg == 0x215) {
        dragging = 0;
        place(initial.x, initial.y);
        return 1;
    }
    if (msg == 0x200 || msg == 0x202) {
        CHECK(ClientToScreen(window, &cursor), 56);
        place(cursor.x - grab.x, cursor.y - grab.y);
        if (msg == 0x202) {
            dragging = 0;
            CHECK(ReleaseCapture(), 57);
        }
        return 1;
    }
    return msg == 0x201 || msg == 0x204;
}
static void open_panel(H instance) {
    screen_w = GetSystemMetrics(0);
    screen_h = GetSystemMetrics(1);
    CHECK(screen_w >= 800 && screen_h >= WindowHeight + 48, 50);
#ifdef _M_ARM64
    start_x = screen_w - 558;
    start_y = screen_h - WindowHeight - 22;
    H order = 0;
#else
    start_x = 46;
    start_y = 22;
    H order = (H)1;
#endif
    window = CreateWindowExW(0, SELF, SELF, 0x80000000, start_x, start_y, 512, WindowHeight, 0, 0,
                             instance, 0);
    CHECK(window, 4);
    ShowWindow(window, 8);
    CHECK(SetWindowPos(window, order, 0, 0, 0, 0, 0x13), 51);
}
