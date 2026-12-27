// Compare transient HKCU handles without depending on their numeric values.
// The harness requires an unused key on an explicitly disposable profile.
#include "../ntkeys/api.h"
void start(void) {
    begin();
    H held;
    U disposition = 0;
    Text leaf = {4, 6, L"更新"}, value = {4, 6, L"回数"};
    if (RegCreateKeyExW(root, leaf.data, 0, 0, 0, ALL, 0, &held, &disposition) || disposition != 1)
        ExitProcess(1);
    for (U batch = 0; batch < 15; batch++) {
        U total = 0;
        for (U step = 1; step <= 8; step++) {
            U i = batch * 8 + step;
            H parent = 0, h = 0, read = 0;
            if (RegOpenKeyExW(ROOT, path, 0, ALL, &parent))
                ExitProcess(2);
            Attr attr = {sizeof(Attr), parent, &leaf, 64, 0, 0};
            if (NtOpenKey(&h, 3, &attr) || RegCloseKey(parent))
                ExitProcess(3);
            if (NtSetValueKey(h, &value, 0, 4, &i, 4) || NtClose(h))
                ExitProcess(4);
            if (RegOpenKeyExW(root, leaf.data, 0, 1, &read))
                ExitProcess(5);
            U data = 0, size = 4, type = 0;
            if (RegQueryValueExW(read, value.data, 0, &type, &data, &size) || type != 4 ||
                size != 4 || data != i || RegCloseKey(read))
                ExitProcess(6);
            total += data;
        }
        note(total);
        U out[4], len = 0;
        note(NtQueryValueKey(held, &value, 2, out, sizeof out, &len));
        if (len != 16)
            ExitProcess(7);
        note(len);
        note(out[1]);
        note(out[2]);
        note(out[3]);
    }
    if (RegCloseKey(held) || RegDeleteKeyW(root, leaf.data))
        ExitProcess(8);
    finish();
}
