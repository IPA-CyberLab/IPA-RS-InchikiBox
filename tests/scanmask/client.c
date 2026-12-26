#include "../ntscan/directory.h"
void start(void) {
    setup();
    String txt = {10, 10, L"*.TxTxxx"}, bin = {10, 12, L"*.bin"}, none = {8, 10, L"*.zz"};
    names(directory, 192, 2, &txt, 0);
    names(directory, 192, 2, &bin, 0);
    names(directory, 192, 2, &bin, 0);
    names(directory, 192, 3, &none, 0);
    names(directory, 192, 1, 0, 0);
    H next = open_dir(1);
    names(next, 192, 0, &none, 0);
    names(next, 192, 0, &txt, 0);
    names(next, 192, 1, &txt, 0);
    CHECK(CloseHandle(next), 89);
    next = open_dir(1);
    String exact = {18, 18, L"ALPHA.TXT"};
    names(next, 192, 0, &exact, 0);
    names(next, 192, 0, 0, 0);
    names(next, 192, 1, 0, 0);
    CHECK(CloseHandle(next), 89);
    end_scan();
}
