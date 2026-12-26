#include "api.h"
static U buf[12];
static void fetch(H h, Text *name) {
    U size = 0xface;
    for (U i = 0; i < 5; i++)
        buf[i] = 0xcccccccc;
    note(NtQueryValueKey(h, name, 2, buf, 20, &size));
    note(size);
    for (U i = 0; i < 5; i++)
        note(buf[i]);
}
static void read_win32(H h, const W *name) {
    U size = 8, type = 0xface;
    buf[0] = buf[1] = 0xcccccccc;
    note(RegQueryValueExW(h, name, 0, &type, buf, &size));
    note(type);
    note(size);
    note(buf[0]);
    note(buf[1]);
}
void start(void) {
    begin();
    Text key = {6, 8, L"設定A!"}, value = {6, 8, L"値XY!"}, empty = {0, 0, 0};
    Attr attr = {sizeof(Attr), root, &key, 64, 0, 0};
    U disposition = 0xface;
    H h = 0, read = 0, other = 0, sub = 0;
    SetLastError(0x4c9a);
    note(NtOpenKey(&h, 1, &attr));
    note(!!h);
    note(NtCreateKey(&h, ALL, &attr, 0, 0, 0, &disposition));
    note(disposition);
    note(!!h);
    if (!h)
        ExitProcess(1);
    note(GetLastError());
    note(NtOpenKeyEx(&read, 1, &attr, 0));
    note(!!read);
    note(NtOpenKey(&other, ALL, &attr));
    note(!!other);
    if (!read || !other)
        ExitProcess(2);
    note(NtClose(other));
    note(NtCreateKey(&other, ALL, &attr, 0, 0, 0, &disposition));
    note(disposition);
    note(NtClose(other));
    note(NtSetValueKey(read, &value, 0, 1, L"大阪", 6));
    note(NtDeleteValueKey(read, &value));
    note(NtDeleteKey(read));
    fetch(h, &value);
    note(NtSetValueKey(h, &value, 0, 1, L"東京", 6));
    fetch(read, &value);
    note(NtFlushKey(h));
    note(GetLastError());
    note(RegOpenKeyExW(root, L"設定a", 0, ALL, &sub));
    if (!sub)
        ExitProcess(3);
    read_win32(sub, L"値xy");
    U data = 0x12345678;
    note(RegSetValueExW(sub, L"値XY", 0, 4, &data, 4));
    fetch(h, &value);
    note(NtSetValueKey(h, &empty, 0, 4, &data, 4));
    read_win32(sub, 0);
    fetch(h, &empty);
    note(NtDeleteValueKey(h, &value));
    note(NtDeleteValueKey(h, &value));
    read_win32(sub, L"値XY");
    note(RegDeleteValueW(sub, 0));
    fetch(h, &empty);
    note(NtDeleteKey(h));
    note(NtSetValueKey(h, &value, 0, 4, &data, 4));
    fetch(read, &value);
    note(NtDeleteKey(h));
    other = 0;
    note(NtOpenKey(&other, 1, &attr));
    if (other && other != h && other != read && other != sub)
        NtClose(other);
    note(RegCloseKey(read));
    note(NtClose(sub));
    note(NtClose(h));
    other = 0;
    note(NtOpenKey(&other, 1, &attr));
    note(!!other);
    finish();
}
