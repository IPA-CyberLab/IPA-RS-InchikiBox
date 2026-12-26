typedef unsigned long D;
__declspec(dllimport) __declspec(noreturn) void ExitProcess(D);
__declspec(dllimport) void *GetModuleHandleW(const unsigned short *);
__declspec(dllimport) D TlsAlloc(void);
__declspec(dllimport) int TlsSetValue(D, void *);
__declspec(dllimport) void *TlsGetValue(D);
__declspec(dllimport) int TlsFree(D);
__declspec(dllimport) D GetLastError(void);
__declspec(dllimport) void SetLastError(D);
#pragma section(".tls", read, write)
#pragma section(".tls$ZZZ", read, write)
__declspec(allocate(".tls")) unsigned char first;
__declspec(thread) volatile D value = 0x1234;
__declspec(allocate(".tls$ZZZ")) unsigned char end;
D _tls_index;
static void *volatile attached;
static void attach(void *base, D reason, void *reserved) {
    (void)reserved;
    if (reason == 1) {
        attached = base;
        if (value == 0x1234)
            value = 0x5678;
    }
}
typedef void (*Callback)(void *, D, void *);
static Callback const callbacks[] = {attach, 0};
const struct {
    void *begin, *end, *index;
    Callback const *list;
    D zero_fill, flags;
} _tls_used = {&first, &end, &_tls_index, callbacks, 0, 0};

void start(void) {
    if (!attached || GetModuleHandleW(0) != attached)
        ExitProcess(1);
    if (value != 0x5678)
        ExitProcess(2);
    D index = TlsAlloc();
    if (index == 0xffffffff)
        ExitProcess(3);
    SetLastError(123);
    if (TlsGetValue(index) || GetLastError())
        ExitProcess(4);
    if (!TlsSetValue(index, attached) || TlsGetValue(index) != attached)
        ExitProcess(5);
    if (!TlsFree(index))
        ExitProcess(6);
    ExitProcess(0);
}
