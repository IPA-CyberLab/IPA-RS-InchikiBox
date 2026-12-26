// An allocator may decline HEAP_REALLOC_IN_PLACE_ONLY even when shrinking.
// Print one digit per heap so the two behaviors remain distinguishable.
typedef unsigned U;
typedef unsigned char B;
typedef unsigned long long N;
typedef void *H;
#define API __declspec(dllimport)
API H GetStdHandle(U);
API int WriteFile(H, const void *, U, U *, H);
API __declspec(noreturn) void ExitProcess(U);
API H GetProcessHeap(void);
API H HeapCreate(U, N, N);
API int HeapDestroy(H);
API H RtlCreateHeap(U, H, N, N, H, H);
API H RtlAllocateHeap(H, U, N);
API H HeapReAlloc(H, U, H, N);
API H RtlReAllocateHeap(H, U, H, N);
API N RtlSizeHeap(H, U, H);
API B RtlFreeHeap(H, U, H);
static B shrink(H h) {
    if (!h)
        ExitProcess(1);
    B *p = RtlAllocateHeap(h, 8, 37);
    if (!p)
        ExitProcess(2);
    p[0] = 0x78;
    p = HeapReAlloc(h, 8, p, 1573);
    if (!p || p[0] != 0x78)
        ExitProcess(3);
    p[1572] = 0x26;
    B *q = RtlReAllocateHeap(h, 16, p, 21);
    if (q) {
        if (q != p || RtlSizeHeap(h, 0, p) != 21)
            ExitProcess(4);
    } else {
        if (RtlSizeHeap(h, 0, p) != 1573 || p[1572] != 0x26)
            ExitProcess(5);
    }
    if (p[0] != 0x78 || !RtlFreeHeap(h, 0, p))
        ExitProcess(6);
    return q ? '1' : '0';
}
void start(void) {
    H heaps[] = {GetProcessHeap(), RtlCreateHeap(2, 0, 0, 0, 0, 0), HeapCreate(1, 4096, 65536),
                 HeapCreate(0, 4096, 0)};
    B result[4];
    for (U i = 0; i < 4; i++) {
        result[i] = shrink(heaps[i]);
        if (i && !HeapDestroy(heaps[i]))
            ExitProcess(7);
    }
    U written;
    ExitProcess(WriteFile(GetStdHandle(-11), result, 4, &written, 0) && written == 4 ? 0 : 8);
}
