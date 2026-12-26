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
#ifdef LABEL
API U SetTextColor(H, U);
API U SetBkColor(H, U);
API U GetTextColor(H);
API U GetBkColor(H);
API int SetBkMode(H, int);
API int GetBkMode(H);
API int TextOutW(H, int, int, const W *, int);
API int GetTextExtentPoint32W(H, const W *, int, int *);
#endif
#define CHECK(x, code)                                                                             \
    do {                                                                                           \
        if (!(x))                                                                                  \
            ExitProcess(code);                                                                     \
    } while (0)
static Class wc;
static Message msg;
static W title[16];
static Rect bounds;
static volatile int created;
static const Rect frame = {16, 16, 144, 80}, shadow = {22, 22, 138, 74};
static const Rect mark = {39, 36, 121, 59}, cursor = {70, 29, 90, 66};
static void paint(H dc, const Rect *box, U color) {
    H brush = CreateSolidBrush(color);
    CHECK(brush, 21);
    CHECK(FillRect(dc, box, brush), 22);
    CHECK(DeleteObject(brush), 23);
}
static Word procedure(H w, U m, Word key, Word detail) {
    if (m == 1) {
        created = 1;
        return 0;
    }
    if (m == 2) {
        PostQuitMessage(0);
        return 0;
    }
    if (m == 0x8001 || m == 0x100) {
        if (key == 27) {
            CHECK(DestroyWindow(w), 13);
            return 0;
        }
        H dc = GetDC(w);
        CHECK(dc, 20);
        paint(dc, &bounds, 0x302114);
        paint(dc, &frame, 0xe5dbcb);
        paint(dc, &shadow, 0x463224);
        paint(dc, &mark, 0xcbb12a);
        paint(dc, &cursor, key == 65 ? 0x437aff : 0xcbb12a);
        CHECK(GetPixel(dc, 20, 20) == 0xe5dbcb, 24);
#ifdef LABEL
        int extent[2];
        CHECK(GetTextExtentPoint32W(dc, L"日本語", 3, extent) && extent[0] > 0 && extent[1] > 0,
              27);
        CHECK(SetTextColor(dc, 0xfffcf9) != 0xffffffffu && GetTextColor(dc) == 0xfffcf9, 28);
        CHECK(SetBkColor(dc, 0x7a5035) != 0xffffffffu && GetBkColor(dc) == 0x7a5035, 29);
        CHECK(SetBkMode(dc, 2) && GetBkMode(dc) == 2, 30);
        CHECK(TextOutW(dc, 56, 40, L"日本語", 3), 31);
        CHECK(SetBkMode(dc, 1) == 2 && GetBkMode(dc) == 1, 32);
        CHECK(TextOutW(dc, 44, 4, L"あいうABC", 6), 33);
        CHECK(TextOutW(dc, -8, 86, L"漢字", 2), 34);
#endif
        CHECK(ReleaseDC(w, dc), 25);
#ifndef INTERACTIVE
        CHECK(DestroyWindow(w), 26);
#endif
        return 0;
    }
    return DefWindowProcW(w, m, key, detail);
}
void start(void) {
    wc.proc = procedure;
    wc.instance = GetModuleHandleW(0);
    wc.name = L"実証窓";
    CHECK(RegisterClassW(&wc), 1);
    H w = CreateWindowExW(0, wc.name, L"日本語", 0x80000000, 0, 0, 160, 96, 0, 0, wc.instance, 0);
    CHECK(w && created, 2);
    ShowWindow(w, 5);
    CHECK(GetClientRect(w, &bounds) && bounds.right == 160 && bounds.bottom == 96, 3);
    CHECK(GetWindowTextW(w, title, 16) == 3 && title[1] == 0x672c, 4);
    CHECK(PostMessageW(w, 0x8001, 65, 0), 5);
    for (;;) {
        int more = GetMessageW(&msg, 0, 0, 0);
        CHECK(more != -1, 6);
        if (!more)
            ExitProcess((U)msg.wp);
        DispatchMessageW(&msg);
    }
}
