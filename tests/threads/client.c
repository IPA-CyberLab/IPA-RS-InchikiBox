// Three Windows threads, a shared stack object and a single manual-reset gate.
typedef unsigned long D;
typedef void *H;
typedef D (*Worker)(void *);
#define API __declspec(dllimport)
API __declspec(noreturn) void ExitProcess(D);
API __declspec(noreturn) void ExitThread(D);
API H CreateThread(void *, unsigned long long, Worker, void *, D, D *);
API D ResumeThread(H);
API D GetThreadId(H);
API D GetCurrentThreadId(void);
API D GetCurrentProcessId(void);
API int GetExitCodeThread(H, D *);
API D TlsAlloc(void);
API int TlsFree(D);
API int TlsSetValue(D, void *);
API void *TlsGetValue(D);
API D GetLastError(void);
API void SetLastError(D);
API H CreateEventW(void *, int, int, const unsigned short *);
API int SetEvent(H);
API int ResetEvent(H);
API D WaitForSingleObject(H, D);
API void Sleep(D);
API int CloseHandle(H);
#define CHECK(t, n)                                                                                \
    do {                                                                                           \
        if (!(t))                                                                                  \
            ExitProcess(n);                                                                        \
    } while (0)
#pragma section(".tls", read, write)
#pragma section(".tls$ZZZ", read, write)
__declspec(allocate(".tls")) unsigned char first;
__declspec(thread) volatile D local = 0x1234;
__declspec(allocate(".tls$ZZZ")) unsigned char end;
D _tls_index;
static volatile D attached, detached;
static void attach(void *base, D reason, void *reserved) {
    (void)base;
    (void)reserved;
    if (reason == 1 && local == 0x1234)
        local = 0x5678;
    if (reason == 2 && local == 0x1234) {
        local = 0x1111;
        attached++;
    }
    if (reason == 3 && (local == 41 || local == 42))
        detached++;
}
typedef void (*Callback)(void *, D, void *);
static Callback const callbacks[] = {attach, 0};
const struct {
    void *begin, *end, *index;
    Callback const *list;
    D zero_fill, flags;
} _tls_used = {&first, &end, &_tls_index, callbacks, 0, 0};
typedef struct {
    D number;
    volatile D id;
} Arg;
static D parent, pid, slot;
static H gate;
static volatile D counter;
static D work(void *data) {
    Arg *arg = data;
    D id = GetCurrentThreadId();
    arg->id = id;
    CHECK(id && id != parent && GetCurrentProcessId() == pid, 20);
    CHECK(local == 0x1111 && !TlsGetValue(slot), 21);
    local = arg->number;
    CHECK(TlsSetValue(slot, arg), 22);
    CHECK(WaitForSingleObject(gate, 4000) == 0, 23);
    SetLastError(id);
    Sleep(0);
    CHECK(GetLastError() == id, 24);
    for (D i = 0; i < 513; i++)
        __atomic_fetch_add(&counter, 1, __ATOMIC_SEQ_CST);
    Sleep(1);
    CHECK(TlsGetValue(slot) == arg && arg->number == local, 25);
    if (local == 42)
        ExitThread(local);
    return local;
}
void start(void) {
    Arg a = {41, 0}, b = {42, 0};
    parent = GetCurrentThreadId();
    pid = GetCurrentProcessId();
    slot = TlsAlloc();
    CHECK(slot != 0xffffffff && local == 0x5678 && TlsSetValue(slot, &a), 1);
    gate = CreateEventW(0, 1, 0, 0);
    CHECK(gate, 2);
    D firstId = 0, secondId = 0, result = 0;
    H one = CreateThread(0, 0, work, &a, 4, &firstId);
    CHECK(one && firstId && firstId == GetThreadId(one), 3);
    CHECK(GetExitCodeThread(one, &result) && result == 259 && !a.id, 4);
    CHECK(WaitForSingleObject(one, 2) == 258, 5);
    H two = CreateThread(0, 0, work, &b, 0, &secondId);
    CHECK(two && secondId && firstId != secondId, 6);
    CHECK(ResumeThread(one) == 1 && WaitForSingleObject(two, 0) == 258, 7);
    CHECK(SetEvent(gate), 8);
    CHECK(WaitForSingleObject(one, 4000) == 0 && WaitForSingleObject(two, 4000) == 0, 9);
    CHECK(GetExitCodeThread(one, &result) && result == 41, 10);
    CHECK(GetExitCodeThread(two, &result) && result == 42, 11);
    CHECK(a.id == firstId && b.id == secondId, 12);
    CHECK(counter == 1026 && attached == 2 && detached == 2, 13);
    CHECK(TlsGetValue(slot) == &a && local == 0x5678, 14);
    CHECK(CloseHandle(two) && CloseHandle(one), 15);
    CHECK(!GetExitCodeThread(one, &result) && GetLastError() == 6, 16);
    CHECK(ResetEvent(gate) && WaitForSingleObject(gate, 2) == 258, 17);
    CHECK(CloseHandle(gate) && TlsFree(slot), 18);
    ExitProcess(0);
}
