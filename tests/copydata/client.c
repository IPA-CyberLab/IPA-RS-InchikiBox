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
API H CreateEventW(H, int, int, const W *);
API U GetLastError(void);
API void SetLastError(U);
API U GetCurrentProcessId(void);
API U GetCurrentThreadId(void);
API int SetEvent(H);
API int CloseHandle(H);
API U WaitForSingleObject(H, U);
API H FindWindowW(const W *, const W *);
API Word SendMessageW(H, U, Word, Word);
API int IsWindow(H);
API int InSendMessage(void);
API U InSendMessageEx(H);
API U GetWindowThreadProcessId(H, U *);
API int SetWindowTextW(H, const W *);
API int GetWindowTextLengthW(H);
API int GetClassNameW(H, W *, int);
typedef struct {
    Word type;
    U length;
    const W *data;
} Packet;
_Static_assert(sizeof(Packet) == 24, "COPYDATASTRUCT");
#define CHECK(x, n)                                                                                \
    do {                                                                                           \
        if (!(x))                                                                                  \
            ExitProcess(n);                                                                        \
    } while (0)
enum { Copy = 0x4a, Sum = 0x8003, Finish = 0x8004 };
static const W receive[] = L"InchikiBox受信2026", send[] = L"InchikiBox送信2026",
               payload[] = L"東京から大阪へ";
static const W ready_name[] = L"受信準備", sent_name[] = L"送信準備", accepted[] = L"受信完了";
static Class wc;
static H ready, done;
static volatile unsigned step;
static int same(const W *a, const W *b) {
    for (unsigned i = 0; i < 48; i++) {
        if (a[i] != b[i])
            return 0;
        if (!a[i])
            return 1;
    }
    return 0;
}
static void paint(H w, U color) {
    Rect r;
    H dc = GetDC(w), brush = CreateSolidBrush(color);
    CHECK(GetClientRect(w, &r) && brush && dc && FillRect(dc, &r, brush), 30);
    CHECK(GetPixel(dc, 10, 10) == color && DeleteObject(brush) && ReleaseDC(w, dc), 31);
}
static void peer(H h, const W *name, const W *title) {
    U pid;
    U tid = GetWindowThreadProcessId(h, &pid);
    CHECK(IsWindow(h) && pid && tid && pid != GetCurrentProcessId() && tid != GetCurrentThreadId(),
          11);
    W text[48];
    CHECK(GetClassNameW(h, text, 48) && same(text, name), 12);
    CHECK(GetWindowTextLengthW(h) == 4 && GetWindowTextW(h, text, 48) == 4 && same(text, title),
          13);
}
static Word procedure(H w, U m, Word wp, Word lp) {
    if (m == Copy) {
        CHECK(!step && InSendMessage() && (InSendMessageEx(0) & 1), 14);
        CHECK(wp && lp && (H)wp == FindWindowW(send, sent_name), 15);
        peer((H)wp, send, sent_name);
        const Packet *p = (const Packet *)lp;
        CHECK(p->type == 0x7889aabbccdd1133ull && p->length == sizeof payload &&
                  same(p->data, payload),
              16);
        CHECK(SetWindowTextW(w, accepted), 17);
        paint(w, 0xcd873a);
        step = 1;
        return 1;
    }
    if (m == Sum) {
        CHECK(step == 1 && InSendMessage() && wp == 0x234567889abcdef0ull && lp == 0x98765432u, 18);
        step = 2;
        return wp + lp;
    }
    if (m == Finish) {
        CHECK(step == 2 && !InSendMessage() && !InSendMessageEx(0) && wp == 11 && lp == 19, 19);
        step = 3;
        CHECK(SetEvent(done), 20);
        return 0;
    }
    return DefWindowProcW(w, m, wp, lp);
}
void start(void) {
    SetLastError(0);
    ready = CreateEventW(0, 0, 0, L"InchikiBox送信待機2026");
    int first = GetLastError() != 183;
    done = CreateEventW(0, 0, 0, L"InchikiBox送信終了2026");
    CHECK(ready && done, 1);
    wc.proc = procedure;
    wc.name = first ? receive : send;
    wc.instance = GetModuleHandleW(0);
    CHECK(RegisterClassW(&wc), 2);
    H w = CreateWindowExW(0, wc.name, first ? ready_name : sent_name, 0x80000000, 0, 0, 160, 96, 0,
                          0, wc.instance, 0);
    CHECK(w && IsWindow(w) && FindWindowW(wc.name, 0) == w, 3);
    U pid;
    CHECK(GetWindowThreadProcessId(w, &pid) == GetCurrentThreadId() && pid == GetCurrentProcessId(),
          4);
    ShowWindow(w, 5);
    if (first) {
        CHECK(SetEvent(ready), 5);
        while (step != 3) {
            Message msg;
            CHECK(GetMessageW(&msg, 0, 0, 0) > 0, 6);
            DispatchMessageW(&msg);
        }
    } else {
        CHECK(WaitForSingleObject(ready, 4000) == 0, 7);
        H target = FindWindowW(receive, ready_name);
        CHECK(target && target != w && !FindWindowW(send, ready_name), 8);
        peer(target, receive, ready_name);
        Packet p = {0x7889aabbccdd1133ull, sizeof payload, payload};
        CHECK(SendMessageW(target, Copy, (Word)w, (Word)&p) == 1, 9);
        CHECK(!InSendMessage() && !FindWindowW(receive, ready_name) &&
                  FindWindowW(receive, accepted) == target,
              10);
        CHECK(SendMessageW(target, Sum, 0x234567889abcdef0ull, 0x98765432u) ==
                  0x2345678933333322ull,
              21);
        paint(w, 0x589941);
        CHECK(PostMessageW(target, Finish, 11, 19), 22);
        CHECK(WaitForSingleObject(done, 4000) == 0, 23);
    }
    CHECK(DestroyWindow(w) && !IsWindow(w) && CloseHandle(ready) && CloseHandle(done), 24);
    ExitProcess(0);
}
