#include "../fyshort/api.h"
void start(void) {
    open_watch();
    nest();
    parent = identity(SUB);
    CHECK(extended(file, sizeof bytes, Files, 1, 3, 0), 93);
    const W *target = SUB u"\\meetings_july.txt";
    add(target);
    expected = identity(target);
    inspect_ex(file);
    erase(target);
    tidy();
    close_watch();
}
