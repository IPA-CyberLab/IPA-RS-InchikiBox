#include "../mwempty/api.h"

void start(void) {
    initialize();
    poll(8);
    poll(16);
    poll(32);
    poll(64);
    poll(128);
    poll(256);
    poll(512);
    posted();
    poll(8);
    poll(16);
    poll(32);
    poll(64);
    poll(128);
    poll(256);
    poll(512);
    peek(1);
    finish();
}
