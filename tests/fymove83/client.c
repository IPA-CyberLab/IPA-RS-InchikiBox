#include "../fyshort/api.h"
void start(void) {
    open_watch();
    const W *n = ROOT u"\\DATA.TXT";
    (void)n;
    add(n);
    expected = identity(n);
    CHECK(extended(file, sizeof bytes, Files, 1, 3, 0), 93);
    move(n, ROOT u"\\DATA.BAK");
    inspect_ex(file);
    erase(ROOT u"\\DATA.BAK");
    close_watch();
}
