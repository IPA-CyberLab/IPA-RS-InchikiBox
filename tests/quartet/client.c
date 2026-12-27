// All participants run this identical program. Their command lines select
// a role, a session tag and an independently observable exit status.
typedef unsigned U;
typedef unsigned short W;
typedef unsigned long long Q;
typedef void *H;
#define API __declspec(dllimport)
API const W *GetCommandLineW(void);
API U GetCurrentProcessId(void);
API U GetCurrentThreadId(void);
API H CreateEventW(H, int, int, const W *);
API int SetEvent(H);
API U WaitForMultipleObjects(U, const H *, int, U);
API H CreateFileMappingW(H, H, U, U, U, const W *);
API H MapViewOfFile(H, U, U, U, Q);
API int UnmapViewOfFile(const void *);
API int CloseHandle(H);
API H GetStdHandle(U);
API int WriteFile(H, const void *, U, U *, H);
API __declspec(noreturn) void ExitProcess(U);
#define CHECK(expr, step)                                                                          \
    do {                                                                                           \
        if (!(expr))                                                                               \
            ExitProcess(step);                                                                     \
    } while (0)
enum { Workers = 4, Rounds = 32 };
typedef struct {
    U pid, tid, tag;
} Id;
typedef struct {
    U total, arrived;
    Id peer[Workers];
} Page;

void start(void) {
    const W *args = GetCommandLineW();
    U len = 0;
    while (args[len])
        len++;
    CHECK(len >= 4 && args[len - 4] == ' ', 51);
    U slot = args[len - 3] - '1', tag = args[len - 2], status = args[len - 1] - '0';
    CHECK(slot < Workers && tag >= 0x4e00 && tag <= 0x9fff && status <= 9, 52);
    H mapping = CreateFileMappingW((H)-1, 0, 4, 0, 4096, L"InchikiBox共有試験四人組v1");
    CHECK(mapping, 53);
    Page *page = MapViewOfFile(mapping, 2, 0, 0, 0);
    CHECK(page, 54);
    H ready[Workers];
    W name[] = L"InchikiBox四人組待合室v1-1";
    for (U i = 0; i < Workers; i++) {
        name[sizeof name / sizeof(W) - 2] = '1' + i;
        ready[i] = CreateEventW(0, 1, 0, name);
        CHECK(ready[i], 55);
    }
    // One bit per participant. Even two copies of the same PE must have
    // distinct IDs. All four advance the same word with interlocked RMW.
    U bit = 1u << slot;
    CHECK(!(__atomic_fetch_or(&page->arrived, bit, __ATOMIC_SEQ_CST) & bit), 56);
    page->peer[slot].pid = GetCurrentProcessId();
    page->peer[slot].tid = GetCurrentThreadId();
    page->peer[slot].tag = tag;
    for (U j = 0; j < Rounds; j++)
        __atomic_fetch_add(&page->total, 1, __ATOMIC_SEQ_CST);
    CHECK(SetEvent(ready[slot]), 57);
    CHECK(!WaitForMultipleObjects(Workers, ready, 1, 5000), 58);
    CHECK(__atomic_load_n(&page->total, __ATOMIC_ACQUIRE) == Workers * Rounds, 59);
    CHECK(__atomic_load_n(&page->arrived, __ATOMIC_ACQUIRE) == (1u << Workers) - 1, 60);
    for (U i = 0; i < Workers; i++) {
        const Id *p = page->peer + i;
        CHECK(p->pid && p->tid && p->tag == tag, 61);
        for (U j = 0; j < i; j++)
            CHECK(p->pid != page->peer[j].pid && p->tid != page->peer[j].tid, 62);
        CHECK(CloseHandle(ready[i]), 63);
    }
    CHECK(UnmapViewOfFile(page) && CloseHandle(mapping), 64);
    U written;
    char result = 'A' + slot;
    CHECK(WriteFile(GetStdHandle(-11), &result, 1, &written, 0) && written == 1, 65);
    ExitProcess(status);
}
