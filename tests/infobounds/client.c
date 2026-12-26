#include "../handleinfo/api.h"
static void short_call(U win, U kind, U size) {
    prepare();
    if (win) {
        note(GetFileInformationByHandleEx(file, kind, &data, size));
        note(GetLastError());
    } else {
        note(NtQueryInformationFile(file, &io, &data, size, kind));
        note(io.status);
        note(io.information);
    }
    note(data.x[0] != 0x55555555);
    note(data.b[size] != 0x55);
}
void start(void) {
    begin();
    short_call(1, 0, 0);
    short_call(1, 0, 39);
    short_call(1, 1, 23);
    short_call(1, 2, 3);
    short_call(1, 2, 7);
    short_call(1, 2, 8);
    short_call(1, 9, 7);
    short_call(1, 18, 23);
    short_call(0, 4, 39);
    short_call(0, 5, 23);
    short_call(0, 6, 7);
    short_call(0, 7, 3);
    short_call(0, 9, 4);
    short_call(0, 9, 7);
    short_call(0, 9, 8);
    short_call(0, 34, 55);
    short_call(0, 35, 7);
    short_call(0, 59, 23);
    short_call(0, 14, 7);
    finish();
}
