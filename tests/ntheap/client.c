// Compare public heap operations and native exports on the same storage.
// Record relative counts: Windows can create extra heaps at startup.
typedef unsigned U;
typedef unsigned char B;
typedef unsigned long long N;
typedef void *H;
#define API __declspec(dllimport)
API H GetStdHandle(U);
API int WriteFile(H, const void *, U, U *, H);
API __declspec(noreturn) void ExitProcess(U);
API U GetLastError(void);
API void SetLastError(U);
API H GetProcessHeap(void);
API U GetProcessHeaps(U, H *);
API H HeapCreate(U, N, N);
API int HeapDestroy(H);
API H HeapAlloc(H, U, N);
API H HeapReAlloc(H, U, H, N);
API N HeapSize(H, U, H);
API int HeapValidate(H, U, H);
API int HeapFree(H, U, H);
API H RtlCreateHeap(U, H, N, N, H, H);
API H RtlDestroyHeap(H);
API U RtlGetProcessHeaps(U, H *);
API H RtlAllocateHeap(H, U, N);
API H RtlReAllocateHeap(H, U, H, N);
API N RtlSizeHeap(H, U, H);
API B RtlValidateHeap(H, U, H);
API B RtlFreeHeap(H, U, H);

static U output[96], used;
static H items[128];
static void note(U n) {
    if (used >= 95)
        ExitProcess(96);
    output[used++] = n;
}
static U locate(H h, int native) {
    U n = native ? RtlGetProcessHeaps(128, items) : GetProcessHeaps(128, items);
    if (n > 128)
        ExitProcess(10);
    U count = 0;
    for (U i = 0; i < n; i++)
        count += items[i] == h;
    return count;
}
static void roundtrip(H h) {
    note(locate(h, 1));
    note(locate(h, 0));
    SetLastError(0x1fee);
    B *p = RtlAllocateHeap(h, 8, 37);
    if (!p)
        ExitProcess(11);
    note((N)p & 15);
    note(p[0] + p[36]);
    note(HeapSize(h, 0, p));
    note(RtlSizeHeap(h, 0, p));
    note(!!HeapValidate(h, 0, p));
    p[0] = 93;
    p[36] = 77;
    p = HeapReAlloc(h, 8, p, 1573);
    if (!p)
        ExitProcess(12);
    note(p[0] + p[36]);
    note(p[37] + p[1572]);
    note(RtlSizeHeap(h, 0, p));
    note(RtlValidateHeap(h, 0, p));
    p = RtlReAllocateHeap(h, 16, p, 21);
    if (!p)
        ExitProcess(13);
    note(p[0]);
    note(HeapSize(h, 0, p));
    note(!!HeapFree(h, 0, p));
    p = HeapAlloc(h, 8, 0);
    if (!p)
        ExitProcess(14);
    note(RtlSizeHeap(h, 0, p));
    note(RtlFreeHeap(h, 0, p));
    note(!!HeapValidate(h, 0, 0));
    note(RtlValidateHeap(h, 0, 0));
    note(GetLastError());
}
void start(void) {
    H p = GetProcessHeap();
    U base = GetProcessHeaps(0, 0);
    note(base > 0);
    note(base == RtlGetProcessHeaps(0, 0));
    roundtrip(p);
    H h = HeapCreate(0, 4096, 0);
    H t = RtlCreateHeap(2, 0, 0, 0, 0, 0);
    H f = HeapCreate(1, 4096, 65536);
    if (!h || !t || !f)
        ExitProcess(15);
    note(GetProcessHeaps(0, 0) - base);
    note(RtlGetProcessHeaps(0, 0) - base);
    items[0] = 0;
    note(GetProcessHeaps(1, items) - base);
    note(items[0] != 0);
    items[0] = 0;
    note(RtlGetProcessHeaps(1, items) - base);
    note(items[0] != 0);
    roundtrip(t);
    roundtrip(f);
    roundtrip(h);
    note(!!HeapAlloc(h, 8, 737));
    note(!!RtlAllocateHeap(t, 8, 114));
    note(!!RtlAllocateHeap(f, 1, 65536 * 2));
    note(!!HeapDestroy(t));
    note(GetProcessHeaps(0, 0) - base);
    note(locate(h, 1));
    note(RtlDestroyHeap(h) == 0);
    note(GetProcessHeaps(0, 0) - base);
    note(locate(f, 0));
    note(!!HeapDestroy(f));
    note(GetProcessHeaps(0, 0) - base);
    output[95] = used;
    U done;
    ExitProcess(WriteFile(GetStdHandle(-11), output, sizeof output, &done, 0) &&
                        done == sizeof output
                    ? 0
                    : 97);
}
