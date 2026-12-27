#include "../exwrite/api.h"
void start(void) {
    begin(1);
    H copy;
    H me = GetCurrentProcess();
    CHECK(DuplicateHandle(me, file, me, &copy, 0, 0, 2), 50);
    CHECK(SetFilePointerEx(copy, 12, 0, 0), 51);
    send_at(5, "abc", 3);
    location();
    drop(file);
    file = copy;
    location();
    receive_at(4, 4);
    location();
    done();
}
