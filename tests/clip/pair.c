// Run only on a disposable test desktop. The test takes the clipboard.
typedef void *Handle;
typedef unsigned long D;
typedef unsigned long long Word;
typedef unsigned short W;
typedef Word (*Proc)(Handle, D, Word, Word);
typedef struct {
    D style;
    Proc proc;
    int classBytes, windowBytes;
    Handle instance, icon, cursor, background;
    const W *menu, *name;
} Class;
#define API __declspec(dllimport)
API Handle GetModuleHandleW(const W *);
API __declspec(noreturn) void ExitProcess(D);
API Handle CreateEventW(Handle, int, int, const W *);
API int CloseHandle(Handle);
API D WaitForSingleObject(Handle, D);
API int SetEvent(Handle);
API Handle GlobalAlloc(D, Word);
API Handle GlobalLock(Handle);
API int GlobalUnlock(Handle);
#ifdef VIEW
API D GlobalFlags(Handle);
#endif
API D GetLastError(void);
API void SetLastError(D);
API W RegisterClassW(const Class *);
API Handle CreateWindowExW(D, const W *, const W *, D, int, int, int, int, Handle, Handle, Handle,
                           Handle);
API Word DefWindowProcW(Handle, D, Word, Word);
API int DestroyWindow(Handle);
API int OpenClipboard(Handle);
API int EmptyClipboard(void);
API Handle SetClipboardData(D, Handle);
API Handle GetClipboardData(D);
API int IsClipboardFormatAvailable(D);
API int CloseClipboard(void);
API D GetClipboardSequenceNumber(void);
#define CHECK(condition, n)                                                                        \
    do {                                                                                           \
        if (!(condition))                                                                          \
            ExitProcess(n);                                                                        \
    } while (0)
static const W text[] = L"日本語とｶﾅ\r\n";
static Class wc;
#ifdef PUMP
#define WRITER 1
typedef struct {
    Handle hwnd;
    D message;
    Word wp, lp;
    D time, x, y, pad;
} Message;
API int GetMessageW(Message *, Handle, D, D);
API Word DispatchMessageW(Message *);
API void PostQuitMessage(int);
static Message next;
static volatile int destroyed;
#endif
static Word procedure(Handle w, D m, Word wp, Word lp) {
#ifdef PUMP
    if (m == 0x307) {
        destroyed++;
        PostQuitMessage(71);
        return 0;
    }
#endif
    return DefWindowProcW(w, m, wp, lp);
}
void start(void) {
    wc.name = L"転送窓";
    wc.proc = procedure;
    wc.instance = GetModuleHandleW(0);
    CHECK(RegisterClassW(&wc), 1);
    Handle w =
        CreateWindowExW(0, wc.name, L"転送", 0x80000000, 0, 0, 160, 96, 0, 0, wc.instance, 0);
    CHECK(w, 2);
    Handle available = CreateEventW(0, 1, 0, L"複写済");
    Handle received = CreateEventW(0, 1, 0, L"貼付済");
    CHECK(available && received, 3);
#ifdef WRITER
    D before = GetClipboardSequenceNumber();
    CHECK(OpenClipboard(w), 4);
    CHECK(EmptyClipboard(), 5);
    Handle h = GlobalAlloc(0x42, sizeof text);
    W *p = GlobalLock(h);
    CHECK(p, 6);
    for (unsigned i = 0; i < sizeof text / 2; i++)
        p[i] = text[i];
    SetLastError(0);
    CHECK(!GlobalUnlock(h) && GetLastError() == 0, 7);
    CHECK(SetClipboardData(13, h), 8);
    CHECK(CloseClipboard(), 9);
    CHECK(before != GetClipboardSequenceNumber(), 10);
    CHECK(SetEvent(available), 11);
#ifdef PUMP
    // EmptyClipboard in the reader synchronously notifies this window.
    // A non-pumping wait here can deadlock until its timeout.
    for (;;) {
        int more = GetMessageW(&next, 0, 0, 0);
        CHECK(more != -1, 24);
        if (!more)
            break;
        DispatchMessageW(&next);
    }
    CHECK(destroyed == 1 && next.wp == 71, 25);
#endif
    CHECK(WaitForSingleObject(received, 4000) == 0, 12);
#else
    CHECK(WaitForSingleObject(available, 4000) == 0, 13);
    CHECK(IsClipboardFormatAvailable(13), 14);
    CHECK(OpenClipboard(w), 15);
    Handle h = GetClipboardData(13);
    const W *p = GlobalLock(h);
    CHECK(h && p, 16);
    for (unsigned i = 0; i < sizeof text / 2; i++)
        CHECK(p[i] == text[i], 17);
#ifdef VIEW
    // A clipboard view can be backed by a fixed allocation in the receiving
    // process, even when the producer transferred a movable allocation.
    CHECK(p == h, 26);
    CHECK(!(GlobalFlags(h) & 255), 27);
    SetLastError(0);
    CHECK(GlobalUnlock(h), 28);
    CHECK(GetLastError() == 0, 29);
#else
    SetLastError(0);
    CHECK(!GlobalUnlock(h) && GetLastError() == 0, 18);
#endif
    CHECK(EmptyClipboard(), 19);
    CHECK(CloseClipboard(), 20);
    CHECK(SetEvent(received), 21);
#endif
    CHECK(CloseHandle(available) && CloseHandle(received), 22);
    CHECK(DestroyWindow(w), 23);
    ExitProcess(0);
}
