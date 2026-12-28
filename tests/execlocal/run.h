// Isolated compatibility tests only. Never attempt these verbs on the
// comparison workstation. Every denial must leave the child slot unused.
#include "../execwide/api.h"
static const W rendezvous[] = L"Inchiki-Plain-7224", key[] = L"InchikiTest", value[] = L"子と 親";
static const W path[] = L"C:\\Inchiki\\作業";
static const W name[] = L"Execute Pair.exe";
static U handles(void) {
    U count;
    CHECK(GetProcessHandleCount(GetCurrentProcess(), &count), 30);
    return count;
}
static void denied(ExecuteInfo *s) {
    s->instance = s->process = (H)77;
    SetLastError(MARK);
    int ok = ShellExecuteExW(s);
    U err = GetLastError();
    note(!!ok);
    note(err);
    note((Word)s->instance);
    note(!s->process);
}
static W buffer[256];
static void confirm(H ready) {
    int count;
    W **argv = CommandLineToArgvW(GetCommandLineW(), &count);
    CHECK(argv && count == 3 && equal(argv[0], L"C:\\Inchiki\\Execute Pair.exe"), 20);
    CHECK(equal(argv[1], L"data file") && equal(argv[2], value) && !LocalFree(argv), 21);
    CHECK(GetEnvironmentVariableW(key, buffer, COUNT(buffer)) && equal(buffer, value), 22);
    CHECK(GetCurrentDirectoryW(COUNT(buffer), buffer) && equal(buffer, path), 23);
    CHECK(SetEvent(ready) && CloseHandle(ready), 24);
    ExitProcess(0);
}
void start(void) {
    SetLastError(0);
    H ready = CreateEventW(0, 1, 0, rendezvous);
    U last = GetLastError();
    CHECK(ready, 1);
    if (last == 183)
        confirm(ready);
    U base = handles();
    static ExecuteInfo s;
    s.size = 100;
    s.file = name;
    s.show = 1;
    denied(&s);
    s.size = sizeof s;
    s.mask = 4;
    denied(&s);
    s.mask = 0x440;
    s.owner = (H)1;
    denied(&s);
    s.owner = 0;
    s.show = 12;
    denied(&s);
    s.show = 1;
    s.verb = L"RuNaS";
    denied(&s);
    s.verb = L"print";
    denied(&s);
    s.verb = L"open";
    s.file = L"https://example.invalid/";
    denied(&s);
    s.file = L"no-such-program.exe";
    denied(&s);
    s.file = L"unsupported.txt";
    denied(&s);
    s.file = name;
    s.directory = L"missing";
    denied(&s);
    note(handles() == base);
    note(WaitForSingleObject(ready, 0));
    CHECK(CreateDirectoryW(path, 0) && SetEnvironmentVariableW(key, value), 2);
#if WIDE
    H h = ShellExecuteW(0, L"OpEn", L".\\Execute Pair.exe", L"\"data file\" \"子と 親\"", path, 1);
#else
    // CP932 bytes for the same Japanese text, with a relative directory.
    H h = ShellExecuteA(0, 0, "EXECUTE PAIR.EXE", "\"data file\" \"\x8e\x71\x82\xc6 \x90\x65\"",
                        "\x8d\xec\x8b\xc6", 1);
#endif
    CHECK((Word)h > 32, 3);
    CHECK(!WaitForSingleObject(ready, 4000), 4);
    note(handles() == base);
    note(GetCurrentDirectoryW(COUNT(buffer), buffer) && equal(buffer, L"C:\\Inchiki"));
    s.directory = 0;
    denied(&s);
    note(handles() == base);
    CHECK(CloseHandle(ready), 5);
    note(handles() + 1 == base);
    done();
}
