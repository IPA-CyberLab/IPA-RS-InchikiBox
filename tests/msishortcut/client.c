// Parse the two links without invoking a shortcut resolver or running
// their target. This probe is independent of the runtime's serializer.
#include "../msipkg/output.h"
API int GetFileSizeEx(Q, Q *);
API int ReadFile(Q, void *, D, D *, void *);
API int GetVolumeInformationW(const W *, W *, D, D *, D *, D *, W *, D);
static B data[1536];
static D used, volume;
static D load_file(const W *name, int read) {
    Q file = CreateFileW(name, 0x80000000, 7, 0, 3, 0x80, 0), length;
    CHECK(file != ~0ull && GetFileSizeEx(file, &length) && length && length <= 0xffffffffu, 10);
    if (read)
        CHECK(length <= sizeof(data) && ReadFile(file, data, sizeof(data), &used, 0) &&
                  used == length, 11);
    CHECK(CloseHandle(file), 12);
    return (D)length;
}
static D value(D at, D n) {
    D result = 0;
    CHECK(n <= 4 && at <= used && n <= used - at, 13);
    for (D i = 0; i < n; i++)
        result |= (D)data[at + i] << (8 * i);
    return result;
}
static D text(D pos, const W *expected) {
    D n = value(pos, 2);
    pos += 2;
    for (D i = 0; i < n; i++)
        CHECK(expected[i] && value(pos + 2 * i, 2) == expected[i], 14);
    CHECK(!expected[n], 15);
    return pos + 2 * n;
}
static void read_link(const W *name, D bytes, int startup) {
    D size = load_file(name, 1);
    CHECK(value(0, 4) == 76 && value(4, 4) == 0x21401 && value(12, 1) == 192 &&
          value(19, 1) == 70, 16);
    CHECK(value(20, 4) == (startup ? 0x020002f2 : 0x020002d6) && value(52, 4) == bytes, 17);
    CHECK(value(60, 4) == (startup ? 7 : 1), 18);
    D info = value(76, 4), id = value(88, 4);
    CHECK(info <= size - 76 && id < info && value(76 + id + 8, 4) == volume, 19);
    D narrow = value(92, 4), wide = value(104, 4);
    CHECK(narrow < info && wide < info, 20);
    static const W target[] = L"C:\\Inchiki\\GuestApp\\job.exe";
    for (D i = 0; i < sizeof(target) / 2; i++) {
        CHECK(value(76 + narrow + i, 1) == target[i], 21);
        CHECK(value(76 + wide + i * 2, 2) == target[i], 22);
    }
    D pos = 76 + info;
    if (!startup)
        pos = text(pos, L"Guest utility");
    pos = text(pos, L"C:\\Inchiki\\GuestApp");
    if (startup)
        pos = text(pos, L"--instance");
    pos = text(pos, L"C:\\Inchiki\\Installer\\Badge.ico");
    CHECK(value(pos, 4) == 788 && value(pos + 4, 4) == 0xa0000001, 27);
    for (D i = 0; i < 260; i++) {
        D unit = i < sizeof(target) / 2 ? target[i] : 0;
        CHECK(value(pos + 8 + i, 1) == unit && value(pos + 268 + 2 * i, 2) == unit, 28);
    }
    pos += 788;
    CHECK(value(pos, 4) == 0 && size == pos + 4, 23);
}
void start(void) {
    CHECK(GetVolumeInformationW(0, 0, 0, &volume, 0, 0, 0, 0) && volume, 24);
    D bytes = load_file(L"GuestApp\\job.exe", 0);
    read_link(L"Programs\\Launch utility.lnk", bytes, 0);
    read_link(L"StartUp\\Startup.lnk", bytes, 1);
    CHECK(load_file(L"Installer\\Badge.ico", 1) == 70, 25);
    CHECK(value(0, 4) == 65536 && value(4, 2) == 1 && value(14, 4) == 48 &&
          value(18, 4) == 22 && value(62, 4) == 0xff4488dd, 26);
    append("links=2 icon=1");
    finish(0);
}
