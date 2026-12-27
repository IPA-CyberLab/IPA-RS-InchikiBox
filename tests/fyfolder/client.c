#include "../fyshort/api.h"
void start(void) {
    open_watch();
    const W *n = ROOT u"\\DATA.TXT";
    (void)n;
    CHECK(extended(file, sizeof bytes, Dirs, 1, 3, 0), 93);
    nest();
    expected = identity(SUB);
    inspect_ex(file);
    tidy();
    close_watch();
}
