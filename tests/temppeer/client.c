#include "../streamsave/pair.h"
#include "../temphold/paths.h"
API int GetFileInformationByHandleEx(Q, D, void *, D);
static void missing(const W *path, D reason) {
    CHECK(CreateFileW(path, 0x80000000, 7, 0, 3, 128, 0) == ~0ull && GetLastError() == reason, 11);
}
void start(void) {
    setup();
    Q save = CreateFileW(SAVED, 0x40000000, 7, 0, 1, 128, 0);
    CHECK(save != ~0ull, 12);
    for (D i = 0; i < Rounds; i++) {
        wait_for(ready);
        CHECK(CreateFileW(TEMP, 0x80000000, 3, 0, 3, 128, 0) == ~0ull && GetLastError() == 32, 17);
        Q held = CreateFileW(TEMP, 0x80000000, 7, 0, 3, 128, 0);
        CHECK(held != ~0ull, 13);
        send(done);
        wait_for(ready);
        unsigned char standard[24], bytes[Size];
        CHECK(GetFileInformationByHandleEx(held, 1, standard, sizeof standard) && standard[20], 14);
        missing(TEMP, 2);
        missing(RENAMED, 5);
        receive(held, bytes);
        close_file(held);
        missing(RENAMED, 2);
        D n;
        CHECK(WriteFile(save, bytes, Size, &n, 0) && n == Size, 15);
        if (i + 1 == Rounds)
            close_file(save);
        send(done);
    }
    wait_for(ready);
    Q still_open = CreateFileW(TEMP, 0x80000000, 7, 0, 3, 128, 0);
    CHECK(still_open != ~0ull, 16);
    close_file(still_open);
    send(done);
    finish();
}
