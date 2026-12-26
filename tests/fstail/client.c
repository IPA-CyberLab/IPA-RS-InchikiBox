#include "../fsmount/mount.h"
API int CreateDirectoryW(const W *, void *);
API int RemoveDirectoryW(const W *);
static void location(const W *s) {
    prepare();
    note(GetDriveTypeW(s));
    note(GetLastError());
    prepare();
    note(GetVolumeInformationW(s, 0, 0, 0, 0, 0, 0, 0));
    note(GetLastError());
    prepare();
    result[0] = '-';
    note(GetVolumeNameForVolumeMountPointW(s, result, 128));
    note(GetLastError());
    note(result[0]);
}
static void list(U cap) {
    prepare();
    result[0] = '-';
    result[1] = '-';
    result[2] = '-';
    result[3] = '-';
    result[4] = '-';
    U needed;
    note(GetVolumePathNamesForVolumeNameW(guid, result, cap, &needed));
    note(GetLastError());
    note(result[0] == root[0] ? 1 : result[0]);
    note(result[1]);
    note(result[2]);
    note(result[3]);
    note(result[4]);
}
void start(void) {
    mounted();
    CHECK(GetVolumeNameForVolumeMountPointW(root, guid, 128), 55);
    CHECK(CreateDirectoryW(L"小箱", 0), 56);
    location(L"小箱");
    location(L"小箱\\");
    location(L"小箱\\.");
    location(L"小箱\\..\\");
    location(L"absent\\");
    location(L"absent\\sub\\");
    location(L".\\");
    location(L"\\");
    list(0);
    list(1);
    list(2);
    list(4);
    list(5);
    CHECK(RemoveDirectoryW(L"小箱"), 57);
    finish();
}
