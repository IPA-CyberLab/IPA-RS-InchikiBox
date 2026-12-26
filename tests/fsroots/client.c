#include "../fsspace/volume.h"
static void kind(const W *p) {
    prepare();
    note(GetDriveTypeW(p));
    note(GetLastError());
    prepare();
    note(GetVolumeInformationW(p, 0, 0, 0, 0, 0, 0, 0));
    note(GetLastError());
}
static W name[128], v[128];
static void buffers(U label_size, U fs_size) {
    prepare();
    U a = 0, b = 0, c = 0;
    name[0] = v[0] = 0x5555;
    note(GetVolumeInformationW(root, v, label_size, &a, &b, &c, name, fs_size));
    note(GetLastError());
    note(a == serial);
    note(b == component);
    note(c == flags);
    note(name[0] == fs[0]);
    note(v[0] == label[0]);
}
void start(void) {
    identify();
    W drive[3] = {root[0], ':', 0};
    W lower[4] = {root[0] + 32, ':', '\\', 0};
    kind(0);
    kind(root);
    kind(lower);
    kind(drive);
    kind(L"\\");
    kind(L"");
    kind(L".");
    kind(current);
    kind(L".\\");
    kind(path);
    kind(L"missing-item");
    kind(L"missing-dir\\");
    buffers(0, 128);
    buffers(length(label) + 1, 128);
    buffers(128, 0);
    buffers(128, length(fs));
    buffers(128, length(fs) + 1);
    buffers(128, 128);
    finish();
}
