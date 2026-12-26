// Inspect our own thread queue only. The popup starts off-screen and
// SW_SHOWNA does not request global foreground access.
#include "../editor/windows.h"
typedef struct {
    U bytes, flags;
    H active, focus, capture, menu, move, caret;
    Rect rect;
} Info;
_Static_assert(sizeof(Info) == 72, "GUITHREADINFO");
API H GetStdHandle(U);
API U GetLastError(void);
API void SetLastError(U);
API U GetCurrentThreadId(void);
API int EnableWindow(H, int);
API H GetActiveWindow(void);
API H SetActiveWindow(H);
API H GetFocus(void);
API H SetFocus(H);
API int GetGUIThreadInfo(U, Info *);
static U output[96], used, trace, states;
static Info info;
#ifdef FOCUS_PAIR
#include "../focuspair/pair.h"
#endif
static U state(H h) {
    return (GetActiveWindow() == h) | ((GetFocus() == h) << 1);
}
static Word proc(H h, U msg, Word wp, Word lp) {
    U event = msg == 6      ? (wp & 0xffff) ? 1 : 2
              : msg == 7    ? 3
              : msg == 8    ? 4
              : msg == 0x86 ? wp ? 5 : 6
              : msg == 10   ? wp ? 7 : 8
              : msg == 24   ? wp ? 9 : 10
              : msg == 2    ? 11
              : msg == 0x82 ? 12
                            : 0;
    if (event) {
        trace = trace * 16 + event;
        states = states * 4 + state(h);
    }
    return DefWindowProcW(h, msg, wp, lp);
}
static void inspect(H h, Word result, int check_error) {
    U err = GetLastError();
    if (used > 90)
        ExitProcess(9);
    output[used++] = result == (Word)h ? 2 : result ? 1 : 0;
    output[used++] = check_error ? err : 0;
    output[used++] = trace;
    output[used++] = states;
    info.bytes = sizeof info;
    U success = !!GetGUIThreadInfo(GetCurrentThreadId(), &info);
    output[used++] = state(h) + 4 * success + 8 * (info.active == h) + 16 * (info.focus == h) +
                     32 * !!(info.capture || info.menu || info.move || info.caret);
    trace = states = 0;
    SetLastError(0x1234);
}
#define TEST(x) inspect(h, (Word)(x), 0)
void start(void) {
    static Class c;
    c.name = L"フォーカス";
    c.instance = GetModuleHandleW(0);
    c.proc = proc;
    if (!RegisterClassW(&c))
        ExitProcess(1);
#ifdef FOCUS_PAIR
    coordinate(&c);
#endif
    H h = CreateWindowExW(0, c.name, c.name, 0x80000000, -120, -80, 48, 36, 0, 0, c.instance, 0);
    if (!h)
        ExitProcess(2);
    TEST(h);
    info.bytes = 71;
    inspect(h, GetGUIThreadInfo(GetCurrentThreadId(), &info), 1);
    inspect(h, (Word)SetFocus((H)0x12345678), 1);
    TEST(EnableWindow(h, 0));
    inspect(h, (Word)SetFocus(h), 1);
    TEST(EnableWindow(h, 1));
    TEST(ShowWindow(h, 8));
    TEST(SetActiveWindow(h));
    TEST(SetFocus(h));
    TEST(SetFocus(h));
    TEST(SetFocus(0));
    TEST(SetFocus(0));
    TEST(SetFocus(h));
    TEST(EnableWindow(h, 0));
    TEST(EnableWindow(h, 1));
    TEST(SetFocus(h));
    TEST(ShowWindow(h, 0));
    TEST(SetActiveWindow(0));
    TEST(DestroyWindow(h));
#ifdef FOCUS_PAIR
    if (!SetEvent(done))
        ExitProcess(21);
#endif
    output[95] = used;
    U n;
    ExitProcess(
        WriteFile(GetStdHandle(-11), output, sizeof output, &n, 0) && n == sizeof output ? 0 : 3);
}
