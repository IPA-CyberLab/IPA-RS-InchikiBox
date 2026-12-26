// Original opaque popup, no system assets. COLORREF uses 0x00BBGGRR.
typedef void *H;
typedef unsigned int U;
typedef unsigned long long Word;
typedef unsigned short W;
typedef Word (*Proc)(H, U, Word, Word);
typedef struct {
    int x, y, right, bottom;
} Rect;
typedef struct {
    U style;
    Proc proc;
    int classBytes, windowBytes;
    H instance, icon, cursor, background;
    const W *menu, *name;
} Class;
typedef struct {
    H hwnd;
    U msg;
    Word wp, lp;
    U time;
    int x, y;
    U spare;
} Message;
#define API __declspec(dllimport)
API H GetModuleHandleW(const W *);
API __declspec(noreturn) void ExitProcess(U);
API W RegisterClassW(const Class *);
API H CreateWindowExW(U, const W *, const W *, U, int, int, int, int, H, H, H, H);
API Word DefWindowProcW(H, U, Word, Word);
API int DestroyWindow(H);
API void PostQuitMessage(int);
API int GetMessageW(Message *, H, U, U);
API Word DispatchMessageW(const Message *);
API int ShowWindow(H, int);
API int PostMessageW(H, U, Word, Word);
API H GetDC(H);
API int ReleaseDC(H, H);
API int GetClientRect(H, Rect *);
API int GetWindowTextW(H, W *, int);
API int FillRect(H, const Rect *, H);
API H CreateSolidBrush(U);
API int DeleteObject(H);
API U GetPixel(H, int, int);
typedef struct {
    H dc;
    int erase;
    Rect bounds;
    int restore, incremental;
    unsigned char reserved[32];
} Paint;
_Static_assert(sizeof(Paint) == 72, "PAINTSTRUCT");
API H BeginPaint(H, Paint *);
API int EndPaint(H, const Paint *);
API int UpdateWindow(H);
API int InvalidateRect(H, const Rect *, int);
API int ValidateRect(H, const Rect *);
API int GetUpdateRect(H, Rect *, int);
API int PeekMessageW(Message *, H, U, U, U);
API int GetClipBox(H, Rect *);
API int PtVisible(H, int, int);
#define CHECK(x, n)                                                                                \
    do {                                                                                           \
        if (!(x))                                                                                  \
            ExitProcess(n);                                                                        \
    } while (0)
static Class wc;
static const Rect screen = {0, 0, 160, 96}, left = {-8, 4, 56, 44}, right = {106, 16, 155, 92},
                  hole = {12, 16, 32, 36};
static const Rect both = {0, 4, 155, 92};
static volatile U phase, painted, erased;
static int same(const Rect *x, const Rect *y) {
    return x->x == y->x && x->y == y->y && x->right == y->right && x->bottom == y->bottom;
}
static void fill(H dc, U color) {
    H brush = CreateSolidBrush(color);
    CHECK(brush && FillRect(dc, &screen, brush) && DeleteObject(brush), 11);
}
static Word procedure(H w, U m, Word wp, Word lp) {
    if (m == 20) { // WM_ERASEBKGND
        if (phase)
            erased++;
        return 1;
    }
    if (m == 15) {
        Paint ps;
        H dc = BeginPaint(w, &ps);
        CHECK(dc && dc == ps.dc, 12);
        if (phase) {
            Rect clip;
            CHECK(!ps.erase && same(&ps.bounds, &both), 13);
            CHECK(GetClipBox(dc, &clip) == 3 && same(&clip, &both), 14);
            CHECK(!GetUpdateRect(w, 0, 0), 15);
            CHECK(PtVisible(dc, 2, 8) && PtVisible(dc, 117, 64) && !PtVisible(dc, 60, 24) &&
                      !PtVisible(dc, 18, 20),
                  16);
            fill(dc, 0x7abe26);
            CHECK(GetPixel(dc, 2, 8) == 0x7abe26 && GetPixel(dc, 18, 20) == ~0u, 17);
        } else
            fill(dc, 0x452310);
        CHECK(EndPaint(w, &ps), 18);
        painted++;
        return 0;
    }
    return DefWindowProcW(w, m, wp, lp);
}
void start(void) {
    wc.proc = procedure;
    wc.name = L"更新範囲";
    wc.instance = GetModuleHandleW(0);
    CHECK(RegisterClassW(&wc), 1);
    H w = CreateWindowExW(0, wc.name, wc.name, 0x80000000, 0, 0, 160, 96, 0, 0, wc.instance, 0);
    CHECK(w, 2);
    ShowWindow(w, 5);
    CHECK(UpdateWindow(w) && painted, 3);
    CHECK(ValidateRect(w, 0), 4);
    phase = 1;
    painted = 0;
    CHECK(InvalidateRect(w, &left, 0) && InvalidateRect(w, &right, 1) && ValidateRect(w, &hole), 5);
    Rect r;
    CHECK(GetUpdateRect(w, &r, 0) && same(&r, &both), 6);
    Message msg;
    CHECK(PostMessageW(w, 0x8001, 17, 0), 7);
    CHECK(PeekMessageW(&msg, w, 0x8001, 0x8001, 1) && msg.wp == 17, 8);
    CHECK(PeekMessageW(&msg, w, 15, 15, 0) && msg.msg == 15 && GetUpdateRect(w, 0, 0), 9);
    CHECK(GetMessageW(&msg, w, 15, 15) == 1 && msg.msg == 15, 10);
    DispatchMessageW(&msg);
    CHECK(painted == 1 && erased == 1, 19);
    CHECK(!GetUpdateRect(w, &r, 0) && !r.x && !r.y && !r.right && !r.bottom, 20);
    CHECK(UpdateWindow(w) && painted == 1, 21);
    CHECK(!PeekMessageW(&msg, w, 15, 15, 1), 22);
    H dc = GetDC(w);
    CHECK(dc && GetPixel(dc, 2, 8) == 0x7abe26 && GetPixel(dc, 117, 64) == 0x7abe26, 23);
    CHECK(GetPixel(dc, 60, 24) == 0x452310 && GetPixel(dc, 18, 20) == 0x452310, 24);
    CHECK(ReleaseDC(w, dc) && DestroyWindow(w), 25);
    ExitProcess(0);
}
