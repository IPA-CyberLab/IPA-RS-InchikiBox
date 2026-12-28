// Only the private session delivers guest control events. The auxiliary
// Windows run registers and removes handlers without generating a signal.
#include "../msipkg/output.h"
API D GetLastError(void);
API D GetCurrentThreadId(void);
typedef int (*Callback)(D);
API int SetConsoleCtrlHandler(Callback, int);
API int GenerateConsoleCtrlEvent(D, D);
API Q CreateEventW(void *, int, int, const W *);
API D WaitForSingleObject(Q, D);
API int SetEvent(Q);
API Q AddVectoredExceptionHandler(D, int (*)(void *));
API void RaiseFailFastException(const void *, const void *, D);
typedef struct {
    D code, flags;
    Q parent, ip;
    D count, pad;
    Q args[15];
} Record;
_Static_assert(sizeof(Record) == 152, "EXCEPTION_RECORD");
static volatile D trace, owner, called;
static Q ready;
static int caught(void *args) {
    (void)args;
    ExitProcess(97);
}
static int accept(D event) {
    CHECK(GetCurrentThreadId() != owner && event < 2, 30);
    trace = trace * 10 + event + 1;
    CHECK(SetEvent(ready), 31);
    return 1;
}
static int pass(D event) {
    CHECK(GetCurrentThreadId() != owner && event == 1, 32);
    trace = trace * 10 + 3;
    CHECK(SetConsoleCtrlHandler(pass, 0), 33);
    return 0;
}
static int first(D event) {
    CHECK(event == 0 && GetCurrentThreadId() != owner, 34);
    called++;
    CHECK(SetEvent(ready), 35);
    return 1;
}
static void verify(void) {
    ready = CreateEventW(0, 0, 0, 0);
    owner = GetCurrentThreadId();
    CHECK(ready && owner, 41);
    CHECK(SetConsoleCtrlHandler(accept, 1) && SetConsoleCtrlHandler(pass, 1), 42);
    CHECK(SetConsoleCtrlHandler(0, 1) && GenerateConsoleCtrlEvent(0, 0), 43);
    CHECK(WaitForSingleObject(ready, 0) == 258 && !trace, 44);
    CHECK(GenerateConsoleCtrlEvent(1, 0) && !WaitForSingleObject(ready, 4000), 45);
    CHECK(trace == 32 && SetConsoleCtrlHandler(0, 0), 46);
    CHECK(SetConsoleCtrlHandler(first, 1) && GenerateConsoleCtrlEvent(0, 0), 47);
    CHECK(!WaitForSingleObject(ready, 4000) && called == 1 && trace == 32, 48);
    CHECK(SetConsoleCtrlHandler(first, 0), 49);
    CHECK(GenerateConsoleCtrlEvent(0, 0) && !WaitForSingleObject(ready, 4000) && trace == 321, 50);
    CHECK(!GenerateConsoleCtrlEvent(2, 0) && GetLastError() == 87, 51);
    CHECK(!GenerateConsoleCtrlEvent(1, 7) && GetLastError() == 50, 52);
    CHECK(!SetConsoleCtrlHandler(pass, 0) && GetLastError() == 87, 53);
    CHECK(SetConsoleCtrlHandler(accept, 0) && CloseHandle(ready), 54);
}
void start(void) {
    const W *cmd = GetCommandLineW();
    D i = 0;
    while (cmd[i])
        ++i;
    if (i >= 13 && same(cmd + i - 13, L" private-fast")) {
        CHECK(AddVectoredExceptionHandler(1, caught), 71);
        RaiseFailFastException(0, 0, 1);
        ExitProcess(72);
    }
    if (i >= 13 && same(cmd + i - 13, L" private-code")) {
        static const Record record = {.code = 0xe0123456, .flags = 1};
        CHECK(AddVectoredExceptionHandler(1, caught), 73);
        RaiseFailFastException(&record, 0, 0);
        ExitProcess(74);
    }
    if (i >= 13 && same(cmd + i - 13, L" private-ctrl")) {
        CHECK(GenerateConsoleCtrlEvent(1, 0), 75);
        ExitProcess(76);
    }
    D added = SetConsoleCtrlHandler(accept, 1);
    D removed = added ? SetConsoleCtrlHandler(accept, 0) : 0;
    append("add=");
    number(!!added);
    append(" remove=");
    number(!!removed);
    if (private_profile())
        verify();
    finish(0);
}
