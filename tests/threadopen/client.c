// Only IDs returned for the two threads of this program are used.
#include "../threadnames/api.h"
API Q OpenThread(D, int, D);
API D GetCurrentThreadId(void);
API D GetCurrentProcessId(void);
API D GetThreadId(Q);
API D GetProcessIdOfThread(Q);
API int GetHandleInformation(Q, D *);
enum { Query = 0x800, Set = 0x400, Sync = 0x100000, Resume = 2 };
static D main_id;
static void field(D v) {
    if (pos)
        append(",");
    number(v);
}
static D worker(void *p) {
    (void)p;
    Q main = OpenThread(Query, 0, main_id);
    CHECK(main && GetThreadId(main) == main_id && CloseHandle(main), 10);
    Q h = OpenThread(Query, 0, GetCurrentThreadId());
    CHECK(h && h != GetCurrentThread() && GetThreadId(h) == GetCurrentThreadId(), 11);
    CHECK(GetProcessIdOfThread(h) == GetCurrentProcessId(), 12);
    W *text = 0;
    CHECK((int)GetThreadDescription(h, &text) >= 0 && text && text[0] == 0x4fdd &&
              text[1] == 0x5b58 && !text[2],
          13);
    CHECK(!LocalFree(text) && CloseHandle(h), 14);
    return 67;
}
static void check_open(D rights, D id) {
    SetLastError(0x6789);
    Q h = OpenThread(rights, 0, id);
    D err = GetLastError();
    field(!!h);
    field(err);
    if (h) {
        D flags = 99;
        CHECK(GetHandleInformation(h, &flags) && !flags, 15);
        SetLastError(0x6789);
        D seen = GetThreadId(h);
        err = GetLastError();
        field(seen == id);
        field(err);
        CHECK(CloseHandle(h), 16);
    } else {
        field(0);
        field(0);
    }
}
void start(void) {
    main_id = GetCurrentThreadId();
    check_open(0, main_id);
    check_open(0x40, main_id);
    check_open(Query, main_id);
    check_open(Sync, main_id);
    D id = 0;
    Q primary = CreateThread(0, 0, worker, 0, 4, &id);
    CHECK(primary && id && id != main_id, 17);
    Q query = OpenThread(Query, 0, id), setter = OpenThread(Set, 0, id);
    Q waits = OpenThread(Sync, 0, id);
    CHECK(query && setter && waits && query != setter && waits != primary, 18);
    CHECK(CloseHandle(primary), 19);
    CHECK((int)SetThreadDescription(setter, L"保存") >= 0 && CloseHandle(setter), 20);
    field(GetThreadId(query) == id);
    field(WaitForSingleObject(waits, 0));
    SetLastError(0x6789);
    D denied = WaitForSingleObject(query, 0);
    D err = GetLastError();
    field(denied);
    field(err);
    D code = 0;
    CHECK(GetExitCodeThread(query, &code), 21);
    field(code);
    Q resume = OpenThread(Resume, 0, id);
    CHECK(resume && ResumeThread(resume) == 1 && CloseHandle(resume), 22);
    CHECK(!WaitForSingleObject(waits, 5000), 23);
    CHECK(GetExitCodeThread(query, &code) && code == 67, 24);
    field(code);
    check_open(Query | Sync, id);
    CHECK(CloseHandle(waits) && CloseHandle(query), 25);
    finish(0);
}
