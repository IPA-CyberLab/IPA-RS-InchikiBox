#include "../fnbasic/api.h"
void start(void) {
    CHECK(CreateDirectoryW(ROOT, 0), 87);
    first(Files, 0);
    U flags = 555;
    SetLastError(0x2112);
    result_change(GetHandleInformation(h, &flags));
    note(flags);
    note(GetFileType(h));
    end_watch(h);
    sample(h, 0);
    next_change(h);
    end_watch(h);
    close_watch();
}
