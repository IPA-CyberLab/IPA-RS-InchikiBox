#include "../ntscan/directory.h"
void start(void) {
    setup();
    String pattern = {10, 12, L"*.txt"};
    names(directory, 12, 0, &pattern, 0);
    names(directory, 15, 0, &pattern, 0);
    names(directory, 16, 0, &pattern, 0);
    names(directory, 18, 0, &pattern, 0);
    names(directory, 21, 1, &pattern, 0);
    names(directory, 29, 1, &pattern, 0);
    names(directory, 30, 1, &pattern, 0);
    names(directory, 20, 0, 0, 0);
    names(directory, 22, 0, 0, 0);
    names(directory, 54, 1, 0, 0);
    names(directory, 56, 1, 0, 0);
    H h = open_dir(128);
    names(h, 128, 0, 0, 0);
    CHECK(CloseHandle(h), 89);
    names(file, 128, 0, 0, 0);
    end_scan();
}
