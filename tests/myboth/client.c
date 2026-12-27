#include "../mwempty/api.h"

void start(void) {
    initialize();
    single_event(1);
    posted();
    same(88);
    check_wait(1, 0, PostBit, Alertable | All);
    check_wait(1, 0, PostBit, Alertable);
    event_state();
    note(SleepEx(0, 1));
    peek(1);
    drop(handles[0]);
    finish();
}
