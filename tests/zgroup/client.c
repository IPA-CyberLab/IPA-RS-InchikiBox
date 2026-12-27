// A hidden top-level popup in each of four processes, all of the same
// class. Their HWNDs are private to the comparison desktop. Emit only
// role letters for relative order. No external window receives a message.
#include "../editor/windows.h"
API const W *GetCommandLineW(void);
API H GetStdHandle(U);
API H CreateEventW(H, int, int, const W *);
API int SetEvent(H);
API U WaitForMultipleObjects(U, const H *, int, U);
API U WaitForSingleObject(H, U);
API H CreateFileMappingW(H, H, U, U, U, const W *);
API H MapViewOfFile(H, U, U, U, Word);
API int UnmapViewOfFile(const void *);
API H GetDesktopWindow(void);
API H FindWindowW(const W *, const W *);
API H FindWindowExW(H, H, const W *, const W *);
API int SetWindowPos(H, H, int, int, int, int, U);
#define CHECK(expr, code)                                                                          \
    do {                                                                                           \
        if (!(expr))                                                                               \
            ExitProcess(code);                                                                     \
    } while (0)
static const W type[] = L"InchikiBox重なり順照合v1";
static const W first[] = L"照合順 甲";
static const W second[] = L"照合順 乙";
static char trace[48];
static U count;
static H *ids;

static Word receive(H h, U m, Word w, Word l) {
    return DefWindowProcW(h, m, w, l);
}
static void record(H h) {
    char role = h ? '?' : '-';
    for (U i = 0; i < 4; i++)
        if (h == ids[i])
            role = 'A' + i;
    CHECK(count < sizeof trace, 71);
    trace[count++] = role;
}
static void observe(void) {
    record(FindWindowW(type, 0));
    record(FindWindowW(L"inchikibox重なり順照合v1", first));
    record(FindWindowW(type, second));
    for (U pass = 0; pass < 2; pass++) {
        H parent = pass ? GetDesktopWindow() : 0;
        CHECK(!pass || parent, 72);
        H p = 0;
        for (U i = 0; i < 5; i++) {
            p = FindWindowExW(parent, p, type, 0);
            record(p);
        }
        record(FindWindowExW(parent, ids[1], type, first));
        record(FindWindowExW(parent, ids[3], type, second));
        record(FindWindowExW(parent, ids[2], type, 0));
        record(FindWindowExW(parent, 0, type, L"照合順 なし"));
    }
}
void start(void) {
    const W *args = GetCommandLineW();
    U n = 0;
    while (args[n])
        n++;
    CHECK(n >= 2 && args[n - 2] == ' ' && args[n - 1] >= '1' && args[n - 1] <= '4', 51);
    U slot = args[n - 1] - '1';
    H mapping = CreateFileMappingW((H)-1, 0, 4, 0, 4096, L"InchikiBox重なり順共有v1");
    CHECK(mapping, 52);
    ids = MapViewOfFile(mapping, 2, 0, 0, 0);
    CHECK(ids, 53);
    H events[8];
    W name[] = L"InchikiBox重なり順待機v1-0";
    for (U i = 0; i < 8; i++) {
        name[sizeof name / sizeof(W) - 2] = '0' + i;
        events[i] = CreateEventW(0, 1, 0, name);
        CHECK(events[i], 54);
    }
    Class c = {0};
    c.name = type;
    c.instance = GetModuleHandleW(0);
    c.proc = receive;
    CHECK(c.instance && RegisterClassW(&c), 55);
    H h = CreateWindowExW(0, type, slot == 1 || slot == 2 ? first : second, 0x80000000, 24, 24, 120,
                          80, 0, 0, c.instance, 0);
    CHECK(h, 56);
    ids[slot] = h;
    CHECK(SetEvent(events[slot]) && !WaitForMultipleObjects(4, events, 1, 5000), 57);
    // Bring C, A, D and then B to the front, independent of startup order.
    static const U ranks[] = {1, 3, 0, 2};
    U step = ranks[slot];
    if (step)
        CHECK(!WaitForSingleObject(events[3 + step], 5000), 58);
    CHECK(SetWindowPos(h, 0, 0, 0, 0, 0, 0x13), 59);
    if (step == 3) {
        observe();
        CHECK(SetWindowPos(h, (H)1, 0, 0, 0, 0, 0x13), 60);
        observe();
        U sent;
        CHECK(WriteFile(GetStdHandle(-11), trace, count, &sent, 0) && sent == count, 61);
    }
    CHECK(SetEvent(events[4 + step]) && !WaitForSingleObject(events[7], 5000), 62);
    CHECK(DestroyWindow(h), 63);
    for (U i = 0; i < 8; i++)
        CHECK(CloseHandle(events[i]), 64);
    CHECK(UnmapViewOfFile(ids) && CloseHandle(mapping), 65);
    ExitProcess(0);
}
