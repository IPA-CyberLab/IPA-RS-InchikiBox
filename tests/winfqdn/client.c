#include "../windirs/api.h"
static W wide[520];
static char narrow[520];
static void compare(U kind) {
    U n = 512;
    SetLastError(MARK);
    CHECK(GetComputerNameExW(kind, wide, &n), 1);
    note(GetLastError());
    note(n == wlen(wide));
    U x = 0;
    CHECK(!GetComputerNameExW(kind, 0, &x), 2);
    note(x == n + 1);
    note(x == n + 2);
    note(x == 2 * (n + 1));
    wide[n + 1] = 0x5151;
    U small = n + 1;
    OBS(GetComputerNameExW(kind, wide, &small) != 0);
    note(small == n);
    note(wide[n + 1] == 0x5151);
    U m = 512;
    SetLastError(MARK);
    CHECK(GetComputerNameExA(kind, narrow, &m), 3);
    note(GetLastError());
    note(m == alen(narrow));
}
void start(void) {
    for (U kind = 0; kind < 8; ++kind)
        compare(kind);
    done();
}
