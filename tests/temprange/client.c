// Low word zero, directory validation, and exact output after errors.
// Only the fresh, private working directory can receive a created file.
#include "../tempdir/api.h"
static W buffer[260];
static char bytes[260];
static void wide(const W *path, U n) {
    for (U i = 0; i < COUNT(buffer); ++i)
        buffer[i] = 'Q';
    SetLastError(MARK);
    U number = GetTempFileNameW(path, L"ABC", n, buffer);
    note(number != 0);
    note(GetLastError());
    if (buffer[0] == '.' && buffer[1] == '\\') {
        note(buffer[5] == '0' && buffer[6] == '.');
        note(buffer[2] == 'A' && buffer[3] == 'B' && buffer[4] == 'C');
        U attributes = GetFileAttributesW(buffer);
        note(attributes);
        if (attributes != ~0u)
            CHECK(DeleteFileW(buffer), 1);
    } else {
        for (U i = 0; i < 10; ++i)
            note(buffer[i]);
    }
}
void start(void) {
    wide(L".", 65536);
    wide(L"nope", 0);
    wide(L"nope\\", 123);
    for (U i = 0; i < COUNT(bytes); ++i)
        bytes[i] = 'Q';
    OBS(GetTempFileNameA("nope", "ABC", 7, bytes));
    for (U i = 0; i < 10; ++i)
        note((unsigned char)bytes[i]);
    wide(L".\\", 0xffffffffu);
    done();
}
