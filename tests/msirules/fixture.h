// A read-only MSI with the two existing tables and four original rules
// for Metric. The stream chains are independent, even when fragmented.
#include "../msidb/fixture.h"
enum { RuleBytes = 3584 };
static void rule_image(B *base) {
    CHECK(database_image(base, 512) == RuleBytes - 512, 12);
    const D end = ~1u, none = ~0u;
    B *fat = base + 512, *dir = base + 1024, *mf = base + 2048, *data = base + 2560;
    dword(fat + 16, 5);
    dword(fat + 20, end);
    dword(dir + 120, 12 * 64);
    dword(mf, 7);      // _StringPool 0 -> 7
    dword(mf + 8, 8);  // _StringData 1 -> 2 -> 8
    dword(mf + 16, 9); // _Columns 4 -> 9
    for (D i = 7; i < 12; ++i)
        dword(mf + i * 4, i == 10 ? 11 : end);

    // The first 15 identifiers already exist in the original pool.
    static const char *const strings[] = {
        "_Validation", "Table",    "Column", "Nullable",    "MinValue", "MaxValue", "KeyTable",
        "KeyColumn",   "Category", "Set",    "Description", "Y",        "N"};
    word(data + 14, 9);
    for (D i = 4; i <= 7; i++)
        word(data + 4 * i + 2, 2);
    D used = 88;
    for (D i = 0; i < COUNT(strings); ++i) {
        D n = 0;
        while (strings[i][n]) {
            CHECK(used < 192, 13);
            data[used < 128 ? 64 + used : 512 + used - 128] = strings[i][n++];
            used++;
        }
        word(data + 448 + 4 * i, n);
        word(data + 450 + 4 * i, !i ? 11 : i >= 11 ? 2 : 1);
    }
    word(data + 196, 16);
    // Reshape the four columns of _Columns from six rows to sixteen.
    static const W types[] = {0xad20, 0xad20, 0x8d04, 0x9104, 0x9104,
                              0x9dff, 0x9502, 0x9d20, 0x9dff, 0x9dff};
    W cols[64];
    for (D c = 0; c < 4; c++)
        for (D r = 0; r < 6; r++) {
            B *p = data + 256 + 2 * (6 * c + r);
            cols[16 * c + r] = p[0] | p[1] << 8;
        }
    for (D r = 0; r < 10; r++) {
        cols[6 + r] = 16;
        cols[22 + r] = 0x8001 + r;
        cols[38 + r] = 17 + r;
        cols[54 + r] = types[r];
    }
    for (D i = 0; i < 64; i++)
        word(data + (i < 32 ? 256 : 512) + i * 2, cols[i]);

    B *rule = data + 640;
    for (D r = 0; r < 4; ++r) {
        word(rule + 2 * r, 3);
        word(rule + 8 + 2 * r, 4 + r);
        word(rule + 16 + 2 * r, r == 1 || r == 3 ? 27 : 28);
    }
    dword(rule + 24 + 4 * 2, 0x80000000u - 10);
    dword(rule + 40 + 4 * 2, 0x80000000u + 20);

    static const W name[] = {0x4840, 0x3fff, 0x43e4, 0x41ec, 0x45e4, 0x44ac, 0x4831, 0};
    directory(dir + 7 * 128, name, none, none, 10, 96);
    dword(dir + 2 * 128 + 120, 128);
    dword(dir + 3 * 128 + 120, 6);
    dword(dir + 5 * 128 + 120, used);
    dword(dir + 6 * 128 + 120, 116);
    dword(dir + 76, 4);
    for (D i = 1; i <= 7; ++i) {
        B *p = dir + i * 128;
        p[67] = !(i & 1);
        D step = i == 4 ? 2 : 1;
        dword(p + 68, i & 1 ? none : i - step);
        dword(p + 72, i & 1 ? none : i + step);
    }
}
