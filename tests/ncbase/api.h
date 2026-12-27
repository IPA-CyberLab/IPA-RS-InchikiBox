// Geometry of our own Win64 window on a single 96-DPI test desktop.
// Real handles and unrelated titles are not copied into a record.
#include "../wpbase/api.h"
API U GetDpiForWindow(H);
enum {
    MainStyle = 0x00cf0000,
    Caption = 0x00c00000,
    Border = 0x00800000,
    Fixed = 0x00400000,
    Resizable = 0x00040000,
    SysMenu = 0x00080000,
    Popup = 0x80000000u,
    VisibleFrame = 0x10000000,
    Tool = 0x80,
    ClientEdge = 0x200,
    DrawEdge = 0x100,
    StaticEdge = 0x20000,
    NcCalc = 0x83,
    NcHit = 0x84
};
static H framed(U style, U ex, Proc proc) {
    setup(parent_name, proc, 0, 0);
    H h =
        CreateWindowExW(ex, parent_name, L"作業の記録", style, 64, 48, 420, 260, 0, 0, owner(), 0);
    CHECK(h, 71);
    return h;
}
static void finish_frame(H h) {
    CHECK(DestroyWindow(h) && UnregisterClassW(parent_name, owner()), 72);
    done();
}
static void add_rect(const Rect *r) {
    note(r->x);
    note(r->y);
    note(r->right);
    note(r->bottom);
}
static void dimensions(H h) {
    Rect a, b;
    U info[15] = {sizeof info}, p[11] = {sizeof p};
    Point origin = {0, 0}, ref = {64, 48};
    CHECK(GetWindowRect(h, &a) && GetClientRect(h, &b), 73);
    CHECK(GetWindowInfo(h, info) && GetWindowPlacement(h, p), 74);
    CHECK(ClientToScreen(h, &origin) && ScreenToClient(h, &ref), 75);
    note(GetWindowLongW(h, -16));
    note(GetWindowLongW(h, -20));
    add_rect(&a);
    add_rect(&b);
    note(origin.x);
    note(origin.y);
    note(ref.x);
    note(ref.y);
    for (U i = 1; i < 14; i++)
        note(info[i]);
    for (U i = 1; i < 11; i++)
        note(p[i]);
    note(GetDpiForWindow(h));
}
static inline void layout(U style, U ex, U cmd) {
    H h = framed(style, ex, basic);
    dimensions(h);
    OBS(ShowWindow(h, cmd));
    dimensions(h);
    finish_frame(h);
}
static inline void resize_frame(U style, U ex, int width, int height) {
    H h = framed(style, ex, basic);
    ShowWindow(h, 8);
    OBS(MoveWindow(h, -10, 10, width, height, 0));
    dimensions(h);
    OBS(MoveWindow(h, 32, 26, 371, 173, 1));
    dimensions(h);
    finish_frame(h);
}
static inline void zones(U style, U ex, int zoom) {
    H h = framed(style, ex, basic);
    ShowWindow(h, zoom ? 3 : 8);
    Rect r;
    CHECK(GetWindowRect(h, &r), 76);
    add_rect(&r);
    // Explicit WM_NCHITTEST uses signed screen coordinates, including
    // points outside the window and its invisible resize border.
    const Point offsets[] = {
        {-1, 0},    {0, -1},    {0, 0},     {1, 1},    {4, 4},    {7, 7},     {8, 8},
        {10, 10},   {15, 10},   {25, 11},   {32, 9},   {39, 12},  {3, 80},    {4, 80},
        {7, 80},    {8, 80},    {9, 80},    {15, 80},  {118, 0},  {118, 1},   {118, 3},
        {118, 4},   {118, 7},   {118, 8},   {118, 10}, {118, 12}, {118, 15},  {118, 20},
        {118, 22},  {118, 23},  {118, 24},  {118, 26}, {118, 27}, {118, 28},  {118, 29},
        {118, 30},  {118, 31},  {118, 32},  {118, 39}, {118, 40}, {118, 50},  {118, 80},
        {-2, 120},  {-4, 120},  {-5, 120},  {-8, 120}, {-9, 120}, {-10, 120}, {75, -2},
        {75, -4},   {75, -5},   {75, -8},   {75, -9},  {75, -10}, {1, -2},    {8, -2},
        {16, -2},   {24, -2},   {32, -2},   {38, -2},  {-2, 1},   {-2, 10},   {-2, -2},
        {-8, -8},   {-9, -9},   {-2, 18},   {-4, 18},  {-6, 18},  {-8, 18},   {-9, 18},
        {-14, 18},  {-18, 18},  {-22, 18},  {-25, 18}, {-28, 18}, {-32, 18},  {-38, 18},
        {-46, 18},  {-50, 18},  {-56, 18},  {-64, 18}, {-78, 18}, {-90, 18},  {-106, 18},
        {-120, 18}, {-134, 18}, {-146, 18}, {-160, 18}};
    _Static_assert(COUNT(offsets) + 4 <= 95, "hit probe fits");
    for (U i = 0; i < COUNT(offsets); i++) {
        Point o = offsets[i];
        U x = (o.x < -1 ? r.right : r.x) + o.x;
        U y = (o.y < -1 ? r.bottom : r.y) + o.y;
        note((U)SendMessageW(h, NcHit, 0, (x & 65535) | (y << 16)));
    }
    finish_frame(h);
}
static U capture_mode;
static Word sizing_proc(H h, U m, Word w, Word l) {
    if (capture_mode == 1 && m == 36) {
        const U *data = (const U *)l;
        note(m);
        for (U i = 0; i < 10; i++)
            note(data[i]);
    }
    int calc = capture_mode == 2 && m == NcCalc;
    if (calc) {
        note(m);
        note((U)w);
        add_rect((const Rect *)l);
    }
    if (capture_mode == 3 && (m == 3 || m == 5 || m == 24 || m == 36 || m == 70 || m == 71 ||
                              m == NcCalc || m == 129 || m == 1)) {
        note(m);
        note((U)w);
        note(m == 70 || m == 71 ? ((const U *)l)[8] : m == 3 || m == 5 ? (U)l : 0);
    }
    Word r = DefWindowProcW(h, m, w, l);
    if (calc) {
        note((U)r);
        add_rect((const Rect *)l);
    }
    return r;
}
static inline void sequence(U style, U ex, U mode) {
    capture_mode = mode;
    H h = framed(style, ex, sizing_proc);
    ShowWindow(h, 8);
    CHECK(MoveWindow(h, 12, 17, 366, 201, 0), 77);
    ShowWindow(h, 3);
    ShowWindow(h, 9);
    capture_mode = 0;
    finish_frame(h);
}
