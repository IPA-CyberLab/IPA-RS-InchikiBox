// One hidden window and two threads. The UI must keep processing events
// while the other thread sleeps. No host timing threshold is assumed.
typedef unsigned int U;
typedef unsigned long long Q;
typedef unsigned short W;
typedef void *H;
typedef Q (*Proc)(H, U, Q, Q);
typedef void (*Timer)(H, U, Q, U);
typedef struct {
    U style;
    Proc proc;
    int extra, local;
    H instance, icon, cursor, brush;
    const W *menu, *name;
} Class;
typedef struct {
    H hwnd;
    U code;
    Q wp, lp;
    U time;
    int x, y;
    U private_field;
} Msg;
#define API __declspec(dllimport)
API H GetModuleHandleW(const W *);
API __declspec(noreturn) void ExitProcess(U);
API H CreateThread(void *, Q, U (*)(void *), void *, U, U *);
API U ResumeThread(H);
API int CloseHandle(H);
API U GetCurrentThreadId(void);
API U WaitForSingleObject(H, U);
API U GetLastError(void);
API void Sleep(U);
API Q GetTickCount64(void);
API int QueryPerformanceCounter(Q *);
API int QueryPerformanceFrequency(Q *);
API void GetSystemTimeAsFileTime(Q *);
API void GetSystemTimePreciseAsFileTime(Q *);
API W RegisterClassW(const Class *);
API H CreateWindowExW(U, const W *, const W *, U, int, int, int, int, H, H, H, H);
API Q DefWindowProcW(H, U, Q, Q);
API int DestroyWindow(H);
API void PostQuitMessage(int);
API int GetMessageW(Msg *, H, U, U);
API int PeekMessageW(Msg *, H, U, U, U);
API int PostMessageW(H, U, Q, Q);
API int PostThreadMessageW(U, U, Q, Q);
API Q DispatchMessageW(const Msg *);
API long GetMessageTime(void);
API Q SetTimer(H, Q, U, Timer);
API int KillTimer(H, Q);
#define CHECK(test, code)                                                                          \
    do {                                                                                           \
        if (!(test))                                                                               \
            ExitProcess(code);                                                                     \
    } while (0)
enum { ToWindow = 0x8001, ToThread = 0x8002, Tick = 0x113 };
static U ui;
static Q id;
static volatile U phase;
static Class cls;
static Msg msg;
static Q proc(H h, U code, Q wp, Q lp) {
    if (code == ToWindow) {
        CHECK(GetCurrentThreadId() == ui && wp == 123 && lp == 456, 21);
        phase = 1;
        return 77;
    }
    return DefWindowProcW(h, code, wp, lp);
}
static U background(void *window) {
    Sleep(15);
    CHECK(PostMessageW(window, ToWindow, 123, 456), 22);
    CHECK(PostThreadMessageW(ui, ToThread, 222, 333), 23);
    return 0;
}
static void on_timer(H h, U code, Q value, U stamp) {
    (void)stamp;
    CHECK(!h && code == Tick && value == id && phase == 1, 24);
    CHECK(KillTimer(0, id), 25);
    phase = 2;
    PostQuitMessage(19);
}
void start(void) {
    Q freq, begin, end, time, precise;
    U tid;
    ui = GetCurrentThreadId();
    cls.proc = proc;
    cls.name = L"動作確認";
    cls.instance = GetModuleHandleW(0);
    CHECK(RegisterClassW(&cls), 1);
    H win = CreateWindowExW(0, cls.name, L"通知", 0x80000000, 0, 0, 160, 96, 0, 0, cls.instance, 0);
    CHECK(win, 2);
    H child = CreateThread(0, 0, background, win, 4, &tid);
    CHECK(child && tid != ui, 3);
    CHECK(!PostThreadMessageW(tid, ToThread, 1, 2) && GetLastError() == 1444, 4);
    CHECK(!PeekMessageW(&msg, win, ToWindow, ToWindow, 0), 5);
    CHECK(QueryPerformanceFrequency(&freq) && freq && QueryPerformanceCounter(&begin), 6);
    Q ticks = GetTickCount64();
    CHECK(ResumeThread(child) == 1, 7);
    CHECK(GetMessageW(&msg, (H)-1, ToThread, ToThread) > 0 && !msg.hwnd && msg.code == ToThread &&
              msg.wp == 222 && msg.lp == 333 && (U)GetMessageTime() == msg.time,
          8);
    CHECK(PeekMessageW(&msg, win, ToWindow, ToWindow, 0) && msg.code == ToWindow, 9);
    CHECK(PeekMessageW(&msg, win, ToWindow, ToWindow, 1) && DispatchMessageW(&msg) == 77 &&
              phase == 1,
          10);
    CHECK(!PeekMessageW(&msg, win, ToWindow, ToWindow, 1), 11);
    CHECK(!WaitForSingleObject(child, 2000) && CloseHandle(child), 12);
    id = SetTimer(0, 0, 12, on_timer);
    CHECK(id, 13);
    CHECK(GetMessageW(&msg, 0, Tick, Tick) > 0 && msg.code == Tick && msg.wp == id, 14);
    DispatchMessageW(&msg);
    CHECK(phase == 2 && !GetMessageW(&msg, 0, ToThread, ToThread) && msg.code == 18 && msg.wp == 19,
          15);
    CHECK(QueryPerformanceCounter(&end) && end > begin && GetTickCount64() >= ticks, 16);
    GetSystemTimeAsFileTime(&time);
    GetSystemTimePreciseAsFileTime(&precise);
    CHECK(time > 116444736000000000ULL && precise > 116444736000000000ULL, 17);
    CHECK(DestroyWindow(win), 18);
    ExitProcess(0);
}
