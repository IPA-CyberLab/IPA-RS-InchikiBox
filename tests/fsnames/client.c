#include "../fsspace/volume.h"
static W v[128], name[128], out[128];
static void drives(void) {
    U mask = GetLogicalDrives();
    note(!!(mask & (1u << (root[0] - 'A'))));
    U n = GetLogicalDriveStringsW(0, 0);
    note(n > 1 && n < 128);
    U copied = GetLogicalDriveStringsW(128, out);
    note(copied + 1 == n);
    CHECK(copied > 0 && copied < 128, 82);
    note(!out[copied] && !out[copied - 1]);
    U seen = 0;
    for (U i = 0; i + 3 < copied; i += 4) {
        CHECK(out[i] >= 'A' && out[i] <= 'Z' && out[i + 1] == ':' && out[i + 2] == '\\' &&
                  !out[i + 3],
              83);
        seen |= 1u << (out[i] - 'A');
    }
    note(seen == mask);
    note(GetDriveTypeW(0));
    note(GetDriveTypeW(root));
    prepare();
    note(GetVolumePathNameW(current, out, 128));
    note(GetLastError());
    note(equal(out, root, 4));
    prepare();
    note(GetVolumePathNameW(current, out, 2));
    note(GetLastError());
}
static void volume(int handle, U cap) {
    U a = 0, b = 0, c = 0;
    prepare();
    v[0] = name[0] = 0;
    int ok = handle ? GetVolumeInformationByHandleW(file, v, 128, &a, &b, &c, name, cap)
                    : GetVolumeInformationW(0, v, 128, &a, &b, &c, name, cap);
    note(ok);
    note(GetLastError());
    if (ok) {
        note(a == serial && b == component && c == flags);
        note(equal(v, label, length(label) + 1));
        note(equal(name, fs, length(fs) + 1));
    }
}
void start(void) {
    identify();
    drives();
    note(component > 0);
    note(length(fs) > 0);
    volume(0, 128);
    volume(1, 128);
    volume(0, 2);
    volume(1, 2);
    prepare();
    note(GetVolumeInformationW(root, 0, 0, 0, 0, 0, 0, 0));
    note(GetLastError());
    prepare();
    note(GetVolumeInformationByHandleW(0, v, 128, 0, 0, 0, name, 128));
    note(GetLastError());
    prepare();
    note(GetVolumeInformationW(current, v, 128, 0, 0, 0, name, 128));
    note(GetLastError());
    finish();
}
