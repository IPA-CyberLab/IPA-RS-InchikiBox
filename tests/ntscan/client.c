#include "directory.h"
void start(void) {
    setup();
    H duplicate = 0, process = GetCurrentProcess();
    CHECK(DuplicateHandle(process, directory, process, &duplicate, 0, 0, 2), 89);
    H second = open_dir(1);
    names(directory, 128, 2, 0, 0);
    names(duplicate, 128, 2, 0, 0);
    names(second, 128, 2, 0, 0);
    names(directory, 128, 2, 0, 0);
    CHECK(CloseHandle(second) && CloseHandle(duplicate), 89);
    for (U i = 0; i < 5; i++)
        names(directory, 128, 2, 0, 0);
    names(directory, 128, 3, 0, 0);
    names(directory, 128, 0, 0, 0);
    names(directory, 128, 0, 0, 0);
    end_scan();
}
