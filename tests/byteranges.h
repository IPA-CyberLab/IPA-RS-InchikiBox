// Exercise the broker independently of either instruction decoder.
static u32 lock_bytes(unsigned who, u64 handle, u32 operation, u64 start, u64 n) {
    Message m = {.op = ChangeByteRange, .n = 16, .value = handle, .a = operation};
    encode(m.data, 8, start);
    encode(m.data + 8, 8, n);
    object_request(who, &m);
    CHECK(!m.n && m.value == !m.error);
    return m.error;
}
static void byte_range_checks(void) {
    release_all(0);
    release_all(1);
    unsigned initial = file_count;
    CHECK(!used_ranges);
    Message open = {.op = OpenDisk, .n = 2, .a = 3, .b = 7, .c = 1, .data = {'L', 0}};
    object_request(0, &open);
    CHECK(open.value != ~0ul && !open.error);
    u64 id = open.value;
    Handle *a = lookup(0, id);
    CHECK(a && a->cursor);
    Message put = {.op = WriteDisk, .n = 4, .value = id, .data = {9, 8, 7, 6}};
    object_request(0, &put);
    CHECK(put.value && put.n == 4);
    u32 rev = a->file->revision;
    enum { X = RangeExclusive | RangeTry, S = RangeTry, U = RangeRelease };
    CHECK(lock_bytes(1, id, X, 0, 1) == 6);
    CHECK(lock_bytes(0, id, 8, 1, 1) == 87);
    CHECK(lock_bytes(0, id, X, ~0ul, 2) == 87);
    CHECK(lock_bytes(0, id, X, 7, ~0ul) == 87);
    Message short_request = {.op = ChangeByteRange, .n = 8, .value = id, .a = X};
    object_request(0, &short_request);
    CHECK(short_request.error == 87 && !short_request.n && !short_request.value && !used_ranges);

    unsigned slot = free_slot(1, OpenCount);
    CHECK(slot < OpenCount);
    Handle *b = handles[1] + slot;
    share_handle(b, a, 0);
    u64 other = issue_handle(1, slot);
    CHECK(b->cursor == a->cursor && lookup(1, other) == b);
    CHECK(!lock_bytes(0, id, X, 1, 2));
    CHECK(!lock_bytes(0, id, S, 1, 2));
    CHECK(lock_bytes(1, other, S, 1, 2) == 33);
    CHECK(lock_bytes(1, other, U, 1, 2) == 158);
    Message read = {.op = ReadAtDisk, .n = 2, .c = 1, .value = other};
    object_request(1, &read);
    CHECK(read.error == 33 && !read.n && !read.value && b->cursor->offset == 4);
    CHECK(!lock_bytes(0, id, U, 1, 2));
    read = (Message){.op = ReadAtDisk, .n = 2, .c = 1, .value = other};
    object_request(1, &read);
    CHECK(read.value && read.n == 2 && read.data[0] == 9 && read.data[1] == 8 &&
          a->cursor->offset == 2);
    put = (Message){.op = WriteDisk, .n = 4, .value = id};
    object_request(0, &put);
    CHECK(put.error == 33 && !put.value && !put.n && a->cursor->offset == 2);
    CHECK(a->file->revision == rev && a->file->length == 4 && a->file->bytes[2] == 7);
    CHECK(!lock_bytes(0, id, U, 1, 2) && !used_ranges);
    // The final byte of the signed offset space is representable.
    CHECK(!lock_bytes(0, id, X, (1ul << 63) - 1, 1));
    CHECK(lock_bytes(1, other, X, (1ul << 63) - 1, 1) == 33);
    for (unsigned i = 1; i < RangeLimit; i++)
        CHECK(!lock_bytes(0, id, X, i, 1));
    CHECK(used_ranges == RangeLimit);
    CHECK(lock_bytes(0, id, X, RangeLimit, 1) == 167);
    CHECK(!lock_bytes(0, id, U, 1, 1) && !lock_bytes(1, other, X, 1, 1));
    release_all(0);
    CHECK(used_ranges == 1 && b->cursor->refs == 1);
    CHECK(!lock_bytes(1, other, X, 2, 1));
    release_all(1);
    CHECK(!used_ranges);
    Message remove = {.op = DeleteDisk, .n = 2, .data = {'L', 0}};
    object_request(0, &remove);
    CHECK(remove.value && !remove.error && file_count == initial);
}
