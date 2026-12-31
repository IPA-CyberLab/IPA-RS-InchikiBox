// Both workers belong to one virtual desktop. The child can query itself,
// never its parent. The parent has query rights only for the live child.
#include "../wtsself/imports.h"
typedef struct {
    D size;
    unsigned char reserved[100];
} Startup;
typedef struct {
    Q process, thread;
    D pid, tid;
} Child;
API int CreateProcessW(const W *, W *, void *, void *, int, D, void *, const W *, Startup *,
                       Child *);
API D ResumeThread(Q);
API D WaitForSingleObject(Q, D);
API int GetExitCodeProcess(Q, D *);
API int CloseHandle(Q);
static Startup info = {.size = sizeof(Startup)};
static W command[] = L"child.exe";
void start(void) {
    D pid = GetCurrentProcessId(), id, result = 93;
    CHECK(ProcessIdToSessionId(pid, &id) && id == 1, 10);
    if (pid == 8) {
        CHECK(!ProcessIdToSessionId(4, &result) && GetLastError() == 5 && result == 93, 11);
        ExitProcess(73);
    }
    CHECK(pid == 4, 12);
    CHECK(!ProcessIdToSessionId(8, &result) && GetLastError() == 5 && result == 93, 13);
    Child child;
    CHECK(CreateProcessW(L"child.exe", command, 0, 0, 0, 4, 0, 0, &info, &child), 14);
    CHECK(child.pid == 8 && ProcessIdToSessionId(child.pid, &result) && result == id, 15);
    CHECK(ResumeThread(child.thread) == 1 && !WaitForSingleObject(child.process, 5000), 16);
    D code;
    CHECK(GetExitCodeProcess(child.process, &code) && code == 73, 17);
    CHECK(!ProcessIdToSessionId(child.pid, &result) && GetLastError() == 87 && result == id, 18);
    CHECK(CloseHandle(child.thread) && CloseHandle(child.process), 19);
    append("child,live,");
    number(code);
    append(",retired");
    finish(0);
}
