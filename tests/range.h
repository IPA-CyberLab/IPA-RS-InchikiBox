// Emulate a sparse, near-256 MiB file with two-level DIFAT and the first
// directory sector at the far end. Materialize just its metadata.
#include "../src/cfbcursor.h"
static CfbCursor cursor;
static u8 prefix[(CfFats + 48) * 512], result[CfbBytes];
static u32 extent, interruptAt;
static u32 range_fetch(void *arg, u32 off, u8 *out, u32 bytes) {
    const u8 *source = arg;
    CHECK(off <= extent && bytes <= extent - off);
    if (interruptAt && off >= interruptAt)
        return 0;
    if (source == prefix && off >= extent - 512)
        source = image + 1024, off -= extent - 512;
    else
        CHECK(off + bytes <= (source == prefix ? sizeof(prefix) : sizeof(image)));
    memcpy(out, source + off, bytes);
    return extent;
}
static int verify_range(u8 *file) {
    u8 root[128];
    if (!cf_open(&cursor, range_fetch, file, root))
        return 0;
    for (unsigned i = 0; i < c.count; i++) {
        const CfbStream *s = c.stream + i;
        unsigned units = decode(s->name + 64, 2) / 2 - 1, size;
        u16 name[32];
        CHECK(units < 32);
        for (unsigned k = 0; k < units; k++)
            name[k] = decode(s->name + k * 2, 2);
        if (!cf_read(&cursor, name, units, result, sizeof(result), &size) || size != s->size)
            return 0;
        for (unsigned j = 0; j < size; j++)
            CHECK(result[j] == c.data[s->offset + j]);
    }
    unsigned unused;
    CHECK(!cf_read(&cursor, u"Missing", 7, result, sizeof(result), &unused) && cursor.missing);
    return 1;
}
static void sparse_media(void) {
    unsigned bytes = make(512);
    CHECK(cfb_read(&c, image, bytes));
    memcpy(prefix, image, bytes);
    enum { first = 6, difat = first + CfFats, last = CfSectors - 2 };
    extent = CfMax;
    dword(prefix + 44, CfFats);
    dword(prefix + 48, last);
    dword(prefix + 68, difat);
    dword(prefix + 72, 32);
    memset(prefix + 512 * (first + 1), 0xff, 512 * (CfFats + 32));
    u8 *fat = prefix + 512 * (first + 1);
    memcpy(fat, image + 512, 512);
    dword(fat, CfbFree);
    dword(fat + 4, CfbFree);
    dword(fat + last * 4, 2);
    for (unsigned i = 0; i < CfFats; i++) {
        // The inline 109 FAT slots are followed by 32 sectors with 127
        // FAT slots plus a next-sector pointer in each.
        u8 *slot = i < 109 ? prefix + 76 + 4 * i
                           : prefix + (1 + difat + (i - 109) / 127) * 512 + 4 * ((i - 109) % 127);
        dword(slot, first + i);
        dword(fat + 4 * (first + i), CfbFat);
    }
    for (unsigned i = 0; i < 32; i++) {
        dword(fat + 4 * (difat + i), CfDiFat);
        dword(prefix + (difat + 1 + i) * 512 + 508, i == 31 ? CfbEnd : difat + i + 1);
    }
    CHECK(verify_range(prefix) && cursor.bytes < 20000 && cursor.calls < 128);
    interruptAt = extent - 512;
    CHECK(!verify_range(prefix) && cursor.io);
    interruptAt = 0;
    dword(fat + 4 * (first + CfFats - 1), CfbFree);
    CHECK(!verify_range(prefix));
    dword(fat + 4 * (first + CfFats - 1), CfbFat);
    dword(fat + 4 * last, last);
    CHECK(!verify_range(prefix));
    dword(fat + 4 * last, 2);
    dword(fat + 4 * difat, CfbFree);
    CHECK(!verify_range(prefix));
    dword(fat + 4 * difat, CfDiFat);
    dword(prefix + (difat + 1) * 512 + 508, difat);
    CHECK(!verify_range(prefix));
    dword(prefix + (difat + 1) * 512 + 508, difat + 1);
    dword(prefix + 80, first);
    CHECK(!verify_range(prefix));
    dword(prefix + 80, first + 1);
    CHECK(verify_range(prefix));
    unsigned n;
    CHECK(!cf_read(&cursor, u"Z", 32, result, sizeof(result), &n));
    cursor.bytes = CfCredit;
    CHECK(!cf_get(&cursor, 0, result, 1) && cursor.limit);
}
// An all-black tree is allowed to be a linked list. Search 60 levels,
// then check that a backward edge is rejected before reaching the target.
static void skewed_tree(void) {
    make(512);
    memset(image + 512, 0xff, 512);
    memset(image + 1024, 0, 16 * 512);
    dword(image + 512, CfbFat);
    for (unsigned i = 1; i <= 16; ++i)
        dword(image + 512 + i * 4, i == 16 ? CfbEnd : i + 1);
    dword(image + 60, CfbEnd);
    dword(image + 64, 0);
    u8 *dir = image + 1024;
    directory(dir, u"Root Entry", CfbFree, CfbFree, CfbEnd, 0);
    dir[66] = 5;
    dword(dir + 76, 1);
    u16 name[2] = {0};
    for (unsigned i = 1; i <= 60; i++) {
        name[0] = 0x3040 + i;
        directory(dir + 128 * i, name, CfbFree, i == 60 ? CfbFree : i + 1, CfbEnd, 0);
    }
    extent = 18 * 512;
    u8 root[128];
    unsigned n;
    CHECK(cf_open(&cursor, range_fetch, image, root));
    CHECK(cf_read(&cursor, name, 1, result, sizeof(result), &n) && !n);
    dword(dir + 128 * 58 + 72, 23);
    CHECK(cf_open(&cursor, range_fetch, image, root));
    CHECK(!cf_read(&cursor, name, 1, result, sizeof(result), &n) && !cursor.limit);
}
static void western_strings(void) {
    MsiText t;
    const u8 word[] = {0xa9, ' ', 0xe9, 0xff};
    CHECK(!msi_decode_string(&db, word, sizeof(word), 0, &t));
    CHECK(msi_decode_string(&db, word, sizeof(word), 1252, &t));
    CHECK(msi_same(t, MSI_LITERAL("© éÿ")));
}
