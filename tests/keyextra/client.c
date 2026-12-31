// Check both mapping directions separately: one VK can have several
// scan codes, and only some translation modes distinguish the sides.
#include "../keyconvert/api.h"
API U MapVirtualKeyA(U, U);
API U MapVirtualKeyW(U, U);
static H layout;
static B keys[256];
static U query(U code, U kind) {
    U v = MapVirtualKeyExW(code, kind, layout);
    CHECK(v == MapVirtualKeyExA(code, kind, layout) && v == MapVirtualKeyA(code, kind) &&
              v == MapVirtualKeyW(code, kind),
          2);
    return v;
}
static void pair(U k, U scan) {
    field(query(k, 0));
    field(query(k, 4));
    field(query(k, 2));
    field(query(scan, 1));
    field(query(scan, 3));
    W w[3] = {0, 0, 0x1753};
    int n = ToUnicodeEx(k, scan & 255, keys, w, 2, 4, layout);
    CHECK(w[2] == 0x1753, 3);
    field(n == 1 ? w[0] : n == 0 ? 0 : 65535);
}
void start(void) {
    static const W scans[] = {0x52, 0x4f, 0x50, 0x51, 0x4b, 0x4c, 0x4d, 0x47, 0x48, 0x49};
    layout = GetKeyboardLayout(0);
    CHECK(layout, 1);
    for (U i = 0; i < 10; i++)
        pair(0x60 + i, scans[i]);
    // Keep each group within the 512-byte reporting buffer.
    U written = 0;
    append(",");
    CHECK(WriteFile(GetStdHandle(-11), out, pos, &written, 0) && written == pos, 4);
    pos = 0;
    pair(0x6a, 0x37);
    pair(0x6b, 0x4e);
    pair(0x6d, 0x4a);
    pair(0x6e, 0x53);
    pair(0x6f, 0xe035);
    pair(13, 0xe01c);
    pair(0x90, 0x45);
    pair(0x91, 0x46);
    pair(0x7c, 0x64);
    pair(0x87, 0x76);
    pair(0x5b, 0xe05b);
    pair(0x5c, 0xe05c);
    pair(0x5d, 0xe05d);
    pair(0x2c, 0xe037);
    finish(0);
}
