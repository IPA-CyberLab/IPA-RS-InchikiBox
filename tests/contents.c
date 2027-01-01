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
    u32 previous_revision = files[1].revision;
    u64 destination = files[1].identity;
    CHECK(!disk_path_operation(&cp) && file_count == 2 && volume_used == 2);
    CHECK(files[1].bytes != files[0].bytes && files[1].bytes[0] == 0x78);
    CHECK(files[1].identity == destination && files[1].revision == previous_revision + 1);
    previous_revision = files[1].revision;
    CHECK(!disk_path_operation(&cp) && files[1].revision == previous_revision + 1);
    memset(transfer_bytes, 0xa5, VolumeBytes);
    Message read = {.op = ReadLarge, .n = VolumeBytes, .value = h, .c = 1};
    object_request(0, &read);
    CHECK(read.value && read.n == 1 && transfer_bytes[0] == 0x78 && transfer_bytes[1] == 0xa5);
    release_all(0);
}
static Message disk_size(unsigned owner, u64 handle, unsigned op, u64 size) {
    Message m = {.op = op, .a = size, .b = size >> 32, .value = handle};
    object_request(owner, &m);
    return m;
}
static void reservation_suite(void) {
    while (file_count)
        remove_disk(files);
    Message create = {.op = OpenDisk, .n = 2, .data = {'p'}, .a = 3, .b = 7, .c = 1};
    object_request(0, &create);
    u64 h = create.value;
    Handle *writer = lookup(0, h);
    CHECK(writer && writer->file && writer->cursor);
    MemoryFile *f = writer->file;
    Message peer = {.op = OpenDisk, .n = 2, .data = {'p'}, .a = 1, .b = 7, .c = 3};
    object_request(1, &peer);
    CHECK(lookup(1, peer.value) && lookup(1, peer.value)->file == f);
    CHECK(disk_size(1, peer.value, AllocateDisk, 10).error == 5);
    CHECK(disk_size(0, h, AllocateDisk, 1ull << 63).error == 87);
    CHECK(disk_size(0, h, AllocateDisk, 1ull << 32).error == 112);
    CHECK(!f->reservation && !volume_used && !committed_except(0));
    CHECK(disk_size(0, h, AllocateDisk, VolumeBytes).value);
    CHECK(!volume_used && committed_except(0) == VolumeBytes && !f->length && !f->bytes);
    Message read = {.op = ReadDisk, .n = 7, .value = peer.value};
    object_request(1, &read);
    CHECK(read.value && !read.n && !writer->cursor->offset);
    Message b = {.op = OpenDisk, .n = 2, .data = {'q'}, .a = 3, .b = 7, .c = 1};
    object_request(0, &b);
    CHECK(lookup(0, b.value));
    CHECK(disk_size(0, b.value, AllocateDisk, ClusterBytes).error == 112);
    CHECK(disk_size(0, b.value, ResizeDisk, 1).error == 112);
    Message put = {.op = WriteDisk, .n = 3, .value = h, .data = {7, 8, 9}};
    object_request(0, &put);
    CHECK(put.value && put.n == 3 && writer->cursor->offset == 3 && volume_used == 3);
    CHECK(committed_except(0) == VolumeBytes);
    Message cp = {.op = CopyDisk, .n = 4, .a = 2, .data = {'p', 0, 'c', 0}};
    CHECK(disk_path_operation(&cp) == 112 && file_count == 2);
    CHECK(disk_size(0, h, AllocateDisk, ClusterBytes).value);
    CHECK(!disk_path_operation(&cp) && file_count == 3 && !files[2].reservation);
    CHECK(files[2].bytes[2] == 9 && committed_except(0) == ClusterBytes + 3);
    // The failed request must not alter file position, data or reservation.
    CHECK(disk_size(0, h, AllocateDisk, VolumeBytes).error == 112);
    CHECK(writer->cursor->offset == 3 && f->length == 3 && f->bytes[2] == 9);
    CHECK(committed_except(0) == ClusterBytes + 3);
    CHECK(disk_size(0, h, AllocateDisk, 1).value);
    CHECK(f->length == 3 && f->bytes[2] == 9 && writer->cursor->offset == 3);
    CHECK(disk_size(0, h, ResizeDisk, 1).value);
    CHECK(f->length == 1 && f->bytes[0] == 7 && writer->cursor->offset == 3);
    CHECK(disk_size(0, h, ResizeDisk, 3).value);
    CHECK(f->bytes[0] == 7 && !f->bytes[1] && !f->bytes[2]);
    // Requesting one byte on a nonresident stream cuts it back to
    // one cluster. Both handles retain their independent positions.
    CHECK(disk_size(0, h, ResizeDisk, 5000).value);
    CHECK(disk_size(0, h, SeekDisk, 5000).value);
    CHECK(disk_size(1, peer.value, SeekDisk, 4837).value);
    f->bytes[ClusterBytes - 1] = 53;
    f->bytes[ClusterBytes] = 54;
    CHECK(disk_size(0, h, AllocateDisk, 1).value);
    CHECK(f->length == ClusterBytes && f->bytes[ClusterBytes - 1] == 53);
    CHECK(writer->cursor->offset == 5000 && lookup(1, peer.value)->cursor->offset == 4837);
    CHECK(disk_size(0, h, ResizeDisk, 5000).value && !f->bytes[ClusterBytes]);
    CHECK(disk_size(0, h, AllocateDisk, 0).value && !f->length && !f->reservation);
    CHECK(disk_size(0, h, ResizeDisk, 3).value);
    CHECK(!f->bytes[0] && !f->bytes[1] && !f->bytes[2]);
    CHECK(disk_size(0, h, AllocateDisk, 2 * ClusterBytes).value);
    release_all(0);
    CHECK(f->reservation == 2 * ClusterBytes && committed_except(0) == 2 * ClusterBytes + 3);
    release_all(1);
    CHECK(!f->reservation && committed_except(0) == volume_used && volume_used == 6);
    while (file_count)
        remove_disk(files);
    CHECK(!volume_used);
}
static Message start_copy_test(unsigned owner, int replace) {
    Message m = {.op = StartCopyDisk, .a = 2, .b = !replace, .data = {'s', 0, 'd', 0}, .n = 4};
    object_request(owner, &m);
    return m;
}
static Message send_copy_test(unsigned owner, const Message *start, unsigned command) {
    Message m = {.op = StepCopyDisk, .value = start->a, .a = start->b, .b = command};
    object_request(owner, &m);
    return m;
}
static void progress_suite(void) {
    CHECK(!file_count && !volume_used);
    Message create = {.op = OpenDisk, .a = 3, .b = 7, .c = 1, .n = 2, .data = {'s'}};
    object_request(0, &create);
    Handle *writer = lookup(0, create.value);
    CHECK(writer && resize_contents(writer->file, 2 * FileBytes + 1));
    for (unsigned i = 0; i < writer->file->length; i++)
        writer->file->bytes[i] = i * 37 + 73;
    Message denied = start_copy_test(1, 0);
    CHECK(denied.error == 32 && denied.c == 1 && !denied.a && !denied.b && file_count == 1);
    release(writer);
    Message start = start_copy_test(0, 0);
    CHECK(start.value && start.c == 2 * FileBytes + 1 && file_count == 2);
    CHECK(files[1].length == start.c && !lookup(0, start.b)->cursor->offset);
    CHECK(send_copy_test(1, &start, CopyNext).error == 6 && files[1].length == start.c);
    CHECK(start_copy_test(1, 1).error == 32 && files[1].length == start.c);
    for (unsigned i = 0; i < start.c; ++i)
        CHECK(!files[1].bytes[i]);
    CHECK(send_copy_test(0, &start, CopyNext).c == FileBytes);
    CHECK(send_copy_test(0, &start, CopyStop).value);
    CHECK(files[1].length == start.c && !disk_open(&files[0]) && !disk_open(&files[1]));
    for (unsigned i = 0; i < FileBytes; i++)
        CHECK(files[0].bytes[i] == files[1].bytes[i]);
    CHECK(volume_used == 2 * start.c);
    for (unsigned i = FileBytes; i < start.c; ++i)
        CHECK(!files[1].bytes[i]);
    CHECK(send_copy_test(0, &start, CopyCancel).error == 6 && file_count == 2);
    u64 id = files[1].identity;
    Message cancelled = {.op = StartCopyDisk, .a = 2, .b = 2, .data = {'s', 0, 'd', 0}, .n = 4};
    object_request(0, &cancelled);
    CHECK(cancelled.error == 1235 && cancelled.c == 2 && files[1].identity == id &&
          files[1].length == start.c && !disk_open(files + 1));
    denied = start_copy_test(0, 0);
    CHECK(denied.error == 80 && denied.c == 2 && denied.a == 2 * FileBytes + 1 && !denied.b);
    CHECK(!disk_open(files) && files[1].identity == id && files[1].length == start.c);
    // Source sharing wins even if the target already exists. No unissued
    // slot, handle tag or source length may escape the denied open.
    Message hold = {.op = OpenDisk, .a = 1, .b = 0, .c = 3, .n = 2, .data = {'s'}};
    object_request(1, &hold);
    CHECK(lookup(1, hold.value));
    unsigned before = opens[0];
    denied = start_copy_test(0, 0);
    CHECK(denied.error == 32 && denied.c == 1 && !denied.a && !denied.b && opens[0] == before);
    release(lookup(1, hold.value));
    start = start_copy_test(0, 1);
    CHECK(start.value && files[1].length == start.c && files[1].identity == id);
    for (unsigned i = 0; i < start.c; ++i)
        CHECK(!files[1].bytes[i]);
    CHECK(send_copy_test(0, &start, CopyNext).c == FileBytes);
    CHECK(send_copy_test(0, &start, CopyCancel).value && file_count == 1 &&
          volume_used == 2 * FileBytes + 1);
    start = start_copy_test(0, 0);
    CHECK(start.value && send_copy_test(0, &start, CopyFinish).error == 87);
    CHECK(files[1].length == start.c && !disk_open(&files[0]) && !disk_open(&files[1]));
    start = start_copy_test(1, 1);
    CHECK(start.value);
    release(lookup(1, start.a));
    CHECK(send_copy_test(1, &start, CopyNext).error == 6 && !disk_open(&files[1]));
    start = start_copy_test(0, 1);
    CHECK(start.value && send_copy_test(0, &start, CopyNext).c == FileBytes);
    Message change = {.op = WriteDisk, .value = start.b, .n = 1, .data = {0x31}};
    object_request(0, &change);
    CHECK(change.value && send_copy_test(0, &start, CopyNext).error == 32);
    CHECK(files[1].length == start.c && files[1].bytes[FileBytes] == 0x31);
    start = start_copy_test(0, 1);
    CHECK(start.value);
    CHECK(send_copy_test(0, &start, CopyNext).c == FileBytes);
    CHECK(send_copy_test(0, &start, CopyNext).c == 2 * FileBytes);
    CHECK(send_copy_test(0, &start, CopyNext).c == 2 * FileBytes + 1);
    CHECK(send_copy_test(0, &start, CopyFinish).value);
    CHECK(files[1].length == files[0].length);
    for (unsigned i = 0; i < files[0].length; i++)
        CHECK(files[0].bytes[i] == files[1].bytes[i]);
    CHECK(resize_contents(&files[0], 0));
    start = start_copy_test(0, 1);
    CHECK(start.value && start.c == 0 && send_copy_test(0, &start, CopyFinish).value);
    CHECK(!files[1].length && !volume_used);
    files[0].acl.control = FileDaclPresent | FileDaclProtected;
    files[1].acl.control = FileDaclPresent;
    Message options = {.op = StartCopyDisk, .a = 2, .c = 2, .data = {'s', 0, 'd', 0}, .n = 4};
    start = options;
    object_request(0, &start);
    CHECK(start.error == 87 && !disk_open(&files[0]) && !disk_open(&files[1]));
    start = options;
    start.c = 1;
    object_request(0, &start);
    CHECK(start.value && send_copy_test(0, &start, CopyFinish).value);
    CHECK(files[1].acl.control == FileDaclPresent);
    start = start_copy_test(0, 1);
    CHECK(start.value && send_copy_test(0, &start, CopyFinish).value);
    CHECK(files[1].acl.control == (FileDaclPresent | FileDaclProtected));
    CHECK(resize_contents(&files[0], VolumeBytes / 2 + 1));
    CHECK(start_copy_test(0, 1).error == 112 && !files[1].length);
    release_all(0);
    release_all(1);
    while (file_count)
        remove_disk(files);
    CHECK(!volume_used);
}
static void retirement_suite(void) {
    CHECK(!file_count && !deleting_cursors);
    Message options = {
        .op = OpenDisk, .a = 3, .b = 7, .c = 1 | OpenDeleteOnClose, .n = 2, .data = {'t'}};
    Message attempt = options;
    object_request(0, &attempt);
    CHECK(attempt.error == 87 && !file_count && !deleting_cursors);
    options.a |= FileDelete;
    attempt = options;
    attempt.c |= CreateReadOnly;
    object_request(0, &attempt);
    CHECK(attempt.error == 87 && !file_count && !deleting_cursors);
    object_request(0, &options);
    Handle *owner = lookup(0, options.value);
    CHECK(owner && owner->file && delete_armed(owner->file) && deleting_cursors == 1);
    CHECK(resize_contents(owner->file, 19));
    Message open = {.op = OpenDisk, .a = 1, .b = 7, .c = 3, .n = 2, .data = {'t'}};
    Message peer = open;
    object_request(1, &peer);
    Handle *other = lookup(1, peer.value);
    CHECK(other && other->file == owner->file && other->cursor != owner->cursor);
    Message map = {.op = CreateSection, .a = 2, .b = 19, .value = peer.value};
    object_request(1, &map);
    CHECK(map.error == 5 && !mapped_file(owner->file, 0));
    Message copy = {.op = CopyHandle, .value = options.value, .c = CopyRights};
    object_request(0, &copy);
    CHECK(copy.error == 50 && owner->cursor->refs == 1);
    copy = (Message){.op = CopyHandle, .value = options.value};
    object_request(0, &copy);
    CHECK(lookup(0, copy.value) && owner->cursor->refs == 2);
    release(owner);
    CHECK(delete_armed(other->file) && !other->file->pending && deleting_cursors == 1);
    // A process teardown closes its remaining duplicate, keeping the
    // peer's independent reference usable until the peer exits too.
    release_all(0);
    CHECK(!deleting_cursors && other->file->pending == DeleteOnClose && other->file->length == 19);
    attempt = open;
    object_request(0, &attempt);
    CHECK(attempt.error == 5 && file_count == 1);
    release_all(1);
    CHECK(!file_count && !volume_used && !deleting_cursors);
}
static u32 disposition(unsigned owner, u64 id, u32 flags) {
    Message m = {.op = MarkDeletion, .value = id, .b = 1, .a = flags};
    object_request(owner, &m);
    return m.error;
}
static void close_mode_suite(void) {
    Message base = {.op = OpenDisk, .a = FileDelete | 3, .b = 7, .c = 1, .n = 2, .data = {'c'}};
    Message opened = base, peer = base;
    opened.c |= OpenDeleteOnClose;
    peer.a = 1;
    peer.c = 3;
    object_request(0, &opened);
    object_request(1, &peer);
    Handle *a = lookup(0, opened.value), *b = lookup(1, peer.value);
    CHECK(a && b && a->file == b->file && resize_contents(a->file, 37));
    CHECK(disposition(1, peer.value, 11) == 5 && a->cursor->delete_on_close == RetireOnClose);
    Message copy = {.op = CopyHandle, .value = opened.value};
    object_request(0, &copy);
    CHECK(lookup(0, copy.value) && !disposition(0, copy.value, 11));
    CHECK(a->cursor->delete_on_close == UnlinkOnClose && !b->cursor->delete_on_close);
    CHECK(!disposition(0, opened.value, 9) && a->cursor->delete_on_close == RetireOnClose);
    CHECK(!disposition(0, opened.value, 11) && disposition(0, copy.value, 41) == 50);
    release(a);
    CHECK(!b->file->pending && delete_armed(b->file) && deleting_cursors == 1);
    // Simulate process exit while a peer holds the old generation.
    release_all(0);
    CHECK(b->file->pending == DetachedStream && !deleting_cursors && volume_used == 37);
    object_request(0, &base);
    a = lookup(0, base.value);
    CHECK(a && a->file != b->file && file_count == 2 && !a->cursor->delete_on_close);
    CHECK(disposition(0, base.value, 11) == 50 && !a->file->pending);
    release_all(1);
    CHECK(file_count == 1 && !volume_used && a->file == files);
    release_all(0);
    remove_disk(files);
    CHECK(!file_count && !deleting_cursors);
}
static void cancel_close_suite(void) {
    Message base = {.op = OpenDisk,
                    .a = FileDelete | 3,
                    .b = 7,
                    .c = 1 | OpenDeleteOnClose,
                    .n = 2,
                    .data = {'k'}};
    Message first = base, second = base;
    second.c = 3 | OpenDeleteOnClose;
    object_request(0, &first);
    object_request(1, &second);
    Handle *a = lookup(0, first.value), *b = lookup(1, second.value);
    CHECK(a && b && deleting_cursors == 2 && a->cursor != b->cursor);
    Message copy = {.op = CopyHandle, .value = first.value};
    object_request(0, &copy);
    CHECK(lookup(0, copy.value) && !disposition(0, first.value, 11));
    CHECK(!disposition(0, copy.value, 8) && !a->cursor->delete_on_close);
    CHECK(deleting_cursors == 1 && delete_armed(a->file));
    CHECK(!disposition(0, first.value, 8) && deleting_cursors == 1);
    release_all(0);
    CHECK(b->cursor->delete_on_close == RetireOnClose && !b->file->pending);
    state_dirty = 0;
    CHECK(!disposition(1, second.value, 10) && state_dirty && !deleting_cursors);
    CHECK(!delete_armed(b->file) && !b->file->pending);
    release_all(1);
    CHECK(file_count == 1 && !deleting_cursors);
    remove_disk(files);
}
static void unlink_suite(void) {
    Message base = {.op = OpenDisk, .a = FileDelete | 3, .b = 7, .c = 1, .n = 2, .data = {'x'}};
    Message opened = base;
    opened.c |= CreateReadOnly;
    object_request(0, &opened);
    Handle *a = lookup(0, opened.value);
    CHECK(a && a->file && file_flags(a->file) == 33);
    CHECK(disposition(0, opened.value, 17) == CannotDelete && !a->file->pending);
    CHECK(!disposition(0, opened.value, 8) && !deleting_cursors);
    CHECK(disposition(0, opened.value, 9) == 50 && disposition(0, opened.value, 32) == 50);
    CHECK(!a->file->pending && !a->file->unlink_cursor);
    release(a);
    remove_disk(files);
    opened = base;
    opened.a |= WriteMetadata;
    object_request(0, &opened);
    a = lookup(0, opened.value);
    CHECK(a && resize_contents(a->file, 87));
    Message peer = base;
    peer.c = 3;
    object_request(1, &peer);
    Handle *b = lookup(1, peer.value);
    CHECK(b && a->file == b->file);
    CHECK(!disposition(0, opened.value, 3) && a->file->unlink_cursor);
    CHECK(!disposition(1, peer.value, 0) && !a->file->unlink_cursor && !a->file->pending);
    CHECK(!disposition(0, opened.value, 7));
    release_all(0);
    CHECK(b->file->pending == DetachedStream && !b->file->unlink_cursor);
    CHECK(disposition(1, peer.value, 0) == 5 && volume_used == 87);
    u64 id = b->file->identity;
    object_request(0, &base);
    a = lookup(0, base.value);
    CHECK(a && a->file->identity != id && a->file != b->file && file_count == 2);
    CHECK(resize_contents(a->file, 41) && volume_used == 128);
    release_all(1);
    CHECK(a->file == files && a->file->length == 41 && file_count == 1 && volume_used == 41);
    release_all(0);
    remove_disk(files);
    CHECK(!file_count && !volume_used);
}
void boot(void) {
    resize_suite();
    quota_suite();
    reservation_suite();
    progress_suite();
    retirement_suite();
    close_mode_suite();
    cancel_close_suite();
    unlink_suite();
    quit(0);
}
