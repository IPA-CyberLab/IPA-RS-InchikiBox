#include "../hdwait/api.h"
void start(void) {
    original = mark(0);
    CHECK(SetHandleInformation(original, 1, 1), 84);
    copy_handle(Wait, 0, 0);
    if (alias)
        inspect(alias);
    clean();
}
