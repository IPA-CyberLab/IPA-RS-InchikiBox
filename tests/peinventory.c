#include "../src/linux.h"
#include "../src/bytes.h"
#include "../src/encoding.h"
#include "../src/peinventory.h"
static _Noreturn void fail(const char *s, u64 value) {
    (void)s;
    quit(value);
}
#define CHECK(cond)                                                                                \
    do {                                                                                           \
        if (!(cond))                                                                               \
            fail("PE declarations line ", __LINE__);                                               \
    } while (0)
static u8 data[1024];
static unsigned queries;
static int known(const char *module, const char *name) {
    CHECK(module[0] == 'a' && module[1] == '.' && name[0] == 'X' && !name[1]);
    queries++;
    return 1;
}
static int read_at(void *p, unsigned pos, void *dest, unsigned n) {
    CHECK(p == data && pos <= sizeof data && n <= sizeof data - pos);
    memcpy(dest, data + pos, n);
    return 1;
}
static void reset(void) {
    memset(data, 0, sizeof data);
    encode(data, 2, 0x5a4d);
    encode(data + 60, 4, 64);
    u8 *h = data + 64;
    encode(h, 4, 0x4550);
    encode(h + 4, 2, 0xaa64);
    encode(h + 6, 2, 1);
    encode(h + 20, 2, 240);
    encode(h + 24, 2, 0x20b);
    encode(h + 80, 4, 0x2000);
    encode(h + 84, 4, 512);
    encode(h + 132, 4, 16);
    encode(h + 144, 4, 4096);
    encode(h + 148, 4, 40);
    h += 264;
    encode(h + 8, 4, 512);
    encode(h + 12, 4, 4096);
    encode(h + 16, 4, 512);
    encode(h + 20, 4, 512);
    h = data + 512;
    encode(h, 4, 4160);
    encode(h + 12, 4, 4200);
    encode(h + 16, 4, 4224);
    encode(h + 64, 8, 4256);
    encode(h + 72, 8, 0x8000000000000001ull);
    memcpy(h + 104, "A.dll", 6);
    memcpy(h + 162, "X", 2);
}
static int known_number(const char *module, unsigned number) {
    return module[0] == 'a' && number == 17;
}
static LinkInventory report;
static int inspect(unsigned n) {
    LinkInput in = {.source = data, .read = read_at, .known = known, .known_number = known_number};
    queries = 0;
    return link_inventory(&in, n, &report);
}
// Exercise the real bounded reader with non-adjacent pages. The recurrent
// thunk/name pattern must fit the existing IPC allowance.
#include "../src/quota.h"
enum { FileBytes = 4096 };
typedef struct {
    u8 data[FileBytes];
} Message;
static unsigned reads;
static u32 binary_read(Message *m, u64 file, u32 offset, unsigned bytes) {
    CHECK(!(offset % FileBytes) && bytes && bytes <= FileBytes);
    reads++;
    if (!file)
        return 5;
    for (unsigned i = 0; i < bytes; i++)
        m->data[i] = (u8)(offset / FileBytes + i);
    return 0;
}
#include "../src/filelink.h"
static void check_file_reads(void) {
    FileLink f = {.handle = 1, .length = 24 * FileBytes + 3};
    u8 b[4];
    for (unsigned i = 0; i < 64; i++) {
        CHECK(file_link_read(&f, i, b, 1) && *b == i);
        CHECK(file_link_read(&f, FileBytes * 7 + i, b, 1) && *b == 7 + i);
    }
    CHECK(reads == 2);
    CHECK(file_link_read(&f, FileBytes - 2, b, 4));
    CHECK(b[0] == 254 && b[1] == 255 && b[2] == 1 && b[3] == 2);
    CHECK(file_link_read(&f, f.length - 3, b, 3) && b[0] == 24 && b[2] == 26);
    CHECK(!file_link_read(&f, f.length - 3, b, 4));
    CHECK(!file_link_read(&f, ~0u, b, 1));
    for (unsigned i = 2; f.reads < FileLinkReads; i++)
        CHECK(file_link_read(&f, FileBytes * i, b, 1) && *b == i);
    CHECK(!file_link_read(&f, 23 * FileBytes, b, 1) && f.status == 50);
    CHECK(reads == FileLinkReads);
    f = (FileLink){.length = FileBytes};
    CHECK(!file_link_read(&f, 0, b, 1) && f.status == 5);
}
static void check_layout(void) {
    reset();
    u8 *h = data + 64, *dir = h + 136, *table = data + 512;
    CHECK(inspect(sizeof data));
    const unsigned *p = report.layout;
    CHECK(p[LinkMagic] == 0x20b && p[LinkDirs] == 2 && p[LinkImportSize] == 40 &&
          p[LinkIatSize] == 0 && p[LinkDense] == 0x2000 &&
          p[LinkImportFlags] == (LinkIatOrder | LinkIatLength));
    encode(h + 56, 4, 4096);
    encode(h + 60, 4, 512);
    encode(h + 92, 2, 3);
    encode(h + 94, 2, 0x4160);
    encode(dir + 12 * 8, 4, 4224);
    encode(dir + 12 * 8 + 4, 4, 24);
    encode(dir + 3 * 8 + 4, 4, 96);
    encode(dir + 5 * 8 + 4, 4, 128);
    encode(dir + 6 * 8 + 4, 4, 28);
    encode(dir + 9 * 8 + 4, 4, 40);
    encode(dir + 10 * 8 + 4, 4, 320);
    CHECK(inspect(sizeof data));
    CHECK(p[LinkSectionAlign] == 4096 && p[LinkFileAlign] == 512 && p[LinkSubsystem] == 3 &&
          p[LinkDllFlags] == 0x4160 && p[LinkDirs] == 0x166a && p[LinkIatSize] == 24 &&
          !p[LinkImportFlags] && p[LinkExceptionSize] == 96 && p[LinkRelocSize] == 128 &&
          p[LinkDebugSize] == 28 && p[LinkTlsSize] == 40 && p[LinkConfigSize] == 320);
    encode(table + 4, 4, 1);
    CHECK(inspect(sizeof data) && p[LinkImportFlags] == LinkBound);
    encode(table + 4, 4, 0);
    encode(table, 4, 0);
    memcpy(table + 128, table + 64, 24);
    CHECK(inspect(sizeof data) && p[LinkImportFlags] == LinkNoLookup);
    encode(dir + 12 * 8, 4, ~0u);
    CHECK(inspect(sizeof data) && p[LinkImportFlags] == (LinkNoLookup | LinkIatOrder));
    reset();
    encode(h + 80, 4, 0x60000);
    encode(h + 264 + 8, 4, 0x5f000);
    encode(h + 264 + 36, 4, 0xc0000040);
    CHECK(inspect(sizeof data) && p[LinkZero] == 0x40000 && p[LinkDense] == 0x20000);
    encode(h + 264 + 36, 4, 0xe0000040);
    CHECK(!inspect(sizeof data)); // executable import storage remains forbidden
    encode(dir + 8, 8, 0);
    CHECK(inspect(sizeof data) && !p[LinkZero] && p[LinkDense] == 0x60000);
    encode(h + 264 + 36, 4, 0x40000040);
    CHECK(inspect(sizeof data) && !p[LinkZero]);
}
void boot(void) {
    check_layout();
    check_file_reads();
    reset();
    CHECK(inspect(sizeof data) && report.descriptors == 1 && report.sections == 1 &&
          report.symbols == 2 && report.missing == 1 && report.ordinal == 1 && queries == 1 &&
          report.used == 9 && report.names[6] == '#' && report.names[7] == '1' &&
          report.names[8] == '\n');
    for (unsigned i = 0; i < sizeof data; i++)
        CHECK(!inspect(i));
    u8 *meta = data + 64, *sect = meta + 264, *table = data + 512;
    encode(table + 72, 8, 0x8000000000000011ull);
    CHECK(inspect(sizeof data) && report.symbols == 2 && report.ordinal == 1 && !report.missing &&
          !report.used && queries == 1);
    encode(table + 72, 8, 0x8000000000000000ull);
    CHECK(!inspect(sizeof data));
    encode(table + 72, 8, 0x8000000000010011ull);
    CHECK(!inspect(sizeof data));
    reset();
    for (unsigned i = 0; i < 2; i++) {
        encode(meta + 4, 2, i ? 0xa641 : 0xa64e);
        CHECK(!inspect(sizeof data));
    }
    reset();
    encode(meta + 4, 2, 0x14c);
    CHECK(!inspect(sizeof data)); // x86 cannot have a PE32+ header
    encode(meta + 20, 2, 224);
    encode(meta + 24, 2, 0x10b);
    memmove(meta + 116, meta + 132, 132 + 40);
    encode(table + 68, 4, 0x80000001u);
    encode(table + 72, 8, 0);
    CHECK(inspect(sizeof data) && report.machine == 0x14c && queries == 1 && report.symbols == 2 &&
          report.ordinal == 1 && report.missing == 1);
    CHECK(report.layout[LinkMagic] == 0x10b && report.layout[LinkDirs] == 2 &&
          report.layout[LinkImportSize] == 40);
    encode(meta + 120 + 14 * 8, 4, 4096);
    CHECK(!inspect(sizeof data));
    encode(meta + 120 + 14 * 8, 4, 0);
    encode(table + 68, 4, 0x80010001u);
    CHECK(!inspect(sizeof data));
    reset();
    encode(meta + 4, 2, 0x8664);
    CHECK(inspect(sizeof data) && report.machine == 0x8664);
    encode(meta + 6, 2, 2);
    memcpy(sect + 40, sect, 40);
    CHECK(!inspect(sizeof data));
    encode(meta + 80, 4, 0x3000);
    encode(sect + 52, 4, 8192);
    CHECK(!inspect(sizeof data)); // disjoint virtual addresses but aliased raw storage
    reset();
    encode(sect + 36, 4, 0x20000000);
    CHECK(!inspect(sizeof data));
    reset();
    encode(table + 64, 8, 0x8000000000010001ull);
    CHECK(!inspect(sizeof data));
    reset();
    encode(table + 64, 8, 0x1000010a0ull);
    CHECK(!inspect(sizeof data));
    reset();
    encode(table + 64, 8, 4606);
    CHECK(!inspect(sizeof data));
    reset();
    table[108] = '\n';
    CHECK(!inspect(sizeof data) && !queries);
    reset();
    table[162] = '/';
    CHECK(!inspect(sizeof data) && !queries);
    reset();
    table[24] = 1;
    CHECK(!inspect(sizeof data));
    reset();
    encode(table, 4, 0xfffffff8u);
    CHECK(!inspect(sizeof data));
    reset();
    encode(meta + 148, 4, 39);
    CHECK(!inspect(sizeof data));
    reset();
    encode(sect + 20, 4, 0xfffffff0u);
    CHECK(!inspect(sizeof data));
    quit(0);
}
