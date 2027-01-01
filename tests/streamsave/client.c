#include "pair.h"
API int CreateDirectoryW(const W *, Q);
API int MoveFileW(const W *, const W *);
API int RemoveDirectoryW(const W *);
void start(void) {
    setup();
    Q input = GetStdHandle(-10);
    for (D round = 0; round < Rounds; round++) {
        CHECK(CreateDirectoryW(HERE, 0), 1);
        for (D i = 0; i < Count; i++) {
            unsigned char data[Size];
            receive(input, data);
            Q h = CreateFileW(i ? draft : live, 0x40000000, 0, 0, 1, 128, 0);
            D n = 0;
            CHECK(h != ~0ull && WriteFile(h, data, Size, &n, 0) && n == Size, 2);
            close_file(h);
            if (i)
                CHECK(ReplaceFileW(live, draft, 0, 0, 0, 0), 3);
            send(ready);
            wait_for(done);
        }
        // The newest handle is closed. Only detached streams remain open.
        CHECK(MoveFileW(HERE, LATER), 4);
        CHECK(DeleteFileW(LATER NAME), 5);
        CHECK(RemoveDirectoryW(LATER), 6);
        send(ready);
        wait_for(done);
    }
    finish();
}
