#include "../ntkeys/api.h"
static _Alignas(8) U buf[16];
static Text value = {6, 8, L"色aB!"};
static void observe(U mode, U n, int enumerate) {
    for (U i = 0; i < 16; i++)
        buf[i] = 0xcccccccc;
    U bytes = 0xface;
    note(enumerate ? NtEnumerateValueKey(root, 0, mode, buf, sizeof buf, &bytes)
                   : NtQueryValueKey(root, &value, mode, buf, sizeof buf, &bytes));
    note(bytes);
    for (U i = 0; i < n; i++)
        note(buf[i]);
}
void start(void) {
    begin();
    SetLastError(0x3456);
    note(NtSetValueKey(root, &value, 0, 1, L"春夏秋冬", 10));
    value.data = L"色Ab?";
    for (U i = 0; i < 2; i++) {
        observe(0, i ? 5 : 6, i);
        observe(1, i ? 10 : 11, i);
        observe(2, i ? 6 : 7, i);
        observe(3, i ? 10 : 11, i);
        if (!i)
            observe(4, 6, 0);
    }
    note(GetLastError());
    note(NtDeleteValueKey(root, &value));
    finish();
}
