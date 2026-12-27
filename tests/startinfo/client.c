#include "api.h"
void start(void) {
    Startup w, a, again;
    snapshot(&w, 1);
    snapshot(&a, 0);
    note(a.flags == w.flags && a.show == w.show);
    GetStartupInfoW(&again);
    note(w.title == again.title && w.desktop == again.desktop);
    GetStartupInfoA(&again);
    note(a.title == again.title && a.desktop == again.desktop);
    // .NET redirects output on the reference machines. The initial flags
    // are launcher-specific. Test only the relations, never export values.
    for (U i = 0; i < 3; i++) {
        U which = -10u - i;
        H original = GetStdHandle(which);
        note(!(w.flags & 256) || w.stream[i] == original);
        note(!(a.flags & 256) || a.stream[i] == original);
        H other = (H)(Word)(0x100000229ull + i);
        SetLastError(MARK);
        note(!!SetStdHandle(which, other));
        note(GetLastError());
        note(GetStdHandle(which) == other);
        CHECK(SetStdHandle(which, original), 2);
        note(GetStdHandle(which) == original);
    }
    for (U i = 0; i < 3; i++) {
        U which = i == 0 ? -9u : i == 1 ? -13u : 0;
        OBS(GetStdHandle(which) == (H)-1);
        OBS(SetStdHandle(which, 0));
    }
    done();
}
