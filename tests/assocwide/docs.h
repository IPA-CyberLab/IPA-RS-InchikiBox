// Only run on the virtual station. The edited document and association
// belong to this session. They must survive a full broker restart.
#include "api.h"
#define USER_KEY ((H)0xffffffff80000001ull)
#define REGISTERED L"C:\\Inchiki\\Note Pad.exe"
#define OPEN_COMMAND L"\"" REGISTERED L"\" \"%1\""
#define DOCUMENT L"日 本 100%&.ibd"
#define FOLDER L"C:\\Inchiki\\作業"
#define FULL_PATH FOLDER L"\\" DOCUMENT
#define BEFORE L"明日の会議"
#define AFTER L"明日の会議・確認済"
#define ASSOC_KEY L"Software\\Classes\\.ibd"
#define ASSOC_TYPE L"Inchiki.Note.1"
#define OPEN_KEY L"Software\\Classes\\" ASSOC_TYPE L"\\shell\\open\\command"

static inline U handles(void) {
    U count;
    CHECK(GetProcessHandleCount(GetCurrentProcess(), &count), 60);
    return count;
}
static inline void registration(const W *path, const void *text, U type, U bytes) {
    H key;
    CHECK(!RegCreateKeyExW(USER_KEY, path, 0, 0, 0, 3, 0, &key, 0), 61);
    CHECK(!RegSetValueExW(key, 0, 0, type, text, bytes), 62);
    CHECK(!RegCloseKey(key), 63);
}
static inline void install(void) {
    registration(ASSOC_KEY, ASSOC_TYPE, 1, sizeof ASSOC_TYPE);
    registration(OPEN_KEY, OPEN_COMMAND, 1, sizeof OPEN_COMMAND);
}
static inline void write_doc(const W *name, const W *text, U bytes) {
    U used;
    H f = CreateFileW(name, 0x40000000, 0, 0, 2, 0, 0);
    CHECK(f != (H)-1, 64);
    CHECK(WriteFile(f, text, bytes, &used, 0) && used == bytes && CloseHandle(f), 65);
}
static inline U read_doc(const W *name, W *out) {
    H f = CreateFileW(name, 0x80000000, 1, 0, 3, 0, 0);
    CHECK(f != (H)-1, 66);
    U bytes;
    CHECK(ReadFile(f, out, 126, &bytes, 0) && !(bytes & 1) && CloseHandle(f), 67);
    out[bytes / 2] = 0;
    return bytes / 2;
}
static inline void create_doc(void) {
    CHECK(CreateDirectoryW(FOLDER, 0), 68);
    write_doc(FULL_PATH, BEFORE, sizeof BEFORE - 2);
}
static inline void report_document(U initial) {
    W text[64];
    U length = read_doc(FULL_PATH, text);
    CHECK(length == COUNT(AFTER) - 1 && equal(text, AFTER), 69);
    CHECK(handles() == initial, 73);
    note(length);
    for (U i = 0; i < length; i++)
        note(text[i]);
    done();
}
static inline void wait_editor(H process) {
    U code;
    CHECK(process && !WaitForSingleObject(process, 4000), 70);
    CHECK(GetExitCodeProcess(process, &code) && CloseHandle(process), 71);
    CHECK(code == 27, code ? code : 72);
}
