#include "../hdwait/api.h"
void start(void) {
    original = mark(0);
    CHECK(SetHandleInformation(original, 2, 2), 84);
    copy_handle(0, 0, CopyAccess | CloseOriginal);
    if (alias)
        inspect(alias);
    if (inspect(original))
        CHECK(SetHandleInformation(original, 2, 0), 85);
    clean();
}
