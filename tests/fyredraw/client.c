#include "../fyshort/api.h"
void start(void) {
    open_watch();
    const W *n = ROOT u"\\DATA.TXT";
    (void)n;
    add(A);
    expected = identity(A);
    CHECK(extended(file, sizeof bytes, Files, 1, 3, 0), 93);
    move(A, n);
    inspect_ex(file);
    erase(n);
    close_watch();
}
