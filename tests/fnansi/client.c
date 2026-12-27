#include "../fnbasic/api.h"
void start(void) {
    CHECK(CreateDirectoryW(ROOT, 0), 87);
    CHECK(CreateDirectoryW(u"memo", 0), 91);
    SetLastError(0x3333);
    h = FindFirstChangeNotificationA("memo", 0, Files);
    result_change(h != Invalid);
    CHECK(h != Invalid, 92);
    add(u"memo\\a");
    sample(h, 700);
    end_watch(h);
    erase(u"memo\\a");
    CHECK(RemoveDirectoryW(u"memo"), 93);
    close_watch();
}
