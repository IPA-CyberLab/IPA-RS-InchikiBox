// Names belong to a Windows thread. The setter copies UTF-16 and readers
// own independent buffers even after changing the name or closing aliases.
typedef unsigned short W;
typedef unsigned long D;
typedef unsigned long long Q;
_Static_assert(sizeof(Q) == 8 && sizeof(W) == 2 && sizeof(D) == 4, "Win64 ABI");
#define API __declspec(dllimport)
API __declspec(noreturn) void ExitProcess(D);
#define CHECK(c, e)                                                                                \
    do {                                                                                           \
        if (!(c))                                                                                  \
            ExitProcess(e);                                                                        \
    } while (0)
API int CloseHandle(Q);
API int WriteFile(Q, const void *, D, D *, void *);
#include "../msipkg/report.h"
API Q GetCurrentThread(void);
API Q GetCurrentProcess(void);
API D SetThreadDescription(Q, const W *);
API D GetThreadDescription(Q, W **);
API int DuplicateHandle(Q, Q, Q, Q *, D, int, D);
API void SetLastError(D);
API D GetLastError(void);
API Q LocalFree(void *);
API Q CreateThread(void *, Q, D (*)(void *), void *, D, D *);
API D ResumeThread(Q);
API D WaitForSingleObject(Q, D);
API int GetExitCodeThread(Q, D *);
static const W main_name[] = L"編集・東京\U0001F4D6";
static const W pending[] = L"保存予定";
static const W saved[] = L"保存済み";
static Q origin;
static D calls, changed, first_error;
static void field(D n) {
    if (pos)
        append(",");
    number(n);
}
static void report(D hr) {
    D error = GetLastError();
    CHECK(calls < 32, 10);
    if (error != 0x345678u) {
        if (!changed)
            first_error = error;
        changed |= 1u << calls;
    }
    calls++;
    field(hr);
}
static int equal(const W *a, const W *b) {
    if (!a || !b)
        return 0;
    for (D i = 0;; i++) {
        if (a[i] != b[i])
            return 0;
        if (!a[i])
            return 1;
    }
}
static D set(Q t, const W *name) {
    SetLastError(0x345678u);
    D hr = SetThreadDescription(t, name);
    report(hr);
    return hr;
}
static W *get(Q t, const W *want) {
    W *p = (W *)1;
    SetLastError(0x345678u);
    D hr = GetThreadDescription(t, &p);
    report(hr);
    if ((int)hr < 0) {
        field(!p ? 0 : p == (W *)1 ? 1 : 2);
        return 0;
    }
    CHECK(p != (W *)1, 11);
    field(!p ? 0 : equal(p, want) ? 1 : 2);
    return p;
}
static void dispose(W *p) {
    if (p)
        CHECK(!LocalFree(p), 12);
}
static Q alias(Q thread, D rights) {
    Q self = GetCurrentProcess(), h = 0;
    CHECK(DuplicateHandle(self, thread, self, &h, rights, 0, 0) && h, 13);
    return h;
}
static D worker(void *arg) {
    (void)arg;
    Q self = GetCurrentThread();
    W *mine = get(self, pending), *theirs = get(origin, main_name);
    CHECK(equal(mine, pending) && equal(theirs, main_name), 14);
    dispose(mine);
    dispose(theirs);
    CHECK((int)set(self, saved) >= 0, 15);
    return 79;
}
void start(void) {
    Q self = GetCurrentThread();
    dispose(get(self, L""));
    W buf[32];
    for (D j = 0; j < sizeof(main_name) / 2; j++)
        buf[j] = main_name[j];
    CHECK((int)set(self, buf) >= 0, 16);
    buf[0] = '!';
    W *first = get(self, main_name), *second = get(self, main_name);
    CHECK(first != second && equal(first, main_name) && equal(second, main_name), 17);
    first[0] = '?';
    CHECK(equal(second, main_name), 18);
    dispose(first);
    origin = alias(self, 0x800);
    Q writer = alias(self, 0x400);
    set(origin, L"ignored");
    dispose(get(writer, L""));
    dispose(get(0, L""));
    set(0, L"ignored");
    dispose(get(GetCurrentProcess(), L""));
    set(GetCurrentProcess(), L"ignored");
    CHECK((int)set(writer, main_name) >= 0, 19);
    CHECK(CloseHandle(writer), 20);
    Q t = CreateThread(0, 0, worker, 0, 4, 0);
    CHECK(t, 21);
    Q reader = alias(t, 0x40), setter = alias(t, 0x20);
    CHECK((int)set(setter, pending) >= 0, 22);
    W *before = get(reader, pending);
    CHECK(equal(before, pending), 23);
    CHECK(ResumeThread(t) == 1 && !WaitForSingleObject(t, 5000), 24);
    D code = 0;
    CHECK(GetExitCodeThread(t, &code) && code == 79 && CloseHandle(t), 25);
    CHECK(equal(before, pending), 26);
    dispose(before);
    dispose(get(reader, saved));
    set(setter, L"完了");
    dispose(get(reader, L"完了"));
    CHECK(CloseHandle(reader) && CloseHandle(setter), 27);
    CHECK((int)set(self, L"") >= 0, 28);
    dispose(get(origin, L""));
    CHECK(equal(second, main_name) && CloseHandle(origin), 29);
    dispose(second);
    field(calls);
    field(changed);
    field(first_error);
    finish(0);
}
