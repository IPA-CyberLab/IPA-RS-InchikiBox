#include "mount.h"
static void mount(const W *name, U size) {
    prepare();
    result[0] = '-';
    note(GetVolumeNameForVolumeMountPointW(name, result, size));
    note(GetLastError());
    note(equal(result, guid, 50));
    note(result[0] == '-');
}
static void list(const W *name, U size) {
    prepare();
    result[0] = result[3] = result[4] = '-';
    U needed = MARK;
    note(GetVolumePathNamesForVolumeNameW(name, size ? result : 0, size, &needed));
    note(GetLastError());
    note(needed == 5 ? 5 : needed == MARK ? MARK : needed == 0 ? 0 : 1);
    note(result[0] == '-');
    note(equal(result, root, 4) && !result[4]);
}
void start(void) {
    mounted();
    CHECK(GetVolumeNameForVolumeMountPointW(root, guid, 128), 54);
    note(length(guid));
    note(begins(guid, L"\\\\?\\Volume{"));
    note(ends(guid, length(guid), L"}\\"));
    W drive[3] = {root[0], ':', 0};
    mount(root, 0);
    mount(root, 1);
    mount(root, 48);
    mount(root, 49);
    mount(root, 50);
    mount(root, 128);
    mount(drive, 128);
    mount(current, 128);
    mount(guid, 128);
    list(guid, 0);
    list(guid, 1);
    list(guid, 4);
    list(guid, 5);
    list(guid, 128);
    list(root, 128);
    guid[48] = 0;
    list(guid, 128);
    finish();
}
