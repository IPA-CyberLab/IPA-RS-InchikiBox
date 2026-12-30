// Run only in the private service fixture. No host path or account is used.
#include "../services/winsvc.h"
#include "../services/notice.h"
API H CreateServiceW(H, const W *, const W *, D, D, D, D, const W *, const W *, D *, const W *,
                     const W *, const W *);
API int DeleteService(H);
API D NotifyServiceStatusChangeW(H, D, Request *);
API D NotifyServiceStatusChangeA(H, D, Request *);
API H LocalFree(H);
API unsigned long long LocalSize(H);
API D SleepEx(D, int);
static Request catalog, pending, cancelled;
static D issuer;
static volatile D deliveries;
static Request *volatile received;
static void on_change(void *p) {
    CHECK(GetCurrentThreadId() == issuer && (p == &catalog || p == &pending), 33);
    CHECK(!received, 34);
    received = p;
    deliveries++;
}
static void init(Request *r) {
    r->version = 2;
    r->cookie = &issuer;
    r->fn = on_change;
    r->change = r->result = 12345;
    r->list = 0;
    r->status.pid = 0x5a5a5a5a;
}
static void wait_for(Request *r, D bit) {
    CHECK(!received && !SleepEx(0, 0) && !received, 35);
    CHECK(SleepEx(3000, 1) == 192 && received == r && r->change == bit, 36);
    CHECK(r->fn == on_change && r->version == 2 && r->cookie == &issuer, 37);
    CHECK(r->status.pid == 0x5a5a5a5a, 38);
    received = 0;
}
static void names(D bit, int wide) {
    wait_for(&catalog, bit);
    CHECK(!catalog.result && catalog.list, 39);
    int added = bit == 128;
    if (wide) {
        W *p = catalog.list;
        CHECK(LocalSize(p) == (unsigned)(8 + 2 * added), 40);
        if (added)
            CHECK(*p++ == '/', 41);
        CHECK(p[0] == 0x6771 && p[1] == 0x4eac && !p[2] && !p[3], 42);
    } else {
        unsigned char *p = catalog.list;
        CHECK(LocalSize(p) == (unsigned)(6 + added), 43);
        if (added)
            CHECK(*p++ == '/', 44);
        CHECK(p[0] == 0x93 && p[1] == 0x8c && p[2] == 0x8b && p[3] == 0x9e && !p[4] && !p[5], 45);
    }
    CHECK(!LocalFree(catalog.list), 46);
    catalog.list = 0;
    mark(added ? 'C' : 'D');
}
static void arm(H manager, D mask, int wide) {
    init(&catalog);
    D err = wide ? NotifyServiceStatusChangeW(manager, mask, &catalog)
                 : NotifyServiceStatusChangeA(manager, mask, &catalog);
    CHECK(!err && !SleepEx(0, 1), 47);
}
static H add(H manager, const W *file) {
    return CreateServiceW(manager, L"東京", L"試験の表示名", 0x10004, 16, 3, 1, file, 0, 0, 0, 0,
                          0);
}
static void exercise(H manager, int wide) {
    arm(manager, 128 | 256, wide);
    CHECK(!add(manager, L"C:\\Inchiki\\other.exe") && !SleepEx(0, 1), 1);
    H h = add(manager, L"C:\\Inchiki\\job.exe");
    CHECK(h, 2);
    names(128, wide);
    H extra = OpenServiceW(manager, L"東京", 4);
    CHECK(extra, 3);
    arm(manager, 256, wide);
    init(&pending);
    CHECK(NotifyServiceStatusChangeA(h, 128, &pending) == 87, 4);
    CHECK(!NotifyServiceStatusChangeW(h, 512, &pending), 5);
    CHECK(!DeleteService(extra) && GetLastError() == 5 && !SleepEx(0, 1), 6);
    CHECK(DeleteService(h), 7);
    wait_for(&pending, 512);
    CHECK(pending.result == 1072 && !pending.list, 8);
    mark('P');
    CHECK(NotifyServiceStatusChangeW(h, 1, &pending) == 1072, 9);
    CHECK(!SleepEx(0, 1) && CloseServiceHandle(h) && !SleepEx(0, 1), 10);
    CHECK(CloseServiceHandle(extra), 11);
    names(256, wide);
    CHECK(!OpenServiceW(manager, L"東京", 4) && GetLastError() == 1060, 12);
    CHECK(!SleepEx(0, 1), 13);
}
void start(void) {
    issuer = GetCurrentThreadId();
    H manager = OpenSCManagerW(0, 0, 7), limited = OpenSCManagerW(0, 0, 1),
      old = OpenSCManagerW(0, 0, 4);
    CHECK(manager && limited && old, 14);
    init(&cancelled);
    CHECK(NotifyServiceStatusChangeW(limited, 128, &cancelled) == 5, 15);
    CHECK(NotifyServiceStatusChangeA(manager, 128 | 1, &cancelled) == 87, 16);
    CHECK(!NotifyServiceStatusChangeW(old, 128, &cancelled) && CloseServiceHandle(old), 17);
    exercise(manager, 1);
    exercise(manager, 0);
    CHECK(cancelled.result == 12345 && !cancelled.list && deliveries == 6, 18);
    CHECK(CloseServiceHandle(manager) && CloseServiceHandle(limited), 19);
    ExitProcess(0);
}
