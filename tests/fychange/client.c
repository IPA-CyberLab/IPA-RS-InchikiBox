#include "../fyshort/api.h"
void start(void) {
    open_watch();
    const W *n = ROOT u"\\DATA.TXT";
    (void)n;
    add(A);
    expected = identity(A);
    CHECK(extended(file, sizeof bytes, Attr, 1, 3, 0), 93);
    CHECK(SetFileAttributesW(A, 2), 97);
    inspect_ex(file);
    erase(A);
    close_watch();
}
