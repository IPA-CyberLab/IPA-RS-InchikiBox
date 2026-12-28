#include "../assocwide/docs.h"
// A separate executable consumes only the path passed on its command
// line. The saved text must come from the EDIT control, after replacement.
static W contents[64], result[64], dir[260];
void start(void) {
    int count;
    W **argv = CommandLineToArgvW(GetCommandLineW(), &count);
    CHECK(argv && count == 2 && equal(argv[0], REGISTERED) && equal(argv[1], FULL_PATH), 31);
    CHECK(GetCurrentDirectoryW(COUNT(dir), dir) && equal(dir, FOLDER), 32);
    U n = read_doc(argv[1], contents);
    CHECK(n == COUNT(BEFORE) - 1 && equal(contents, BEFORE), 33);
    const W *cls = L"InchikiOpenDocument";
    setup(cls, basic, 0, 0);
    H window = CreateWindowExW(0, cls, argv[1], 0x80000000u, 12, 12, 270, 112, 0, 0, owner(), 0);
    CHECK(window, 34);
    H edit = CreateWindowExW(0, L"EDIT", contents, 0x50000180u, 10, 22, 244, 30, window, (H)17,
                             owner(), 0);
    CHECK(edit, 35);
    ShowWindow(window, 5);
    SendMessageW(edit, 0xb1, n, n);
    SendMessageW(edit, 0xc2, 1, (Word)L"・確認済");
    U used = GetWindowTextW(edit, result, COUNT(result));
    CHECK(used > n && used < COUNT(result), 36);
    write_doc(argv[1], result, 2 * used);
    CHECK(DestroyWindow(window) && UnregisterClassW(cls, owner()), 37);
    CHECK(!LocalFree(argv), 38);
    ExitProcess(27);
}
