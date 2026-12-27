// Never log a name or its length. Compare small-buffer size formulas
// against the same API's successful result and the terminator position.
#include "../windirs/api.h"
static W wide[513];
static char narrow[513];
typedef int (*Wide)(W *, U *);
typedef int (*Narrow)(char *, U *);
static void compare(Wide w, Narrow a) {
    U full = 512;
    CHECK(w(wide, &full), 1);
    U n = wlen(wide);
    full = 512;
    CHECK(a(narrow, &full), 2);
    U m = alen(narrow);
    CHECK(n && n < 510 && m && m < 510, 3);
    for (U i = 0; i < 3; i++) {
        U x = i == 2 ? n : i;
        U y = i == 2 ? m : i;
        OBS(w(wide, &x) != 0);
        note(x == n + 1);
        note(x == 2 * (n + 1));
        OBS(a(narrow, &y) != 0);
        note(y == m + 1);
        note(y == m + 2);
        note(y == 2 * (n + 1));
        note(y == 2 * n + 1);
        note(y == 257);
        note(y == 514);
    }
    full = n + 1;
    OBS(w(wide, &full) != 0);
    full = m + 1;
    OBS(a(narrow, &full) != 0);
}
void start(void) {
    compare(GetComputerNameW, GetComputerNameA);
    compare(GetUserNameW, GetUserNameA);
    done();
}
