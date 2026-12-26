#include "../ntscan/directory.h"
static void step(U size, U flags) {
    names(directory, size, flags, 0, 0);
    names(directory, 128, 2, 0, 0);
}
void start(void) {
    setup();
    step(16, 1);
    step(31, 1);
    step(32, 1);
    step(16, 3);
    step(48, 1);
    step(62, 1);
    end_scan();
}
