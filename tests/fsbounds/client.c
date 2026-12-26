#include "../fsspace/volume.h"
static void query(H h, U kind, U size) {
    prepare();
    note(NtQueryVolumeInformationFile(h, &io, &data, size, kind));
    note(io.status);
    note((U)io.information);
    note(data.x[0] == 0x55555555);
}
void start(void) {
    mounted();
    query(file, 1, 17);
    query(file, 1, 23);
    query(file, 3, 23);
    query(file, 3, 24);
    query(file, 3, 65);
    query(file, 4, 7);
    query(file, 4, 8);
    query(file, 5, 11);
    query(file, 5, 12);
    query(file, 5, 15);
    query(file, 5, 16);
    query(file, 7, 31);
    query(file, 7, 32);
    query(file, 7, 64);
    query(file, 11, 27);
    query(file, 11, 28);
    query((H)0, 3, 24);
    query((H)0, 3, 0);
    note(CloseHandle(file));
    query(file, 3, 24);
    file = CreateFileW(path, 0, 7, 0, 3, 128, 0);
    CHECK(file != INVALID, 78);
    query(file, 3, 24);
    query(file, 4, 8);
    query(file, 7, 32);
    finish();
}
