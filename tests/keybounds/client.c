#include "../ntkeys/api.h"
static _Alignas(8) U buf[16];
static Text value = {6, 8, L"色aB!"};
static void query(U mode, U cap, U i) {
    for (U j = 0; j < 16; j++)
        buf[j] = 0xcccccccc;
    U bytes = 0xface;
    note(NtQueryValueKey(root, &value, mode, cap ? buf : 0, cap, &bytes));
    note(bytes);
    note(buf[0]);
    note(buf[i]);
    note(buf[i + 1]);
}
void start(void) {
    begin();
    note(NtSetValueKey(root, &value, 0, 1, L"春夏秋冬", 10));
    query(0, 0, 2);
    query(0, 11, 2);
    query(0, 12, 2);
    query(0, 15, 3);
    query(1, 19, 4);
    query(1, 20, 4);
    query(1, 25, 5);
    query(1, 30, 7);
    query(1, 35, 7);
    query(2, 11, 2);
    query(2, 12, 2);
    query(2, 13, 2);
    query(2, 21, 4);
    query(3, 29, 6);
    query(4, 7, 1);
    query(4, 8, 1);
    query(4, 11, 1);
    query(0xff, 64, 1);
    note(NtDeleteValueKey(root, &value));
    finish();
}
