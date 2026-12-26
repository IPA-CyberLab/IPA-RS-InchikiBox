// Two copies share a page. Only named objects and page contents coordinate
// them. The section stays alive after its original handles are closed.
typedef unsigned U;
typedef unsigned short W;
typedef unsigned long long Q;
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
API H OpenFileMappingW(U, int, const W *);
API H MapViewOfFile(H, U, U, U, Q);
API int UnmapViewOfFile(const void *);
API Q VirtualQuery(const void *, void *, Q);
#define CHECK(x, n)                                                                                \
    do {                                                                                           \
        if (!(x))                                                                                  \
            ExitProcess(n);                                                                        \
    } while (0)
typedef struct {
    U sum;
    W text[2];
    Q stamp;
    char role[2];
} Shared;
static const W name[] = L"InchikiBox共有断片2026";
static void advance(volatile Shared *p) {
    for (U i = 0; i < 64; i++)
        __atomic_fetch_add(&p->sum, 1, __ATOMIC_SEQ_CST);
}
static void emit(Shared *p, U slot) {
    U n;
    CHECK(WriteFile(GetStdHandle(-11), p->role + slot, 1, &n, 0) && n == 1, 24);
}
void start(void) {
    SetLastError(0);
    H h = CreateFileMappingW((H)-1, 0, 4, 0, 4096, name);
    U other = GetLastError();
    CHECK(h && (other == 0 || other == 183), 1);
    Shared *p = MapViewOfFile(h, 2, 0, 0, 0);
#ifdef HOLD_NAME
    CHECK(p, 2);
#else
    // Original regression. Closing the last handle removes the name, so
    // the following type-collision check fails at step 5 when run alone.
    CHECK(p && CloseHandle(h), 2);
#endif
    Q info[6];
    CHECK(VirtualQuery(p, info, sizeof info) == sizeof info, 3);
    CHECK(info[0] == (Q)p && info[1] == (Q)p && info[3] == 4096 && (U)info[5] == 0x40000, 4);
    CHECK(!CreateEventW(0, 0, 0, name) && GetLastError() == 6, 5);
    H go = CreateEventW(0, 0, 0, L"InchikiBox書込開始2026");
    H ack = CreateEventW(0, 0, 0, L"InchikiBox書込終了2026");
    CHECK(go && ack, 6);
    if (other != 183) {
        CHECK(!p->sum && !p->stamp && !((unsigned char *)p)[4095], 7);
        p->text[0] = L'共';
        p->text[1] = L'有';
        p->stamp = 0x1020304050607080ull;
        ((unsigned char *)p)[4095] = 0x81;
        p->role[0] = 'A';
        emit(p, 0);
        CHECK(SetEvent(go), 8);
        advance(p);
        CHECK(WaitForSingleObject(ack, 4000) == 0, 9);
        CHECK(p->sum == 128 && p->stamp == 0x1020304050607081ull && p->role[1] == 'B', 10);
    } else {
        CHECK(WaitForSingleObject(go, 4000) == 0, 11);
        advance(p);
        H read = OpenFileMappingW(4, 0, name);
        CHECK(read, 12);
        CHECK(!MapViewOfFile(read, 2, 0, 0, 0) && GetLastError() == 5, 13);
        Shared *q = MapViewOfFile(read, 4, 0, 0, 4096);
        CHECK(q && q != p && CloseHandle(read), 14);
        CHECK(q->text[0] == L'共' && q->text[1] == L'有' && ((unsigned char *)q)[4095] == 0x81, 15);
        CHECK(q->stamp == 0x1020304050607080ull, 16);
        p->stamp++;
        p->role[1] = 'B';
        CHECK(q->role[1] == 'B', 17);
        emit(q, 1);
        CHECK(UnmapViewOfFile(q) && SetEvent(ack), 18);
    }
    CHECK(UnmapViewOfFile(p) && CloseHandle(go) && CloseHandle(ack), 19);
#ifdef HOLD_NAME
    CHECK(CloseHandle(h), 20);
#endif
    ExitProcess(0);
}
