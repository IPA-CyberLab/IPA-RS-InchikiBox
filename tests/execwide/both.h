// The Windows launcher may only open its own staged image, whose inbound
// and outbound firewall filters stay active through the child's exit.
#include "api.h"
#if WIDE
static W file[512];
#else
static char bytes[1024];
static W original[512], decoded[512];
API int MultiByteToWideChar(U, U, const char *, int, W *, int);
#endif
static const W rendezvous[] = L"Inchiki-Execute-C08327";
static void child(H ready) {
    int argc = 0;
    W **argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    CHECK(argv && argc == 5, 10);
    CHECK(equal(argv[1], L"--verify") && equal(argv[2], WIDE ? L"山と 川" : L"River bank"), 11);
    CHECK(equal(argv[3], L"") && equal(argv[4], L"third"), 12);
    CHECK(!LocalFree(argv), 13);
    CHECK(SetEvent(ready) && CloseHandle(ready), 14);
    ExitProcess(61);
}
void start(void) {
    SetLastError(0);
    H ready = CreateEventW(0, 1, 0, rendezvous);
    U last = GetLastError();
    CHECK(ready, 1);
    if (last == 183)
        child(ready);
    int count = 0;
    W **argv = CommandLineToArgvW(GetCommandLineW(), &count);
    CHECK(argv && count == 1 && !LocalFree(argv), 2);
    ExecuteInfo s = {.size = sizeof s, .mask = 0x8540, .show = 0};
    U n;
    int result;
#if WIDE
    n = GetModuleFileNameW(0, file, COUNT(file));
    CHECK(n && n < COUNT(file), 3);
    s.verb = L"open";
    s.file = file;
    s.parameters = L"--verify \"山と 川\" \"\" third";
    SetLastError(MARK);
    result = ShellExecuteExW(&s);
#else
    n = GetModuleFileNameA(0, bytes, COUNT(bytes));
    CHECK(n && n < COUNT(bytes), 3);
    U len = GetModuleFileNameW(0, original, COUNT(original));
    CHECK(len && len < COUNT(original) &&
              MultiByteToWideChar(0, 0, bytes, -1, decoded, COUNT(decoded)) == (int)len + 1,
          15);
    for (U i = 0; i <= len; ++i)
        CHECK(original[i] == decoded[i], 16);
    s.file = bytes;
    s.parameters = "--verify \"River bank\" \"\" third";
    SetLastError(MARK);
    result = ShellExecuteExA(&s);
#endif
    U reason = GetLastError();
    note(!!result);
    note(reason);
    note((Word)s.instance > 32);
    note(s.process != 0);
    CHECK(result && s.process, 4);
    U pid = GetProcessId(s.process);
    note(pid != 0 && pid != GetCurrentProcessId());
    CHECK(!WaitForSingleObject(s.process, 4000), 5);
    note(WaitForSingleObject(ready, 0));
    U exit_code;
    CHECK(GetExitCodeProcess(s.process, &exit_code), 6);
    note(exit_code);
    note(!!CloseHandle(s.process));
    note(!!CloseHandle(ready));
    done();
}
