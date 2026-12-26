#include "path.h"
static void compare(Attr *a) {
    prepare();
    U rc = NtQueryAttributesFile(a, &data);
    note(rc);
    note(GetLastError());
    note(data.x[8]);
    note(data.q[0] != 0 && data.q[3] != 0);
    Q created = data.q[0], change = data.q[3];
    prepare();
    note(NtQueryFullAttributesFile(a, &data));
    note(GetLastError());
    note(data.x[12]);
    note((U)data.q[5]);
    note(created == data.q[0] && change == data.q[3]);
}
void start(void) {
    setup();
    compare(target(directory, L"ALPHA.txt"));
    compare(target(0, full(L"列挙\\亜.TXT", 1)));
    compare(target(directory, L"子"));
    compare(target(directory, L"unseen"));
    compare(target(directory, L"missing\\child.txt"));
    compare(target(file, L"a"));
    compare(target(0, full(L"列挙", 1)));
    H other = CreateFileW(L"列挙\\b.bin", 0x80000000, 0, 0, 3, 128, 0);
    CHECK(other != INVALID, 75);
    compare(target(directory, L"b.bin"));
    CHECK(CloseHandle(other), 76);
    end_scan();
}
