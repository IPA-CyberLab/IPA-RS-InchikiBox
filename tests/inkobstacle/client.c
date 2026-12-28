// A second guest on disposable test volumes. It never starts either image.
#include "../assocwide/docs.h"
#define INBOX L"Inbox.exe"
#define APP L"Note Pad.exe"
#define OWNER L"Software\\Classes\\" ASSOC_TYPE
#define FOREIGN L"別の所有者"
#define EXTRA L"メモ"
#define ELSEWHERE L"\"C:\\Inchiki\\Other.exe\" \"%1\""

static int missing_file(const W *path) {
    return GetFileAttributesW(path) == 0xffffffffu && GetLastError() == 2;
}
static int missing_key(const W *path) {
    H key;
    U result = RegOpenKeyExW(USER_KEY, path, 0, 1, &key);
    if (!result)
        CHECK(!RegCloseKey(key), 14);
    return result == 2;
}
static void verify_value(const W *path, const W *name, const W *expected, U size) {
    H key;
    CHECK(!RegOpenKeyExW(USER_KEY, path, 0, 1, &key), 15);
    W data[96];
    U bytes = sizeof data, type;
    CHECK(!RegQueryValueExW(key, name, 0, &type, data, &bytes), 16);
    CHECK(type == 1 && size == bytes && data[bytes / 2 - 1] == 0 && equal(data, expected), 17);
    CHECK(!RegCloseKey(key), 18);
}
static void change_extra(int remove) {
    H key;
    CHECK(!RegOpenKeyExW(USER_KEY, OWNER, 0, 3, &key), 19);
    if (remove)
        CHECK(!RegDeleteValueW(key, EXTRA), 20);
    else
        CHECK(!RegSetValueExW(key, EXTRA, 0, 1, FOREIGN, sizeof FOREIGN), 21);
    CHECK(!RegCloseKey(key), 22);
}
static void exercise(const W *arg) {
    if (equal(arg, L"--collision")) {
        H file = CreateFileW(APP, 0x40000000, 0, 0, 1, 128, 0);
        U bytes;
        CHECK(file != (H)-1, 23);
        CHECK(WriteFile(file, FOREIGN, sizeof FOREIGN, &bytes, 0) && bytes == sizeof FOREIGN &&
                  CloseHandle(file),
              24);
    } else if (equal(arg, L"--verify-collision")) {
        W text[64];
        CHECK(read_doc(APP, text) == COUNT(FOREIGN) && equal(text, FOREIGN), 25);
        CHECK(missing_file(INBOX) && missing_key(OWNER) && missing_key(ASSOC_KEY), 26);
    } else if (equal(arg, L"--claim")) {
        registration(ASSOC_KEY, FOREIGN, 1, sizeof FOREIGN);
    } else if (equal(arg, L"--verify-claim")) {
        verify_value(ASSOC_KEY, 0, FOREIGN, sizeof FOREIGN);
        CHECK(missing_key(OWNER) && missing_file(APP) && missing_file(INBOX), 27);
    } else if (equal(arg, L"--change")) {
        registration(OPEN_KEY, ELSEWHERE, 1, sizeof ELSEWHERE);
    } else if (equal(arg, L"--restore")) {
        verify_value(OPEN_KEY, 0, ELSEWHERE, sizeof ELSEWHERE);
        registration(OPEN_KEY, OPEN_COMMAND, 1, sizeof OPEN_COMMAND);
    } else if (equal(arg, L"--extra")) {
        change_extra(0);
    } else if (equal(arg, L"--repair")) {
        verify_value(OWNER, EXTRA, FOREIGN, sizeof FOREIGN);
        change_extra(1);
    } else if (equal(arg, L"--replace")) {
        CHECK(!missing_file(APP), 28);
        write_doc(APP, FOREIGN, sizeof FOREIGN);
    } else if (equal(arg, L"--verify-replaced")) {
        W text[64];
        CHECK(read_doc(APP, text) == COUNT(FOREIGN) && equal(text, FOREIGN), 29);
        CHECK(!missing_file(INBOX), 30);
        verify_value(ASSOC_KEY, 0, ASSOC_TYPE, sizeof ASSOC_TYPE);
        verify_value(OPEN_KEY, 0, OPEN_COMMAND, sizeof OPEN_COMMAND);
    } else if (equal(arg, L"--empty")) {
        CHECK(missing_key(ASSOC_KEY) && missing_key(OWNER) && missing_file(APP) &&
                  missing_file(INBOX),
              31);
    } else
        ExitProcess(9);
}
void start(void) {
    int argc;
    W **argv = CommandLineToArgvW(GetCommandLineW(), &argc);
    CHECK(argv && argc == 2, 9);
    exercise(argv[1]);
    CHECK(!LocalFree(argv), 32);
    ExitProcess(0);
}
