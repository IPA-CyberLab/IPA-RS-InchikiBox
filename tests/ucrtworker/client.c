// A signalled duplicate pins the thread object while the CRT-owned
// original is closed. The event excludes a race with DuplicateHandle.
#include "../ucrtdll/api.h"
typedef D (*Worker)(H);
typedef void (*Task)(H);
API H _beginthreadex(H, D, Worker, H, D, D *);
API H _beginthread(Task, D, H);
API __declspec(noreturn) void _endthreadex(D);
API __declspec(noreturn) void _endthread(void);
API int *_errno(void);
API D *__doserrno(void);
API D GetCurrentThreadId(void);
API H GetCurrentProcess(void);
API D GetThreadId(H);
API int GetExitCodeThread(H, D *);
API int DuplicateHandle(H, H, H, H *, D, int, D);
API D ResumeThread(H);
API H CreateEventW(H, int, int, const W *);
API int SetEvent(H);
API D WaitForSingleObject(H, D);
API int CloseHandle(H);
API const W *GetCommandLineW(void);
API int GetHandleInformation(H, D *);
API D GetLastError(void);
static int *parent_error;
static H gate;
static D first_id, owner;
static volatile D ran, depart;
static void observe(H arg) {
    CHECK(arg == &first_id && GetCurrentThreadId() != owner, 11);
    CHECK(WaitForSingleObject(gate, 5000) == 0, 12);
    CHECK(GetCurrentThreadId() == first_id && _errno() != parent_error, 13);
    ran++;
    *_errno() = 123;
    *__doserrno() = 345;
    CHECK(*parent_error == 71 && *_errno() == 123 && *__doserrno() == 345, 14);
}
static D worker(H arg) {
    observe(arg);
    if (depart)
        _endthreadex(0xbae0f00d);
    return 0x11665577;
}
static void task(H arg) {
    observe(arg);
    if (depart)
        _endthread();
}
static void pass(int extended, int explicit_end, int strict) {
    H p = GetCurrentProcess(), copy = 0;
    depart = explicit_end;
    ran = 0;
    first_id = 0;
    gate = CreateEventW(0, 1, 0, 0);
    CHECK(gate, 20);
    H h = extended ? _beginthreadex(0, 0, worker, &first_id, 4, &first_id)
                   : _beginthread(task, 0, &first_id);
    CHECK(h && h != (H)~0ull, 21);
    D tid = GetThreadId(h), stage = 0;
    CHECK(tid && tid != owner, 22);
    if (extended)
        CHECK(first_id == tid, 23);
    else
        first_id = tid;
    CHECK(DuplicateHandle(p, h, p, &copy, 0, 0, 2) && copy && copy != h, 24);
    note(GetThreadId(copy) == tid);
    note(WaitForSingleObject(copy, 0));
    CHECK(GetExitCodeThread(copy, &stage), 25);
    note(stage);
    note(ran);
    if (extended)
        note(ResumeThread(h));
    CHECK(SetEvent(gate), 26);
    note(WaitForSingleObject(copy, 5000));
    note(ran);
    CHECK(GetExitCodeThread(copy, &stage), 27);
    note(stage);
    note(*parent_error);
    note(*__doserrno());
    if (extended) {
        CHECK(GetExitCodeThread(h, &stage), 28);
        note(stage);
        CHECK(CloseHandle(h), 29);
    } else if (strict) {
        D flags;
        CHECK(!GetHandleInformation(h, &flags) && GetLastError() == 6, 30);
    }
    CHECK(CloseHandle(copy) && CloseHandle(gate), 31);
}
void start(void) {
    owner = GetCurrentThreadId();
    parent_error = _errno();
    *parent_error = 71;
    *__doserrno() = 902;
    const W *p = GetCommandLineW();
    while (*p)
        ++p;
    int strict = p[-1] == '!';
    pass(1, 0, strict);
    pass(1, 1, strict);
    pass(0, 0, strict);
    pass(0, 1, strict);
    finish();
}
