// Build for CX16 and FEAT_LSE. The two processes exchange no host pointers.
typedef unsigned U;
typedef unsigned short W;
typedef unsigned long long Q;
typedef unsigned __int128 Pair;
typedef void *H;
#define API __declspec(dllimport)
API U GetLastError(void);
API void SetLastError(U);
API __declspec(noreturn) void ExitProcess(U);
API int CloseHandle(H);
API int WriteFile(H, const void *, U, U *, H);
API H GetStdHandle(U);
API H CreateEventW(H, int, int, const W *);
API int SetEvent(H);
API U WaitForSingleObject(H, U);
API H CreateFileMappingW(H, H, U, U, U, const W *);
API H MapViewOfFile(H, U, U, U, Q);
API int UnmapViewOfFile(const void *);
#define CHECK(x, n)                                                                                \
    do {                                                                                           \
        if (!(x))                                                                                  \
            ExitProcess(n);                                                                        \
    } while (0)

typedef struct {
    Pair count;
    Q total;
    U bits;
    W step;
    unsigned char ticket;
} Shared;
_Static_assert(_Alignof(Shared) == 16, "Need a 16-byte aligned pair");
enum { Order = __ATOMIC_SEQ_CST, Steps = 48 };

static Pair state(Q n) {
    return ((Pair)(0 - n) << 64) | n;
}
static void advance(Shared *p, U other) {
    Pair seen = 0;
    for (U i = 0; i < Steps; ++i) {
        do {
            // Every failed compare must return both halves from one update.
            CHECK((Q)seen < Steps * 2 && seen == state((Q)seen), 8);
        } while (
            !__atomic_compare_exchange_n(&p->count, &seen, state((Q)seen + 1), 0, Order, Order));
        CHECK(__atomic_fetch_add(&p->ticket, 1, Order) < Steps * 2, 9);
        CHECK(__atomic_fetch_add(&p->step, 641, Order) < Steps * 2 * 641, 10);
        __atomic_fetch_add(&p->total, 0x100000001ull, Order);
    }
    __atomic_fetch_or(&p->bits, other ? 0x80000000u : 1, Order);
}
static void emit(const char *role) {
    U n;
    CHECK(WriteFile(GetStdHandle(-11), role, 1, &n, 0) && n == 1, 18);
}
void start(void) {
    SetLastError(0);
    H h = CreateFileMappingW((H)-1, 0, 4, 0, 4096, L"InchikiBox原子対");
    U other = GetLastError();
    CHECK(h && (!other || other == 183), 1);
    Shared *p = MapViewOfFile(h, 2, 0, 0, 0);
    H go = CreateEventW(0, 0, 0, L"InchikiBox対開始");
    H ack = CreateEventW(0, 0, 0, L"InchikiBox対完了");
    CHECK(p && go && ack && !((Q)p & 15), 2);
    if (!other) {
        emit("A");
        CHECK(SetEvent(go), 3);
        advance(p, 0);
        CHECK(!WaitForSingleObject(ack, 5000), 4);
        Pair seen = 0;
        CHECK(!__atomic_compare_exchange_n(&p->count, &seen, 0, 0, Order, Order) &&
                  seen == state(Steps * 2),
              11);
        CHECK(__atomic_compare_exchange_n(&p->count, &seen, 0, 0, Order, Order), 12);
        CHECK(__atomic_exchange_n(&p->bits, 0x4242u, Order) == 0x80000001u, 13);
        CHECK(p->ticket == Steps * 2 && p->step == (W)(Steps * 2 * 641), 14);
        CHECK(p->total == (Steps * 2 * 0x100000001ull), 15);
    } else {
        CHECK(!WaitForSingleObject(go, 5000), 5);
        advance(p, 1);
        emit("B");
        CHECK(SetEvent(ack), 6);
    }
    CHECK(UnmapViewOfFile(p) && CloseHandle(go) && CloseHandle(ack) && CloseHandle(h), 7);
    ExitProcess(0);
}
