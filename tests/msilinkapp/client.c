// Install this same PE in a private test volume. The menu link saves a
// short UTF-16 file, the startup link reopens it in a fresh process.
#include "../linklaunch/api.h"
API int ReadFile(H, void *, U, U *, H);
#define FOLDER HOME L"GuestApp"
#define PROGRAM FOLDER L"\\表 ソ.exe"
#define MENU HOME L"Programs\\Launch utility.lnk"
#define LOGIN HOME L"StartUp\\Startup.lnk"
static void application(int reopen) {
    W cwd[260];
    CHECK(GetCurrentDirectoryW(260, cwd) && equal(cwd, FOLDER), 10);
    Startup si;
    GetStartupInfoW(&si);
    CHECK((si.flags & 1) && si.show == (reopen ? 7 : 1), 11);
    const W original[] = L"\ufeff作業予定\t表 ソ\r\n";
    W stored[sizeof original / 2 + 1];
    U n, length = sizeof original - 2;
    H file = CreateFileW(L"予定.txt", reopen ? 0x80000000 : 0x40000000, 0, 0, reopen ? 3 : 1, 0, 0);
    CHECK(file != (H) ~(Q)0, 12);
    if (reopen) {
        CHECK(ReadFile(file, stored, sizeof stored, &n, 0) && n == length, 13);
        stored[n / 2] = 0;
        CHECK(equal(stored, original), 14);
    } else {
        CHECK(WriteFile(file, original, length, &n, 0) && n == length, 15);
    }
    CHECK(CloseHandle(file), 16);
    ExitProcess(reopen ? 43 : 42);
}
void start(void) {
    int argc;
    W path[260];
    CHECK(GetModuleFileNameW(0, path, 260), 20);
    W **argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    CHECK(argv && (argc == 1 || argc == 2), 21);
    if (equal(path, PROGRAM)) {
        int read = argc == 2;
        CHECK(equal(argv[0], PROGRAM) && (!read || equal(argv[1], L"--instance")), 22);
        CHECK(!LocalFree(argv), 23);
        application(read);
    }
    CHECK(argc == 2, 24);
    int read = equal(argv[1], L"open");
    CHECK((read || equal(argv[1], L"save")) && !LocalFree(argv), 25);
    Request r = {.size = sizeof r, .mask = 0x540, .file = read ? LOGIN : MENU, .show = 1};
    CHECK(ShellExecuteExW(&r) && (Q)r.instance > 32 && r.process, 26);
    U code;
    CHECK(!WaitForSingleObject(r.process, 5000) && GetExitCodeProcess(r.process, &code), 27);
    CHECK(CloseHandle(r.process), 28);
    CHECK(code == (read ? 43 : 42), code ? code : 29);
    U n;
    CHECK(WriteFile(GetStdHandle(-11), read ? "OPEN" : "SAVE", 4, &n, 0) && n == 4, 30);
    ExitProcess(0);
}
