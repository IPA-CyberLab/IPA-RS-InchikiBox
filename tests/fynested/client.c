#include "../fyshort/api.h"
void start(void) {
    open_watch();
    const W *n = ROOT u"\\DATA.TXT";
    (void)n;
    nest();
    add(A);
    expected = identity(A);
    CHECK(extended(file, sizeof bytes, Files, 1, 3, 0), 93);
    move(A, DEEP);
    inspect_ex(file);
    erase(DEEP);
    tidy();
    close_watch();
}
