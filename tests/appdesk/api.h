// Hand-written Windows LLP64 declarations. No CRT, SDK or window toolkit.
// The four processes never exchange a pointer or a Linux identifier.
#include "../editor/windows.h"
typedef struct {
    H dc;
    int erase;
    Rect bounds;
    int restore, incremental;
    unsigned char reserved[32];
} Paint;
typedef struct {
    U size;
    unsigned char unused[100];
} Startup;
typedef struct {
    H process, thread;
    U pid, tid;
} Pair;
typedef struct {
    W year, month, weekday, day, hour, minute, second, ms;
} Civil;
_Static_assert(sizeof(Paint) == 72 && sizeof(Startup) == 104 && sizeof(Pair) == 24 &&
                   sizeof(Civil) == 16,
               "Windows desktop ABI");
API H BeginPaint(H, Paint *);
API int EndPaint(H, const Paint *);
API int UpdateWindow(H);
API int InvalidateRect(H, const Rect *, int);
API H FindWindowW(const W *, const W *);
API H GetFocus(void);
API H SetFocus(H);
API Word SendMessageW(H, U, Word, Word);
API int SetForegroundWindow(H);
API short GetKeyState(int);
API H SetCapture(H);
API H GetCapture(void);
API int ReleaseCapture(void);
API U MsgWaitForMultipleObjectsEx(U, const H *, U, U, U);
API int PeekMessageW(Message *, H, U, U, U);
API int IsIconic(H);
API int IsZoomed(H);
API int GetSystemMetrics(int);
API int SetWindowPos(H, H, int, int, int, int, U);
API int SetWindowTextW(H, const W *);
API H CreateEventW(H, int, int, const W *);
API int SetEvent(H);
API int CreateProcessW(const W *, W *, H, H, int, U, H, const W *, Startup *, Pair *);
API U GetProcessId(H);
API U GetCurrentProcessId(void);
API int GetExitCodeProcess(H, U *);
API U WaitForSingleObject(H, U);
API U GetLastError(void);
API void GetLocalTime(Civil *);
API int FlushFileBuffers(H);
API int MoveFileExW(const W *, const W *, U);
API int GetFileSizeEx(H, Word *);
API H GlobalFree(H);
API Word GlobalSize(H);
#define CHECK(x, n)                                                                                \
    do {                                                                                           \
        if (!(x))                                                                                  \
            ExitProcess(n);                                                                        \
    } while (0)
#define COUNT(a) (sizeof(a) / sizeof((a)[0]))
#ifdef _M_ARM64
#define ARCH L"ARM64"
#else
#define ARCH L"x64"
#endif
enum { Home, Paper, Calculator, Month, Arrived = 0x8071, Departed, Quit = 0x0010 };
#ifndef HOME_TITLE
#define HOME_TITLE L"アプリ一覧"
#endif
static const W *const label[] = {HOME_TITLE, L"メモ帳", L"電卓", L"カレンダー"};
static const W *const classes[] = {L"Inchiki.Launchpad", L"Inchiki.Paper", L"Inchiki.Calculator",
                                   L"Inchiki.Month"};
static const W *const events[] = {L"机を閉じる", L"メモ帳を開く", L"電卓を開く", L"暦を開く"};
static H window, instance;
static int tall;
static H stop_event;
static int ready, closing, pressed;

static inline U length(const W *s) {
    U n = 0;
    while (s[n])
        ++n;
    return n;
}
static inline U bgr(U rgb) {
    return (rgb >> 16) | (rgb & 0xff00) | ((rgb & 255) << 16);
}
static inline Rect area(void) {
    Rect r;
    CHECK(GetClientRect(window, &r), 1);
    return r;
}
static inline void refresh(void) {
    if (ready)
        CHECK(InvalidateRect(window, 0, 0) && UpdateWindow(window), 2);
}
static inline void block(H dc, int x, int y, int w, int h, U color) {
    H brush = CreateSolidBrush(bgr(color));
    Rect r = {x, y, x + w, y + h};
    CHECK(brush && FillRect(dc, &r, brush) && DeleteObject(brush), 3);
}
static inline void text(H dc, int x, int y, const W *s, U color) {
    CHECK(SetTextColor(dc, bgr(color)) != ~0u && TextOutW(dc, x, y, s, length(s)), 4);
}
static inline void digits(W *out, U n, U places) {
    while (places) {
        out[--places] = '0' + n % 10;
        n /= 10;
    }
}
static inline int contains(int x, int y, int left, int top, int width, int height) {
    return x >= left && x < left + width && y >= top && y < top + height;
}
static inline int copy_text(const W *s) {
    U n = length(s) + 1;
    H data = GlobalAlloc(2, 2 * n);
    if (!data)
        return 0;
    W *p = GlobalLock(data);
    if (p) {
        for (U i = 0; i < n; i++)
            p[i] = s[i];
        GlobalUnlock(data);
        if (OpenClipboard(window)) {
            int ok = EmptyClipboard() && SetClipboardData(13, data);
            CHECK(CloseClipboard(), 5);
            if (ok)
                return 1;
        }
    }
    CHECK(!GlobalFree(data), 6);
    return 0;
}
