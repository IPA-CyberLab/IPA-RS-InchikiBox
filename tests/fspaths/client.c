#include "../fsspace/volume.h"
static W out[128];
static void lookup(const W *s, U capacity) {
    for (U i = 0; i < 5; i++)
        out[i] = '-';
    prepare();
    note(GetVolumePathNameW(s, out, capacity));
    note(GetLastError());
    note(out[0] == root[0] ? 1 : out[0] == root[0] + 32 ? 2 : out[0]);
    note(out[1]);
    note(out[2]);
    note(out[3]);
    note(out[4]);
}
void start(void) {
    mounted();
    W lower[4] = {root[0] + 32, ':', '\\', 0};
    lookup(root, 0);
    lookup(root, 1);
    lookup(root, 2);
    lookup(root, 3);
    lookup(root, 4);
    lookup(lower, 128);
    lookup(current, 128);
    lookup(L"\\", 128);
    lookup(L".", 128);
    lookup(path, 128);
    lookup(L"", 128);
    lookup(L"missing", 128);
    lookup(L"missing\\child", 128);
    finish();
}
