#include "../exwrite/api.h"
static void after_write(U error, U n, Overlap *o) {
    completed(error, n, o);
    get.offset = 1;
    CHECK(ReadFileEx(file, data, 2, &get, completed), 51);
    note(calls);
}
void start(void) {
    begin(1);
    CHECK(WriteFileEx(file, "abc", 3, &put, after_write), 50);
    drain(2);
    note(data[0]);
    note(data[1]);
    location();
    done();
}
