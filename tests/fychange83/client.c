#include "../fyshort/api.h"
void start(void) {
    open_watch();
    const W *n = ROOT u"\\DATA.TXT";
    (void)n;
    add(n);
    expected = identity(n);
    CHECK(extended(file, sizeof bytes, Attr, 1, 3, 0), 93);
    CHECK(SetFileAttributesW(n, 2), 97);
    inspect_ex(file);
    erase(n);
    close_watch();
}
