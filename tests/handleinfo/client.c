#include "api.h"
static B content[5135];
static const Q times[] = {133431080000000000ull, 133431080100000000ull, 133431080200000000ull};
static void query(U nt, U kind, U size) {
    prepare();
    if (nt) {
        note(NtQueryInformationFile(file, &io, &data, size, kind));
        note(io.status);
        note(io.information);
    } else {
        note(GetFileInformationByHandleEx(file, kind, &data, size));
        note(GetLastError());
    }
}
static void basic(void) {
    for (U i = 0; i < 3; i++)
        note(data.q[i] == times[i]);
    note(data.q[3] > times[2]);
    note(data.x[8]);
    note(data.x[10]);
}
static void standard(void) {
    note(data.q[0] >= sizeof content);
    note(data.q[1]);
    note(data.x[4]);
    note(data.b[20]);
    note(data.b[21]);
    note(data.x[6]);
}
static void filename(void) {
    // The volume path differs between the private volume and Windows.
    U n = data.x[0] / 2;
    CHECK(n >= 8 && n < 510, 95);
    W *p = data.w + 2 + n - 8;
    note(p[0]);
    for (U i = 0; i < 7; ++i)
        note(p[i + 1] == path[i]);
}
void start(void) {
    begin();
    U done;
    CHECK(WriteFile(file, content, sizeof content, &done, 0) && done == sizeof content, 93);
    CHECK(SetFileTime(file, times, times + 1, times + 2), 94);
    prepare();
    note(GetFileInformationByHandle(file, &data));
    note(GetLastError());
    note(data.x[0]);
    note(data.x[1] == (U)times[0] && data.x[2] == (U)(times[0] >> 32));
    note(data.x[3] == (U)times[1] && data.x[4] == (U)(times[1] >> 32));
    note(data.x[5] == (U)times[2] && data.x[6] == (U)(times[2] >> 32));
    U serial = data.x[7];
    note(serial != 0);
    note(data.x[8]);
    note(data.x[9]);
    note(data.x[10]);
    Q index = ((Q)data.x[11] << 32) | data.x[12];
    note(index != 0);
    note(data.x[13]);
    query(0, 0, 40);
    basic();
    Q changed = data.q[3];
    query(1, 4, 40);
    basic();
    note(changed == data.q[3]);
    query(0, 1, 24);
    standard();
    query(1, 5, 24);
    standard();
    query(1, 6, 8);
    note(data.q[0] == index);
    query(1, 7, 4);
    note(data.x[0]);
    query(0, 9, 8);
    note(data.x[0]);
    note(data.x[1]);
    query(1, 35, 8);
    note(data.x[0]);
    note(data.x[1]);
    query(0, 18, 24);
    note(data.x[0] == serial);
    note(data.q[1] == index);
    note(!data.q[2]);
    Q volume = data.q[0];
    query(1, 59, 24);
    note(data.q[0] == volume);
    note(data.q[1] == index);
    note(!data.q[2]);
    query(1, 34, 56);
    note(data.q[0] == times[0]);
    note(data.q[3] == changed);
    note(data.q[4] >= sizeof content);
    note(data.q[5]);
    note(data.x[12]);
    query(0, 2, sizeof data);
    filename();
    finish();
}
