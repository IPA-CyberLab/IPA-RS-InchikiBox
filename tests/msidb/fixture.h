// An original, deterministic two-table database. No product registration,
// executable, custom action, cabinet, transform or system installer is needed.
// The consumer supplies B = byte, W = WORD, D = DWORD and zeroed storage.
static void word(B *p, W n) {
    p[0] = n;
    p[1] = n >> 8;
}
static void dword(B *p, D n) {
    word(p, n);
    word(p + 2, n >> 16);
}
static void directory(B *p, const W *name, D left, D right, D start, D size) {
    D n = 0;
    for (; name[n]; n++)
        word(p + 2 * n, name[n]);
    word(p + 64, 2 * (n + 1));
    p[66] = 2;
    p[67] = 1;
    dword(p + 68, left);
    dword(p + 72, right);
    dword(p + 76, ~0u);
    dword(p + 116, start);
    dword(p + 120, size);
}
static D database_image(B *base, D sector) {
    // FAT 0, directory 1 (and 2 in v3), MiniFAT, mini stream.
    D end = ~1u, absent = ~0u, mini = sector == 512 ? 3 : 2;
    dword(base, 0xe011cfd0);
    dword(base + 4, 0xe11ab1a1);
    word(base + 24, 62);
    word(base + 26, sector == 512 ? 3 : 4);
    word(base + 28, 0xfffe);
    word(base + 30, sector == 512 ? 9 : 12);
    word(base + 32, 6);
    dword(base + 40, sector == 512 ? 0 : 1);
    dword(base + 44, 1);
    dword(base + 48, 1);
    dword(base + 56, 4096);
    dword(base + 60, mini);
    dword(base + 64, 1);
    dword(base + 68, end);
    for (D i = 80; i < 512; i += 4)
        dword(base + i, absent);
    B *fat = base + sector, *dir = fat + sector, *mf = base + sector * (mini + 1),
      *data = mf + sector;
    for (D i = 0; i < sector / 4; i++) {
        dword(fat + i * 4, i <= mini + 1 ? end : absent);
        dword(mf + i * 4, i < 7 ? end : absent);
    }
    dword(fat, ~2u);
    if (sector == 512)
        dword(fat + 4, 2);
    dword(mf + 4, 2);
    static const W root[] = {'R', 'o', 'o', 't', ' ', 'E', 'n', 't', 'r', 'y', 0};
    directory(dir, root, absent, absent, mini + 1, 7 * 64);
    dir[66] = 5;
    dword(dir + 76, 3);
    dword(dir + 80, 0xc1084);
    dir[88] = 0xc0;
    dir[95] = 0x46;
    // Each length is in bytes of CP932, including for the final DBCS value.
    static const char *const strings[] = {
        "Property",    "Value",      "Metric", "Name",    "Delta", "Total", "Label",
        "ProductName", "InchikiBox", "Mode",   "Offline", "alpha", "beta",  "\x93\xfa\x96\x7b",
        "Small"};
    static const B refs[] = {4, 1, 5, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1, 1};
    dword(data, 932);
    D offset = 0;
    for (D row = 0; row < sizeof(refs); row++) {
        const char *s = strings[row];
        D old = offset;
        while (*s)
            data[64 + offset++] = (B)*s++;
        word(data + 4 + 4 * row, offset - old);
        word(data + 6 + 4 * row, refs[row]);
    }
    // _Tables, _Columns, Property and Metric, each stored by column.
    word(data + 192, 1);
    word(data + 194, 3);
    static const W columns[] = {1, 1, 3, 3, 3, 3, 0x8001, 0x8002, 0x8001, 0x8002, 0x8003, 0x8004,
                                1, 2, 4, 5, 6, 7, 0xad48, 0x8f00, 0xad20, 0x9502, 0x8104, 0x9f18};
    for (D i = 0; i < 24; i++)
        word(data + 256 + 2 * i, columns[i]);
    static const W values[] = {8, 10, 9, 11};
    for (D i = 0; i < 4; i++)
        word(data + 320 + 2 * i, values[i]);
    B *metric = data + 384;
    word(metric, 12);
    word(metric + 2, 13);
    word(metric + 4, 0x8000 - 23);
    dword(metric + 8, 0x80000000u + 123456);
    dword(metric + 12, 0x80000000u - 654321);
    word(metric + 16, 14);
    word(metric + 18, 15);
    // A fixed sorted tree with names in MSI's compressed storage alphabet.
    static const W names[][8] = {
        {0x4840, 0x4216, 0x4577, 0x41ac},                          // Metric
        {0x4840, 0x3b3f, 0x43f2, 0x4438, 0x45b1},                  // _Columns
        {0x4840, 0x3f7f, 0x4164, 0x422f, 0x4836},                  // _Tables
        {0x4840, 0x4559, 0x44f2, 0x4568, 0x4737},                  // Property
        {0x4840, 0x3f3f, 0x4577, 0x446c, 0x3b6a, 0x45e4, 0x4824},  // _StringData
        {0x4840, 0x3f3f, 0x4577, 0x446c, 0x3e6a, 0x44b2, 0x482f}}; // _StringPool
    directory(dir + 128, names[0], absent, absent, 6, 20);
    directory(dir + 256, names[1], 1, absent, 4, 48);
    directory(dir + 384, names[2], 2, 5, 3, 4);
    directory(dir + 512, names[3], absent, absent, 5, 8);
    directory(dir + 640, names[4], 4, 6, 1, offset);
    directory(dir + 768, names[5], absent, absent, 0, 64);
    dir[128 + 67] = dir[512 + 67] = dir[768 + 67] = 0;
    return (mini + 3) * sector;
}
