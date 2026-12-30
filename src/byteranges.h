// Volatile state of this session's broker. A rename, a directory compaction,
// or a duplicate handle must not change the file/open pair. The owner is
// assigned by the channel and cannot be supplied in the guest message.
enum { RangeTry = 1, RangeExclusive = 2, RangeRelease = 4, RangeLimit = 64 };
typedef struct {
    u64 file, start, end;
    FileCursor *open;
    unsigned owner, exclusive;
} ByteRange;
static ByteRange byte_ranges[RangeLimit];
static unsigned used_ranges;

static void range_remove(unsigned i) {
    byte_ranges[i] = byte_ranges[--used_ranges];
    byte_ranges[used_ranges] = (ByteRange){0};
}
static int range_alias(unsigned owner, const Handle *closing) {
    for (unsigned i = 0; i < opens[owner]; i++) {
        const Handle *h = handles[owner] + i;
        if (h != closing && h->cursor == closing->cursor)
            return 1;
    }
    return 0;
}
static void range_close(const Handle *closing) {
    // An inherited file handle must not keep a different process's
    // locks alive after the final local handle disappears.
    for (unsigned i = used_ranges; i;) {
        const ByteRange *r = byte_ranges + --i;
        if (r->open == closing->cursor && !range_alias(r->owner, closing))
            range_remove(i);
    }
}
static int range_overlaps(const ByteRange *r, u64 file, u64 start, u64 end) {
    // A point lock intersects the strict interior of an interval.
    // Endpoint contact alone (including two points) is not an overlap.
    return r->file == file && start < r->end && r->start < end;
}
static int range_permits(unsigned owner, const Handle *h, u64 pos, u32 size, int write) {
    if (!size)
        return 1;
    for (unsigned i = 0; i < used_ranges; i++) {
        const ByteRange *r = byte_ranges + i;
        if (!range_overlaps(r, h->file->identity, pos, pos + size))
            continue;
        if (r->exclusive ? (r->owner != owner || r->open != h->cursor) : write)
            return 0;
    }
    return 1;
}
static u32 range_change(unsigned owner, Handle *h, const Message *m) {
    if (!h || !h->file || !h->cursor)
        return 6;
    if (h->file->directory || !(h->rights & 3))
        return 5;
    if (m->n != 16 || (m->a > 3 && m->a != RangeRelease))
        return 87;
    u64 start = decode(m->data, 8), size = decode(m->data + 8, 8);
    if ((start >> 63) || size > (1ul << 63) - start)
        return 87;
    u64 end = start + size, file = h->file->identity;
    unsigned exclusive = m->a & RangeExclusive;
    unsigned match = used_ranges;
    for (unsigned i = 0; i < used_ranges; i++) {
        const ByteRange *r = byte_ranges + i;
        if (r->file != file)
            continue;
        int own = r->owner == owner && r->open == h->cursor;
        if (m->a == RangeRelease) {
            if (own && r->start == start && r->end == end && (match == used_ranges || r->exclusive))
                match = i;
        } else if (range_overlaps(r, file, start, end) && (exclusive || (r->exclusive && !own)))
            return 33;
    }
    if (m->a == RangeRelease) {
        if (match == used_ranges)
            return 158;
        range_remove(match);
        return 0;
    }
    if (used_ranges == RangeLimit)
        return 167;
    byte_ranges[used_ranges++] = (ByteRange){file, start, end, h->cursor, owner, exclusive};
    return 0;
}
static void range_request(unsigned owner, Handle *h, Message *m) {
    u32 status = range_change(owner, h, m);
    // An immediate release does not post a new file notification.
    if ((!status && m->a != RangeRelease) || status == 33 || status == 158)
        h->cursor->completed = !(h->cursor->modes & FileSkipSignal);
    // The one-shot operation has no pending slot. Only the queued
    // operation can keep a waiter when immediate acquisition fails.
    if (status == 33 && !(m->a & RangeTry))
        status = 50;
    m->n = 0;
    m->value = !status;
    if (status)
        m->error = status;
}
