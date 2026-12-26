#include "../ntscan/directory.h"
void start(void) {
    setup();
    String txt = {10, 12, L"*.txt"};
    names(directory, 128, 2, &txt, 1);
    names(directory, 128, 2, 0, 0);
    names(directory, 128, 2, 0, 1);
    names(directory, 128, 1, 0, 1);
    names(directory, 128, 3, 0, 1);
    H next = open_dir(1);
    names(next, 128, 0, 0, 1);
    names(next, 128, 0, 0, 1);
    names(next, 128, 1, 0, 1);
    CHECK(CloseHandle(next), 89);
    end_scan();
}
