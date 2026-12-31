#include "../src/linux.h"
#include "../src/bytes.h"
#include "../src/encoding.h"
#include "../src/peinventory.h"
#include "../src/resourcefmt.h"
#include "../src/versionfile.h"
#include "vervolume/image.h"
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
static int read_report(unsigned n, int extended) {
    LinkInput in = {.source = data, .read = read_at, .known = known, .known_number = known_number};
    in.policy = extended;
    queries = 0;
    return link_inventory(&in, n, &report);
}
static int inspect(unsigned n) {
    return read_report(n, 0);
}
static int direct(const char *name) {
    LinkInput in = {.source = data, .read = read_at, .direct_export = name};
    return link_inventory(&in, sizeof data, &report);
}
// Two named exports use non-identity ordinal indices. The second section
// contains bytes solely for range checks. No CPU interprets this fixture.
static void check_direct_exports(unsigned machine) {
    reset();
    int x86 = machine == 0x14c;
    u8 *h = data + 64, *dirs = h + (x86 ? 120 : 136);
    u8 *table = dirs + 128, *code = table + 40, *d = data + 512;
    memset(h + 116, 0, sizeof data - (64 + 116));
    encode(h + 4, 2, machine);
    encode(h + 6, 2, 2);
    encode(h + 20, 2, x86 ? 224 : 240);
    encode(h + 22, 2, 0x2002);
    encode(h + 24, 2, x86 ? 0x10b : 0x20b);
    encode(h + 80, 4, 12288);
    encode(dirs - 4, 4, 16);
    encode(dirs, 4, 4096);
    encode(dirs + 4, 4, 96);
    encode(table + 8, 4, 256);
    encode(table + 12, 4, 4096);
    encode(table + 16, 4, 256);
    encode(table + 20, 4, 512);
    encode(table + 36, 4, 0x40000040);
    encode(code + 8, 4, 512);
    encode(code + 12, 4, 8192);
    encode(code + 16, 4, 256);
    encode(code + 20, 4, 768);
    encode(code + 36, 4, 0x60000020);
    encode(d + 16, 4, 9);
    encode(d + 20, 4, 2);
    encode(d + 24, 4, 2);
    encode(d + 28, 4, 4136);
    encode(d + 32, 4, 4144);
    encode(d + 36, 4, 4152);
    encode(d + 40, 4, 8192);
    encode(d + 44, 4, 8200);
    encode(d + 48, 4, 4160);
    encode(d + 52, 4, 4176);
    encode(d + 56, 2, 1);
    memcpy(d + 64, "Alpha", 6);
    memcpy(d + 80, "Beta", 5);
    CHECK(direct("Alpha") && direct("Beta") && !direct("alpha") && !direct("Missing"));
    encode(d + 44, 4, 4160);
    CHECK(!direct("Alpha") && direct("Beta")); // forwarder
    encode(d + 44, 4, 4300);
    CHECK(!direct("Alpha")); // data
    encode(d + 44, 4, 8448);
    CHECK(!direct("Alpha")); // virtual tail
    encode(d + 44, 4, 8193);
    CHECK(direct("Alpha") == (machine != 0xaa64));
    encode(d + 44, 4, 8192);
    encode(code + 36, 4, 0xe0000020);
    CHECK(!direct("Alpha")); // writable code
    encode(code + 36, 4, 0x60000020);
    encode(d + 52, 4, 4160);
    CHECK(!direct("Alpha")); // duplicate
    encode(d + 52, 4, 4176);
    d[80] = 'A';
    CHECK(!direct("Alpha")); // unsorted
    d[80] = 'B';
    encode(d + 58, 2, 2);
    CHECK(!direct("Alpha")); // invalid other ordinal
    encode(d + 58, 2, 0);
    encode(d + 24, 4, ~0u);
    CHECK(!direct("Alpha"));
    encode(d + 24, 4, 2);
    encode(d + 32, 4, ~0u);
    CHECK(!direct("Alpha"));
    encode(d + 32, 4, 4144);
    encode(dirs + 4, 4, 257);
    CHECK(!direct("Alpha"));
    encode(dirs + 4, 4, 96);
    CHECK(direct("Alpha"));
    encode(h + 22, 2, 2);
    CHECK(!direct("Alpha"));
}
static void check_control_metadata(void) {
    reset();
    u8 *h = data + 64, *dirs = h + 136, *d = data + 512, *config = d + 192;
    encode(dirs + 8, 8, 0);
    memset(d, 0, 512);
    encode(dirs, 4, 4096);
    encode(dirs + 4, 4, 40);
    encode(d + 16, 4, 17);
    encode(d + 20, 4, 42);
    encode(d + 24, 4, 39);
    encode(dirs + 48, 4, 4160);
    encode(dirs + 52, 4, 84);
    encode(d + 64 + 12, 4, 2);
    encode(d + 64 + 28 + 12, 4, 20);
    encode(d + 64 + 56 + 12, 4, 42);
    encode(dirs + 80, 4, 4288);
    encode(dirs + 84, 4, 320);
    encode(config, 4, 320);
    encode(config + 88, 8, ~0ull);
    encode(config + 112, 8, ~0ull);
    encode(config + 128, 8, 1);
    encode(config + 136, 8, 384);
    encode(config + 144, 4, 0x10000500);
    encode(config + 168, 8, 73);
    encode(config + 184, 8, 10);
    encode(config + 272, 8, 7);
    encode(config + 319, 1, 1);
    CHECK(inspect(sizeof data));
    const unsigned *p = report.policy;
    for (unsigned i = 0; i < LinkPolicyWords; i++)
        CHECK(!p[i]);
    CHECK(read_report(sizeof data, 1));
    CHECK(p[LinkDebugKinds] == 0x80100004 && p[LinkStructSize] == 320 &&
          p[LinkFieldsLow] == 0xa74801 && p[LinkFieldsHigh] == 132 &&
          p[LinkGuardFlags] == 0x10000500 && p[LinkTargets] == 384 && p[LinkAddressTaken] == 73 &&
          p[LinkLongJumps] == 10 && p[LinkEhTargets] == 7 && p[LinkExportBase] == 17 &&
          p[LinkExportCount] == 42 && p[LinkNamedExports] == 39);
    encode(d + 24, 4, 43);
    CHECK(!read_report(sizeof data, 1));
    encode(d + 24, 4, 39);
    encode(dirs + 52, 4, 83);
    CHECK(!read_report(sizeof data, 1));
    encode(dirs + 52, 4, 84);
    encode(config + 136, 8, 0x100000000ull);
    CHECK(!read_report(sizeof data, 1));
    encode(config + 136, 8, 384);
    encode(config, 4, 321);
    CHECK(!read_report(sizeof data, 1));
    encode(config, 4, 145);
    CHECK(!read_report(sizeof data, 1));
    encode(config, 4, 144);
    CHECK(read_report(sizeof data, 1) && !p[LinkGuardFlags] && !p[LinkAddressTaken]);
    encode(dirs + 80, 4, ~0u);
    CHECK(!read_report(sizeof data, 1) && inspect(sizeof data));
    encode(dirs + 80, 4, 4288);
    encode(dirs + 84, 4, 192);
    memset(config, 0, 320);
    encode(config, 4, 192);
    encode(config + 84, 4, 105);
    encode(config + 88, 4, 0x500);
    encode(config + 108, 4, 98);
    encode(config + 116, 4, 5);
    encode(config + 168, 4, 23);
    encode(h + 4, 2, 0x14c);
    encode(h + 20, 2, 224);
    encode(h + 24, 2, 0x10b);
    memmove(h + 116, h + 132, 132 + 40);
    CHECK(read_report(sizeof data, 1));
    CHECK(p[LinkStructSize] == 192 && p[LinkGuardFlags] == 0x500 && p[LinkTargets] == 105 &&
          p[LinkAddressTaken] == 98 && p[LinkLongJumps] == 5 && p[LinkEhTargets] == 23);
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
    unsigned window = file == 2 ? FileBytes / 2 : FileBytes;
    CHECK(!(offset % window) && bytes && bytes <= window);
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
    CHECK(!file_link_read(&f, 0, b, 1) && f.status == 5 && f.reads == 2);
    Message scratch;
    f = (FileLink){.handle = 2, .length = 24 * FileBytes + 3, .scratch = &scratch};
    CHECK(file_link_read(&f, FileBytes / 2 - 2, b, 4));
    CHECK(b[0] == 254 && b[1] == 255 && !b[2] && b[3] == 1);
    CHECK(f.reads == 2 && f.cache[0].size + f.cache[1].size == FileBytes);
    CHECK(file_link_read(&f, FileBytes / 2, b, 2) && f.reads == 2);
    // Revisit the first half-pages after following two distant RVAs,
    // including one page ending at a short EOF. No extra IPC is needed.
    for (unsigned pass = 0; pass < 3; pass++) {
        CHECK(file_link_read(&f, 7 * FileBytes, b, 1) && b[0] == 7);
        CHECK(file_link_read(&f, f.length - 3, b, 3) && b[0] == 24 && b[2] == 26);
        CHECK(file_link_read(&f, FileBytes / 2 - 2, b, 4) && b[0] == 254 && b[3] == 1);
        CHECK(f.reads == 4);
    }
    for (unsigned i = 1; f.reads < FileLinkReads; ++i)
        CHECK(file_link_read(&f, FileBytes * i, b, 1) && *b == i);
    CHECK(!file_link_read(&f, 23 * FileBytes, b, 1) && f.status == 50);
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
static u32 read_version(unsigned n, unsigned capacity, unsigned language, unsigned major) {
    LinkInput in = {.source = data, .read = read_at};
    unsigned size = ~0u;
    u8 output[164] = {0};
    CHECK(capacity <= sizeof output - 4);
    u32 status = version_file_data(&in, n, output, capacity, &size);
    CHECK(!decode(output + capacity, 4));
    if (!status) {
        CHECK(size == 160 && decode(output + 50, 2) == major);
        CHECK(decode(output + 156, 2) == language);
    } else
        CHECK(size == ~0u);
    return status;
}
static void check_version_file(void) {
    unsigned machines[] = {0x14c, 0x8664, 0xaa64};
    for (unsigned i = 0; i < 3; ++i) {
        volume_image(data, machines[i], 0x409, 31, 0);
        CHECK(!read_version(sizeof data, 160, 0x409, 31));
        CHECK(read_version(sizeof data, 159, 0, 0) == 50);
        CHECK(read_version(sizeof data - 1, 160, 0, 0) == NoResourceData);
        volume_image(data, machines[i], 0x409, 31, 1);
        CHECK(!read_version(sizeof data, 160, 0x411, 32));
        volume_image(data, machines[i], 0, 31, 1);
        CHECK(!read_version(sizeof data, 160, 0, 31));
    }
    u8 *r = data + 512;
    put32(r + 16, 9);
    CHECK(read_version(sizeof data, 160, 0, 0) == NoResourceType);
    put32(r + 16, 16);
    put32(r + 40, 2);
    CHECK(read_version(sizeof data, 160, 0, 0) == NoResourceName);
    put32(r + 40, 1);
    put16(r + 62, 0);
    CHECK(read_version(sizeof data, 160, 0, 0) == NoResourceLanguage);
    // A selected directory, entry and payload must each fit inside the
    // resource section. No partial result is returned on a short field.
    const unsigned mistakes[][2] = {{20, 0x80000000}, {44, 0x80000031}, {62, 4097},      {72, 0},
                                    {68, 0x80000050}, {68, 72},         {80, 4096 + 80}, {84, 432},
                                    {92, 1},          {80, ~0u}};
    for (unsigned i = 0; i < sizeof mistakes / sizeof mistakes[0]; i++) {
        volume_image(data, 0x8664, 0, 31, 1);
        put32(r + mistakes[i][0], mistakes[i][1]);
        CHECK(read_version(sizeof data, 160, 0, 0) == 13);
    }
}
#include "msibadge/unit.h"
void boot(void) {
    check_icon_file();
    check_version_file();
    check_layout();
    check_direct_exports(0x14c);
    check_direct_exports(0x8664);
    check_direct_exports(0xaa64);
    check_control_metadata();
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
