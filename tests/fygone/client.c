#include "../fyshort/api.h"
void start(void) {
    open_watch();
    const W *n = ROOT u"\\DATA.TXT";
    (void)n;
    add(A);
    expected = identity(A);
    CHECK(extended(file, sizeof bytes, Files, 1, 3, 0), 93);
    erase(A);
    inspect_ex(file);
    close_watch();
}
