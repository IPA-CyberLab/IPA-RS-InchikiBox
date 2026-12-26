#include "../ntscan/directory.h"
static void query(U kind, U size, U offset) {
    prepare();
    int ok = GetFileInformationByHandleEx(directory, kind, &data, size);
    note(ok);
    note(GetLastError());
    note(data.x[0]);
    note(data.x[15]);
    note(data.w[offset / 2]);
}
void start(void) {
    setup();
    query(11, 64, 104);
    query(11, 104, 104);
    query(11, 110, 104);
    query(11, 112, 104);
    query(10, 112, 104);
    query(10, 112, 104);
    query(10, 116, 104);
    query(10, 128, 104);
    query(10, 1024, 104);
    query(10, 1024, 104);
    query(11, 1024, 104);
    query(15, 1024, 68);
    query(14, 1024, 68);
    query(20, 1024, 88);
    query(19, 1024, 88);
    query(15, 80, 68);
    names(directory, 128, 2, 0, 0);
    end_scan();
}
