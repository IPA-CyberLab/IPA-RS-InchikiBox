#include "../ioevent/api.h"
void start(void) {
    begin(1);
    send_at(0, "ABCDEFG", 7);
    CHECK(SetFilePointerEx(file, 1, 0, 0), 53);
    Q pointer = ~1ull;
    for (U i = 0; i < 2; i++) {
        reset();
        awaited(NtReadFile(file, 0, 0, 0, &io, data, 2, i ? &pointer : 0, 0), 0);
        note(data[0]);
        location();
        reset();
        awaited(NtWriteFile(file, 0, 0, 0, &io, "ab", 2, i ? &pointer : 0, 0), 0);
        location();
    }
    receive_at(0, 7);
    done();
}
