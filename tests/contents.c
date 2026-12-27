// Validate the compacted broker storage against independent fixed arrays.
#include "../src/linux.h"
#include "../src/bytes.h"
#include "../src/session.h"
#define CHECK(x)                                                                                   \
    do {                                                                                           \
        if (!(x))                                                                                  \
            quit(1 + __LINE__ % 253);                                                              \
    } while (0)
static u8 ref[FileCount][VolumeBytes];
static unsigned sizes[FileCount];
static u32 state = 2345346;
static unsigned next(void) {
    state = state * 1664525u + 1013904223u;
    return state >> 8;
}
static void check_table(void) {
    unsigned used = 0;
    for (unsigned i = 0; i < file_count; i++) {
        MemoryFile *f = files + i;
        unsigned id = f->name.ch[0] - 'a', len = f->length;
        CHECK(id < FileCount && sizes[id] == len);
        used += len;
        if (!len) {
            CHECK(!f->bytes);
            continue;
        }
        CHECK(f->bytes >= volume && f->bytes + len <= volume + volume_used);
        for (unsigned j = 0; j < i; j++) {
            MemoryFile *g = files + j;
            if (g->length)
                CHECK(g->bytes + g->length <= f->bytes || f->bytes + len <= g->bytes);
        }
        for (unsigned j = 0; j < len; j++)
            CHECK(f->bytes[j] == ref[id][j]);
    }
    CHECK(used == volume_used && used <= VolumeBytes);
    for (unsigned i = used; i < VolumeBytes; i++)
        CHECK(!volume[i]);
}
static void resize_suite(void) {
    file_count = FileCount;
    for (unsigned i = 0; i < FileCount; i++)
        files[i].name.ch[0] = 'a' + i;
    for (unsigned k = 0; k < 1024; k++) {
        MemoryFile *f = files + (next() % file_count);
        unsigned id = f->name.ch[0] - 'a';
        unsigned n = next() % 10517, old = sizes[id];
        int fits = n <= VolumeBytes - volume_used + old;
        CHECK(!!resize_contents(f, n) == fits);
        if (fits) {
            sizes[id] = n;
            if (n > old)
                memset(ref[id] + old, 0, n - old);
            if (n) {
                unsigned j = next() % n;
                f->bytes[j] = ref[id][j] = (u8)next();
            }
        }
        if (k % 71 == 0 && file_count > 4)
            remove_disk(files + next() % file_count);
        check_table();
    }
    while (file_count)
        remove_disk(files);
    check_table();
}
static void quota_suite(void) {
    Message a = {.op = OpenDisk, .n = 2, .data = {'a'}, .a = 3, .b = 7, .c = 1};
    object_request(0, &a);
    u64 h = a.value;
    CHECK(h == FirstFile);
    Handle *file = lookup(0, h);
    CHECK(file);
    memset(transfer_bytes, 0x6a, VolumeBytes);
    Message full = {.op = WriteLarge, .n = VolumeBytes, .value = h};
    object_request(0, &full);
    CHECK(full.value && full.n == VolumeBytes && volume_used == VolumeBytes);
    Message more = {.op = WriteDisk, .n = 1, .value = h};
    object_request(0, &more);
    CHECK(!more.value && more.error == 112 && file->cursor->offset == VolumeBytes);
    Message cp = {.op = CopyDisk, .n = 4, .a = 2, .data = {'a', 0, 'b', 0}};
    CHECK(disk_path_operation(&cp) == 112 && file_count == 1);
    Message invalid = {.op = ReadLarge, .n = VolumeBytes + 1, .value = h};
    object_request(0, &invalid);
    CHECK(!invalid.value && invalid.error == 87 && file->cursor->offset == VolumeBytes);
    invalid = (Message){.op = ReadDisk, .n = FileBytes + 1, .value = h};
    object_request(0, &invalid);
    CHECK(!invalid.value && invalid.error == 87);
    Message shrink = {.op = ResizeDisk, .a = VolumeBytes / 2, .value = h};
    object_request(0, &shrink);
    CHECK(shrink.value && file->cursor->offset == VolumeBytes);
    CHECK(!disk_path_operation(&cp) && file_count == 2 && volume_used == VolumeBytes);
    Message extend = {.op = CreateSection, .a = 4, .b = VolumeBytes / 2 + 1, .value = h};
    object_request(0, &extend);
    CHECK(!extend.value && extend.error == 112 && file->file->length == VolumeBytes / 2);
    Message cut = {.op = ResizeDisk, .a = 1, .value = h};
    object_request(0, &cut);
    CHECK(cut.value && volume_used == VolumeBytes / 2 + 1);
    files[0].bytes[0] = 0x78;
    CHECK(!disk_path_operation(&cp) && file_count == 2 && volume_used == 2);
    CHECK(files[1].bytes != files[0].bytes && files[1].bytes[0] == 0x78);
    memset(transfer_bytes, 0xa5, VolumeBytes);
    Message read = {.op = ReadLarge, .n = VolumeBytes, .value = h, .c = 1};
    object_request(0, &read);
    CHECK(read.value && read.n == 1 && transfer_bytes[0] == 0x78 && transfer_bytes[1] == 0xa5);
    release_all(0);
}
void boot(void) {
    resize_suite();
    quota_suite();
    quit(0);
}
