#include "../streamsave/pair.h"
void start(void) {
    setup();
    Q output = GetStdHandle(-11);
    for (D round = 0; round < Rounds; round++) {
        Q held[Count], indices[Count];
        unsigned char data[Count][Size];
        for (D i = 0; i < Count; i++) {
            wait_for(ready);
            held[i] = CreateFileW(live, 0x80000000, 7, 0, 3, 128, 0);
            D info[13];
            CHECK(held[i] != ~0ull && GetFileInformationByHandle(held[i], info), 11);
            indices[i] = info[12] | ((Q)info[11] << 32);
            for (D j = 0; j < i; j++)
                CHECK(indices[i] != indices[j], 12);
            if (i + 1 == Count) {
                receive(held[i], data[i]);
                close_file(held[i]);
            }
            send(done);
        }
        wait_for(ready);
        for (D i = 0; i + 1 < Count; i++) {
            D info[13];
            CHECK(GetFileInformationByHandle(held[i], info) &&
                      indices[i] == (info[12] | ((Q)info[11] << 32)),
                  13);
            receive(held[i], data[i]);
            close_file(held[i]);
        }
        D n = 0;
        CHECK(WriteFile(output, data, sizeof data, &n, 0) && n == sizeof data, 14);
        send(done);
    }
    finish();
}
