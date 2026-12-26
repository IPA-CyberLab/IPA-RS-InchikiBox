#include "../fsspace/volume.h"
API U GetDriveTypeA(const char *);
API U GetLogicalDriveStringsA(U, char *);
API int GetVolumePathNameA(const char *, char *, U);
API int GetVolumeInformationA(const char *, char *, U, U *, U *, U *, char *, U);
API int GetDiskFreeSpaceA(const char *, U *, U *, U *, U *);
API int GetDiskFreeSpaceExA(const char *, Q *, Q *, Q *);
static char drives[128], volume[128], name[128];
static char letter[] = "A:\\";
static void location(const char *s, U capacity) {
    prepare();
    drives[0] = drives[1] = drives[2] = drives[3] = drives[4] = '-';
    note(GetVolumePathNameA(s, drives, capacity));
    note(GetLastError());
    note(drives[0] == letter[0]);
    note(drives[1]);
    note(drives[2]);
    note(drives[3]);
    note(drives[4]);
}
static void info(U size) {
    U id = 0, max = 0, attr = 0;
    prepare();
    volume[0] = name[0] = '-';
    note(GetVolumeInformationA(letter, volume, 128, &id, &max, &attr, name, size));
    note(GetLastError());
    note(id == serial);
    note(max == component);
    note(attr == flags);
    note(name[0] == (char)fs[0]);
    note(volume[0] == (char)label[0]);
}
void start(void) {
    identify();
    letter[0] = (char)root[0];
    prepare();
    note(GetDriveTypeA(letter));
    note(GetLastError());
    prepare();
    U n = GetLogicalDriveStringsA(0, 0);
    note(n > 1 && n < 128);
    note(GetLastError());
    prepare();
    note(GetLogicalDriveStringsA(1, drives) == n);
    note(GetLastError());
    prepare();
    U len = GetLogicalDriveStringsA(128, drives);
    note(len + 1 == n);
    note(GetLastError());
    CHECK(len > 0 && len < 128, 56);
    note(!drives[len] && !drives[len - 1]);
    U mask = 0;
    for (U i = 0; i + 3 < len; i += 4) {
        CHECK(drives[i] >= 'A' && drives[i] <= 'Z' && drives[i + 1] == ':' &&
                  drives[i + 2] == '\\' && !drives[i + 3],
              57);
        mask |= 1u << (drives[i] - 'A');
    }
    note(mask == GetLogicalDrives());
    location(letter, 2);
    location(letter, 3);
    location(letter, 4);
    location(".", 128);
    location("missing", 128);
    info(2);
    info(128);
    U s, b, f, c;
    Q a, t, free;
    prepare();
    note(GetDiskFreeSpaceA(letter, &s, &b, &f, &c));
    note(GetLastError());
    note(s == spc && b == bps && c == clusters && f <= c);
    prepare();
    note(GetDiskFreeSpaceExA(".", &a, &t, &free));
    note(GetLastError());
    note(t == (Q)c * s * b && a <= free && free <= t);
    finish();
}
