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
API int FillRect(H, const Rect *, H);
API H CreateSolidBrush(U);
API int DeleteObject(H);
API U SetTextColor(H, U);
API int SetBkMode(H, int);
API int TextOutW(H, int, int, const W *, int);
#define CHECK(x, code)                                                                             \
    do {                                                                                           \
        if (!(x))                                                                                  \
            ExitProcess(code);                                                                     \
    } while (0)
static Class wc;
static Message msg;
API int WTSQuerySessionInformationW(H, U, U, void **, U *);
API void WTSFreeMemory(void *);
API int WTSRegisterSessionNotification(H, U);
API int WTSUnRegisterSessionNotification(H);
API U GetLastError(void);
API U GetCurrentProcessId(void);
API int ProcessIdToSessionId(U, U *);
API H FindWindowW(const W *, const W *);
#ifdef _M_ARM64
#define NAME L"ARM64"
#define PEER L"x64"
enum { All = 1, Limit = 5 };
#else
#define NAME L"x64"
#define PEER L"ARM64"
enum { All = 0, Limit = 3 };
#endif
static U session, phase, active_at_start;
static U state(void) {
    void *p = 0;
    U bytes;
    CHECK(WTSQuerySessionInformationW(0, -1, 8, &p, &bytes) && p && bytes == 4, 21);
    U value = *(const U *)p;
    WTSFreeMemory(p);
    CHECK(value == 0 || value == 4, 22);
    return value;
}
static void fill(H dc, Rect r, U color) {
    H brush = CreateSolidBrush(color);
    CHECK(brush && FillRect(dc, &r, brush) && DeleteObject(brush), 23);
}
#define TEXT(y, label) CHECK(TextOutW(dc, 52, y, label, sizeof(label) / 2 - 1), 25)
static void paint(H w) {
    // The bar below the title also identifies the exact transition in
    // the reconstructed 24-bit frame. The two panes eventually diverge.
    static const U shades[] = {0x786558, 0x887119, 0x3153c9, 0x9f6537, 0x2053d5, 0x796016};
    H dc = GetDC(w);
    CHECK(dc, 20);
    fill(dc, (Rect){0, 0, 512, 384}, 0x3c2318);
    fill(dc, (Rect){24, 24, 488, 360}, 0xf9faf8);
    fill(dc, (Rect){24, 24, 488, 96}, 0x553d2a);
    fill(dc, (Rect){24, 96, 488, 104}, shades[phase]);
    CHECK(SetBkMode(dc, 1) && SetTextColor(dc, 0xffffff) != ~0u, 24);
    TEXT(52, L"セッション通知     " NAME);
    CHECK(SetTextColor(dc, 0x42291b) != ~0u, 26);
    TEXT(132, L"接続履歴");
    if (!phase) {
        TEXT(176, L"接続待ち");
    } else {
        TEXT(176, L"01   接続");
    }
    if (phase >= 2) {
        TEXT(204, L"02   切断");
    }
    if (phase >= 3) {
        TEXT(232, L"03   再接続");
    }
    if (phase >= 4) {
        TEXT(260, L"04   切断");
    }
    if (phase >= 5) {
        TEXT(288, L"05   再接続");
    }
    if (phase == Limit) {
        TEXT(324, L"通知の登録を解除しました");
    }
    CHECK(ReleaseDC(w, dc), 27);
}
static Word procedure(H w, U m, Word wp, Word lp) {
    if (m == 0x2b1) {
        CHECK(lp == session && phase < Limit, 30);
        if (active_at_start && phase == 1 && wp == 3) {
            // A connection between registration and the initial query.
            active_at_start = 0;
            return 0;
        }
        CHECK(wp == ((phase & 1) ? 4 : 3), 31);
        ++phase;
        if (phase == Limit) {
            CHECK(WTSUnRegisterSessionNotification(w), 32);
            CHECK(!WTSUnRegisterSessionNotification(w) && GetLastError() == 87, 33);
        }
        paint(w);
        return 0;
    }
    if (m == 0x100 && wp == 27) {
        H peer = FindWindowW(PEER, 0);
        CHECK(peer && PostMessageW(peer, 16, 0, 0), 34);
        m = 16;
    }
    if (m == 16) {
        CHECK(phase == Limit && state() == 0, 35);
        CHECK(DestroyWindow(w), 36);
        return 0;
    }
    if (m == 2) {
        PostQuitMessage(0);
        return 0;
    }
    return DefWindowProcW(w, m, wp, lp);
}
void start(void) {
    wc.proc = procedure;
    wc.instance = GetModuleHandleW(0);
    wc.name = NAME;
    CHECK(RegisterClassW(&wc), 1);
    H w =
        CreateWindowExW(0, wc.name, L"接続履歴", 0x80000000, 0, 0, 512, 384, 0, 0, wc.instance, 0);
    CHECK(w && ProcessIdToSessionId(GetCurrentProcessId(), &session), 2);
    ShowWindow(w, 5);
    CHECK(!WTSRegisterSessionNotification(0, 0) && GetLastError() == 1400, 3);
    CHECK(!WTSRegisterSessionNotification(w, 2) && GetLastError() == 87, 4);
    CHECK(WTSRegisterSessionNotification(w, All), 5);
    CHECK(WTSRegisterSessionNotification(w, 0) && WTSUnRegisterSessionNotification(w), 6);
    phase = active_at_start = state() == 0;
    paint(w);
    for (;;) {
        int more = GetMessageW(&msg, 0, 0, 0);
        CHECK(more != -1, 7);
        if (!more)
            ExitProcess((U)msg.wp);
        DispatchMessageW(&msg);
    }
}
