// Close a duplicate after the peer has opened the same file by name.
// Finally hold a different deletion request across a volume checkpoint.
#include "../streamsave/pair.h"
#include "paths.h"
API int DuplicateHandle(Q, Q, Q, Q *, D, int, D);
API int MoveFileW(const W *, const W *);
API int FlushFileBuffers(Q);
static Q temporary(Q in) {
    unsigned char bytes[Size];
    receive(in, bytes);
    D n;
    Q h = CreateFileW(TEMP, 0xc0000000, 7, 0, 1, 0x04000080, 0);
    CHECK(h != ~0ull && WriteFile(h, bytes, Size, &n, 0) && n == Size, 1);
    return h;
}
void start(void) {
    setup();
    Q input = GetStdHandle(-10);
    for (D i = 0; i < Rounds; i++) {
        Q h = temporary(input), copy = 0;
        CHECK(DuplicateHandle(~0ull, h, ~0ull, &copy, 0, 0, 2), 2);
        close_file(h);
        send(ready);
        wait_for(done);
        CHECK(MoveFileW(TEMP, RENAMED), 3);
        close_file(copy);
        send(ready);
        wait_for(done);
    }
    Q hold = temporary(input);
    CHECK(FlushFileBuffers(hold), 4);
    D n;
    CHECK(WriteFile(GetStdHandle(-11), "!", 1, &n, 0) && n == 1, 5);
    unsigned char release;
    CHECK(ReadFile(input, &release, 1, &n, 0) && n == 1 && release == 'q', 6);
    send(ready);
    wait_for(done);
    // Deliberately rely on process teardown for hold.
    finish();
}
