#include "../fdadd/api.h"
void start(void) {
    open_watch();
    add(ROOT u"\\a.txt");
    listen_for(Files, 0);
    move(ROOT u"\\a.txt", ROOT u"\\A.txt");
    inspect_changes();
    listen_for(Files, 0);
    note(WaitForSingleObject(get.event, 50));
    add(B);
    inspect_changes();
    erase(ROOT u"\\A.txt");
    erase(B);
    close_watch();
}
