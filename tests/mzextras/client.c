#include "../mwempty/api.h"
void start(void) {
    initialize();
    poll(24);
    poll(31);
    posted();
    poll(16);
    peek(0);
    poll(16);
    poll(20);
    poll(8);
    poll(12);
    poll(24);
    poll(28);
    peek(1);
    finish();
}
