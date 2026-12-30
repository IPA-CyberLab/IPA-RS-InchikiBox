// A plain console launcher. The installed program returns a value obtained
// from its imported DLL. Report the real status even when startup fails.
#include "../linklaunch/api.h"
API U GetLastError(void);
static void report(U value, int error) {
    char buffer[16];
    U pos = sizeof buffer, count;
    do {
        buffer[--pos] = '0' + value % 10;
        value /= 10;
    } while (value);
    if (error)
        buffer[--pos] = '!';
    U size = sizeof buffer - pos;
    CHECK(WriteFile(GetStdHandle(-11), buffer + pos, size, &count, 0) && count == size, 13);
}
void start(void) {
    Request r = {
        .size = sizeof r, .mask = 0x540, .file = HOME L"Programs\\Launch utility.lnk", .show = 1};
    if (!ShellExecuteExW(&r)) {
        report(GetLastError(), 1);
        ExitProcess(1);
    }
    CHECK((Q)r.instance > 32 && r.process, 10);
    U code;
    CHECK(!WaitForSingleObject(r.process, 5000) && GetExitCodeProcess(r.process, &code), 11);
    CHECK(CloseHandle(r.process), 12);
    report(code, 0);
    ExitProcess(code);
}
