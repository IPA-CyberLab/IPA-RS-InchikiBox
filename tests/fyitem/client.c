#include "../fyshort/api.h"
void start(void) {
    open_watch();
    const W *n = ROOT u"\\DATA.TXT";
    (void)n;
    H f = create(OLD);
    expected = file_id(f);
    CHECK(extended(file, sizeof bytes, Size, 1, 3, 0), 93);
    store_byte(f);
    drop(f);
    inspect_ex(file);
    erase(OLD);
    close_watch();
}
