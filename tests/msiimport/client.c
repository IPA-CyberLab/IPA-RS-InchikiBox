// The import library emits ordinal thunks for these documented functions.
// Compare the callable results to a second lookup by name. No package open.
#include "../msipkg/output.h"
API Q GetModuleHandleW(const W *);
API Q GetProcAddress(Q, const char *);
static void identity(Q module, const char *name, D number) {
    Q by_name = GetProcAddress(module, name);
    CHECK(by_name && by_name == GetProcAddress(module, (const char *)(Q)number), 10);
}
void start(void) {
    Q dll = GetModuleHandleW(L"msi.dll");
    CHECK(dll, 11);
    identity(dll, "MsiCloseHandle", 8);
    identity(dll, "MsiCreateRecord", 17);
    identity(dll, "MsiRecordGetInteger", 116);
    identity(dll, "MsiRecordGetStringW", 118);
    identity(dll, "MsiRecordSetInteger", 121);
    identity(dll, "MsiRecordSetStringW", 125);
    D r = MsiCreateRecord(2);
    CHECK(r && !MsiRecordSetInteger(r, 1, 4109), 12);
    CHECK(!MsiRecordSetStringW(r, 2, L"日本"), 13);
    int v = MsiRecordGetInteger(r, 1);
    W copy[3] = {0};
    D n = 3;
    CHECK(v == 4109 && !MsiRecordGetStringW(r, 2, copy, &n), 14);
    CHECK(n == 2 && copy[0] == 0x65e5 && copy[1] == 0x672c && !copy[2], 15);
    CHECK(!MsiCloseHandle(r), 16);
    append("record=");
    number(v);
    append(",");
    number(n);
    append(",");
    number(copy[0]);
    append(",");
    number(copy[1]);
    finish(0);
}
