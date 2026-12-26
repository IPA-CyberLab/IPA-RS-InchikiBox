#include "../ntkeys/api.h"
static _Alignas(8) U buf[16];
static void enumerate(U slot, U names, U bytes, int data) {
    U kind = 0xface;
    for (U i = 0; i < 16; i++)
        buf[i] = 0xcccccccc;
    note(RegEnumValueW(root, slot, (W *)buf, &names, 0, &kind, data ? buf + 8 : 0, &bytes));
    note(names);
    note(kind);
    note(bytes);
    note(buf[0]);
    note(buf[1]);
    note(buf[8]);
    note(buf[9]);
}
void start(void) {
    begin();
    U num = 0x12345678;
    note(RegSetValueExW(root, L"例Ab", 0, 1, L"漢字", 6));
    enumerate(0, 12, 12, 1);
    enumerate(0, 4, 6, 1);
    enumerate(0, 3, 6, 1);
    enumerate(0, 1, 6, 1);
    enumerate(0, 4, 5, 1);
    enumerate(0, 4, 0, 0);
    enumerate(1, 8, 8, 1);
    note(RegSetValueExW(root, L"例aB", 0, 4, &num, 4));
    enumerate(0, 4, 5, 1);
    note(RegDeleteValueW(root, L"例aB"));
    note(RegSetValueExW(root, 0, 0, 4, &num, 4));
    enumerate(0, 1, 4, 1);
    enumerate(0, 0, 4, 1);
    U size = 0xface;
    note(NtEnumerateValueKey(root, 1, 2, buf, 12, &size));
    note(size);
    note(RegDeleteValueW(root, 0));
    finish();
}
