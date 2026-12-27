#include "../mwempty/api.h"

void start(void) {
    initialize();
    same(84);
    poll(Alertable);
    poll(Alertable);
    posted();
    same(86);
    poll(Alertable);
    poll(Alertable);
    note(SleepEx(0, 1));
    peek(1);
    finish();
}
