// The child is a separate, preapproved interpreted PE. Test both
// access masks on it and the full 32-bit result after it terminates itself.
#include "../msipkg/output.h"
typedef struct {
    D size;
    B reserved[100];
} Startup;
typedef struct {
    Q process, thread;
    D pid, tid;
} Child;
API int CreateProcessW(const W *, W *, void *, void *, int, D, void *, const W *, Startup *,
                       Child *);
API D ResumeThread(Q);
API Q OpenProcess(D, int, D);
API D GetProcessId(Q);
API D GetLastError(void);
API D GetPriorityClass(Q);
API int GetExitCodeProcess(Q, D *);
API D WaitForSingleObject(Q, D);
API int GetProcessTimes(Q, Q *, Q *, Q *, Q *);
API int TerminateProcess(Q, D);
static Startup start_info = {sizeof(Startup)};
static W command[] = L"child.exe private";
void start(void) {
    if (private_profile()) {
        CHECK(!OpenProcess(0x1000, 0, 4) && GetLastError() == 5, 10);
        TerminateProcess(~(Q)0, 0x7ff0003b);
        ExitProcess(11);
    }
    Child child;
    CHECK(!OpenProcess(0x1000, 0, 8), 12);
    CHECK(CreateProcessW(L"child.exe", command, 0, 0, 0, 4, 0, 0, &start_info, &child), 13);
    CHECK(child.pid == 8 && child.process && child.thread, 14);
    Q by_id = OpenProcess(0x101000, 0, child.pid);
    CHECK(by_id && GetProcessId(by_id) == child.pid && GetPriorityClass(by_id) == 0x20, 15);
    CHECK(!OpenProcess(1, 0, child.pid) && GetLastError() == 5, 16);
    CHECK(!TerminateProcess(child.process, 111) && GetLastError() == 5, 17);
    D status = 0;
    CHECK(GetExitCodeProcess(by_id, &status) && status == 259 &&
              WaitForSingleObject(by_id, 0) == 258,
          18);
    Q creation = 0, end = 0, k = 0, u = 0;
    CHECK(GetProcessTimes(by_id, &creation, &end, &k, &u) && creation && !end, 19);
    CHECK(ResumeThread(child.thread) == 1 && WaitForSingleObject(by_id, 5000) == 0, 20);
    CHECK(GetExitCodeProcess(by_id, &status) && status == 0x7ff0003b, 21);
    Q born = 0;
    CHECK(GetProcessTimes(child.process, &born, &end, &k, &u) && creation == born &&
              end >= creation,
          22);
    CHECK(!OpenProcess(0x1000, 0, child.pid) && GetLastError() == 87, 23);
    CHECK(CloseHandle(child.process) && CloseHandle(child.thread) && CloseHandle(by_id), 24);
    append("terminated=");
    number(status);
    finish(0);
}
