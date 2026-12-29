// A real handle retains the identity of the caller of DuplicateHandle,
// even after a thread switch, CloseHandle on a peer, or thread exit.
#include "../msipkg/output.h"
API Q GetCurrentThread(void);
API D GetCurrentThreadId(void);
API Q GetCurrentProcess(void);
API D GetCurrentProcessId(void);
API D GetProcessIdOfThread(Q);
API D GetThreadId(Q);
API D GetLastError(void);
API int DuplicateHandle(Q, Q, Q, Q *, D, int, D);
API int GetHandleInformation(Q, D *);
API D WaitForSingleObject(Q, D);
API Q CreateThread(void *, Q, D (*)(void *), void *, D, D *);
API int GetExitCodeThread(Q, D *);
static Q original, child;
static D main_id;
static int duplicate(Q from, Q *to, D mask, D flags) {
    Q proc = GetCurrentProcess();
    return DuplicateHandle(proc, from, proc, to, mask, 0, flags);
}
static D work(void *p) {
    (void)p;
    CHECK(GetThreadId(original) == main_id && main_id != GetCurrentThreadId(), 10);
    CHECK(WaitForSingleObject(original, 0) == 258, 11);
    CHECK(duplicate(GetCurrentThread(), &child, 0, 2), 12);
    CHECK(GetThreadId(child) == GetCurrentThreadId(), 13);
    return 57;
}
void start(void) {
    main_id = GetCurrentThreadId();
    Q first = 0, restricted = 0;
    D tid, flags = 0xffffffff, code;
    CHECK(duplicate(GetCurrentThread(), &first, 0, 2), 1);
    CHECK(first && first != GetCurrentThread() && GetThreadId(first) == main_id, 2);
    CHECK(GetProcessIdOfThread(first) == GetCurrentProcessId(), 3);
    CHECK(GetHandleInformation(first, &flags) && !flags, 4);
    CHECK(duplicate(first, &original, 0, 2) && first != original && CloseHandle(first), 5);
    CHECK(duplicate(original, &restricted, 0x100000, 0), 6);
    CHECK(!GetThreadId(restricted) && GetLastError() == 5, 7);
    CHECK(WaitForSingleObject(restricted, 0) == 258 && CloseHandle(restricted), 8);
    Q thread = CreateThread(0, 0, work, 0, 0, &tid);
    CHECK(thread && WaitForSingleObject(thread, 5000) == 0 && CloseHandle(thread), 14);
    CHECK(child && GetThreadId(child) == tid && GetExitCodeThread(child, &code) && code == 57, 15);
    CHECK(!WaitForSingleObject(child, 0) && CloseHandle(child) && CloseHandle(original), 16);
    append("owner=1 alias=1 wait=1 restricted=1 exited=57");
    finish(0);
}
