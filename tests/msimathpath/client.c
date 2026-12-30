// A later process finds a program by name in the installed machine Path.
// Keep the match across a private Path change and use its absolute name.
#include "../msirec/api.h"
API int WriteFile(Q, const void *, D, D *, void *);
API int CloseHandle(Q);
#include "../msipkg/report.h"
typedef struct {
    D size;
    B rest[100];
} Startup;
typedef struct {
    Q process, thread;
    D pid, tid;
} Child;
API D SearchPathW(const W *, const W *, const W *, D, W *, W **);
API int SetEnvironmentVariableW(const W *, const W *);
API int GetBinaryTypeW(const W *, D *);
API int CreateProcessW(const W *, W *, void *, void *, int, D, void *, const W *, Startup *,
                       Child *);
API D GetLastError(void);
API D WaitForSingleObject(Q, D);
API int GetExitCodeProcess(Q, D *);
static W program[260], scratch[260];
static Startup info = {.size = sizeof info};
static void miss(void) {
    CHECK(!SearchPathW(0, L"client.exe", 0, 260, scratch, 0), 14);
    D error = GetLastError();
    append("missing=");
    number(error);
}
void start(void) {
    if (private_profile()) {
        miss();
        finish(0);
    }
    W *leaf = 0;
    D length = SearchPathW(0, L"client", L".exe", 260, program, &leaf);
    CHECK(length && length < 260 && same(program, L"C:\\Inchiki\\GuestApp\\client.exe"), 10);
    CHECK(leaf == program + length - 10 && same(leaf, L"client.exe"), 11);
    D type;
    CHECK(GetBinaryTypeW(program, &type), 12);
    append("length=");
    number(length);
    append(" type=");
    number(type);
    append(" ");
    CHECK(SetEnvironmentVariableW(L"Path", 0), 13);
    miss();
    Child child;
    if (!CreateProcessW(program, 0, 0, 0, 0, 0, 0, 0, &info, &child)) {
        D error = GetLastError();
        append(" create-error=");
        number(error);
        finish(1);
    }
    CHECK(CloseHandle(child.thread), 15);
    CHECK(WaitForSingleObject(child.process, 5000) == 0, 16);
    D result;
    CHECK(GetExitCodeProcess(child.process, &result) && CloseHandle(child.process), 17);
    append(" exit=");
    number(result);
    finish(result);
}
