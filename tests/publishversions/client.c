// Use the same reader and protocol as ReplaceFileW. Publish generation
// two with a Win32 path and generation three with a counted NT sibling.
#include "../streamsave/pair.h"
#include "../renameopen/request.h"
API int MoveFileW(const W *, const W *);
API int RemoveDirectoryW(const W *);
void start(void) {
    setup();
    Q in = GetStdHandle(-10);
    for (D round = 0; round < Rounds; round++) {
        CHECK(CreateDirectoryW(HERE, 0), 1);
        for (D version = 0; version < Count; version++) {
            unsigned char data[Size];
            D n;
            receive(in, data);
            Q f = CreateFileW(version ? draft : live, 0xc0010000, 7, 0, 1, 128, 0);
            CHECK(f != BAD && WriteFile(f, data, Size, &n, 0) && n == Size, 2);
            Q id = identity(f);
            if (version) {
                int native = version == 2;
                CHECK(!rename_to(f, native, native ? &NAME[1] : live, 3) && identity(f) == id, 3);
            }
            close_file(f);
            send(ready);
            wait_for(done);
        }
        CHECK(MoveFileW(HERE, LATER) && DeleteFileW(LATER NAME) && RemoveDirectoryW(LATER), 4);
        send(ready);
        wait_for(done);
    }
    finish();
}
