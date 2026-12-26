#include "../ntkeys/api.h"
// Query the maxima after deletion, closure and shorter replacements.
static void stats(void) {
    U sub = 66, max = 66, val = 66, name = 66, bytes = 66;
    note(RegQueryInfoKeyW(root, 0, 0, 0, &sub, &max, 0, &val, &name, &bytes, 0, 0));
    note(sub);
    note(max);
    note(val);
    note(name);
    note(bytes);
}
void start(void) {
    begin();
    H longname, shortname;
    if (RegCreateKeyExW(root, L"first", 0, 0, 0, ALL, 0, &longname, 0) ||
        RegCreateKeyExW(root, L"AS", 0, 0, 0, ALL, 0, &shortname, 0))
        ExitProcess(92);
    stats();
    U v[5] = {0};
    if (RegSetValueExW(root, L"first", 0, 3, v, 19) || RegSetValueExW(root, L"S", 0, 3, v, 2))
        ExitProcess(93);
    stats();
    if (RegSetValueExW(root, L"first", 0, 3, v, 1))
        ExitProcess(94);
    stats();
    if (NtDeleteKey(longname))
        ExitProcess(95);
    stats();
    if (NtClose(longname) || RegDeleteValueW(root, L"first"))
        ExitProcess(97);
    stats();
    if (RegCloseKey(shortname) || RegDeleteKeyW(root, L"AS"))
        ExitProcess(98);
    stats();
    if (RegDeleteValueW(root, L"S"))
        ExitProcess(99);
    stats();
    if (RegCreateKeyExW(root, L"x", 0, 0, 0, ALL, 0, &shortname, 0) ||
        RegSetValueExW(root, L"z", 0, 3, v, 3))
        ExitProcess(100);
    stats();
    if (RegCloseKey(shortname) || RegDeleteKeyW(root, L"x"))
        ExitProcess(101);
    stats();
    if (RegSetValueExW(root, L"z", 0, 3, v, 0))
        ExitProcess(102);
    stats();
    finish();
}
