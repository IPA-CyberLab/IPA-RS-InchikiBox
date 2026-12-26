#include "../ntscan/directory.h"
void start(void) {
    setup();
    String txt = {10, 10, L"*.TXT"}, bin = {10, 10, L"*.bin"}, all = {2, 2, L"*"},
           none = {8, 8, L"*.ZZ"};
    names(directory, 128, 2, &txt, 0);
    names(directory, 128, 2, &bin, 0);
    names(directory, 128, 3, &bin, 0);
    names(directory, 128, 3, 0, 0);
    names(directory, 128, 3, &none, 0);
    names(directory, 128, 1, &all, 0);
    names(directory, 128, 3, &txt, 1);
    names(directory, 128, 3, &bin, 1);
    names(directory, 128, 1, &txt, 1);
    names(directory, 128, 1, 0, 0);
    end_scan();
}
