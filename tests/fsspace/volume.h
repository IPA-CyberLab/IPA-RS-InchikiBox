#include "../handleinfo/api.h"
API U NtQueryVolumeInformationFile(H, IO *, void *, U, U);
API int GetVolumeInformationW(const W *, W *, U, U *, U *, U *, W *, U);
API int GetVolumeInformationByHandleW(H, W *, U, U *, U *, U *, W *, U);
API U GetDriveTypeW(const W *);
API U GetLogicalDrives(void);
API U GetLogicalDriveStringsW(U, W *);
API int GetVolumePathNameW(const W *, W *, U);
API int GetDiskFreeSpaceW(const W *, U *, U *, U *, U *);
API int GetDiskFreeSpaceExW(const W *, Q *, Q *, Q *);
API int SetEndOfFile(H);
static W current[320], root[4], fs[128], label[128];
static U serial, component, flags, spc, bps, free_clusters, clusters;
static U length(const W *s) {
    U n = 0;
    while (s[n])
        n++;
    return n;
}
static int equal(const W *s, const W *t, U n) {
    for (U i = 0; i < n; i++)
        if (s[i] != t[i])
            return 0;
    return 1;
}
static void mounted(void) {
    begin();
    U n = GetCurrentDirectoryW(320, current);
    CHECK(n >= 3 && n < 320 && current[0] >= 'A' && current[0] <= 'Z' && current[1] == ':' &&
              current[2] == '\\',
          74);
    for (U i = 0; i < 3; i++)
        root[i] = current[i];
}
static void identify(void) {
    mounted();
    CHECK(GetVolumeInformationW(root, label, 128, &serial, &component, &flags, fs, 128), 75);
    CHECK(GetDiskFreeSpaceW(root, &spc, &bps, &free_clusters, &clusters), 76);
}
