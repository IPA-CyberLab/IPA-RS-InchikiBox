// An explicit extension of a scoped, locked session volume. Only the
// broker knows the file descriptor. Pages are written exactly once before
// a generation can refer to them. Invalid or abandoned pages are invisible.
enum {
    ArchivePage = VolumeBytes,
    ArchiveBatch = 16,
    ArchiveBurst = 4,
    ArchiveChunk = ArchiveBurst * ArchivePage,
    ArchiveRow = ArchivePage + 4,
    ArchiveReads = (64 * 1024 * 1024) / ArchivePage
};
static unsigned archive_capacity, archive_used, archive_visits;
_Static_assert(ArchiveBatch % ArchiveBurst == 0, "whole archive frames");
static u8 *archive_pending, *install_page;
// Each allocation receives whole wire packets. Keep the deadline credit
// interval fixed at ArchiveBatch even if the broker flushes more often.
static unsigned archive_rows = ArchiveBatch;
static unsigned archive_option(const char *s) {
    if (!s || *s < '1' || *s > '9')
        return 0;
    unsigned mib = 0;
    while (*s) {
        if (*s < '0' || *s > '9' || mib > 51)
            return 0;
        mib = 10 * mib + *s++ - '0';
    }
    return mib >= 4 && mib <= 512 && !(mib & (mib - 1)) ? mib * 1024 * 1024 : 0;
}
// Start with the rest of the current packet. This permits a single
// partial page shared by the final CAB member and the raw MSI cache.
static unsigned archive_cache_step(unsigned pos, unsigned total) {
    if (pos >= total)
        return 0;
    unsigned n = ArchiveChunk - pos % ArchiveChunk;
    return n < total - pos ? n : total - pos;
}
static unsigned archive_size(void) {
    return archive_capacity / ArchivePage * ArchiveRow;
}
// Per-page CRC-32 for torn writes, flips and index mix-ups, not authentication.
// Include the volume serial and position. A table is generated locally once.
static u32 archive_crc(unsigned index, const u8 *p) {
    static u32 table[4][256];
    if (!table[0][1]) {
        for (unsigned i = 0; i < 256; i++) {
            u32 x = i;
            for (unsigned row = 0; row < 4; row++) {
                for (unsigned bit = 0; bit < 8; bit++)
                    x = (x >> 1) ^ ((0u - (x & 1)) & 0xedb88320u);
                table[row][i] = x;
            }
        }
    }
    u32 x = ~(index ^ (u32)volume_serial ^ (u32)(volume_serial >> 32));
    for (unsigned i = 0; i < ArchivePage; i += 4) {
        x ^= decode(p + i, 4);
        x = table[3][x & 255] ^ table[2][(x >> 8) & 255] ^ table[1][(x >> 16) & 255] ^
            table[0][x >> 24];
    }
    return ~x;
}
static int archive_transfer(unsigned op, unsigned page, unsigned rows, u8 *data) {
    if (state_fd < 0 || page >= archive_capacity / ArchivePage || !rows ||
        rows > archive_capacity / ArchivePage - page || (op != Pread && op != Pwrite))
        return 0;
    unsigned offset = StateBytes + page * ArchiveRow;
    unsigned bytes = rows * ArchiveRow;
    unsigned at = 0;
    while (at < bytes) {
        long n = sys(op, state_fd, (long)(data + at), bytes - at, offset + at, 0);
        if (n == -4)
            continue;
        if (n <= 0)
            return 0;
        at += n;
    }
    return 1;
}
static u32 archive_write(unsigned page, unsigned n, int last) {
    if (!n || n > ArchivePage || archive_used || !archive_pending ||
        page >= archive_capacity / ArchivePage)
        return 87;
    unsigned slot = page % archive_rows;
    u8 *dest = archive_pending + ArchiveRow * slot;
    // The packet was read directly into these rows. Replace all padding and CRCs.
    memset(dest + n, 0, ArchivePage - n);
    encode(dest + ArchivePage, 4, archive_crc(page, dest));
    if ((slot + 1 == archive_rows || last) &&
        !archive_transfer(Pwrite, page - slot, slot + 1, archive_pending))
        return 29;
    return 0;
}
static u32 archive_read_range(const MemoryFile *file, unsigned pos, u8 *bytes, unsigned n,
                              unsigned available) {
    if (!file->archive || pos > file->length || n > file->length - pos ||
        file->archive - 1 > available || file->length > available - (file->archive - 1))
        return 87;
    // Only readers need this row. Avoid reserving it in the BSS of
    // every worker, including the isolated paged executable.
    u8 archive_scratch[ArchiveRow];
    pos += file->archive - 1;
    while (n) {
        if (archive_visits >= ArchiveReads)
            return 1816;
        archive_visits++;
        unsigned page = pos / ArchivePage, offset = pos % ArchivePage;
        if (!archive_transfer(Pread, page, 1, archive_scratch))
            return 30;
        if (archive_crc(page, archive_scratch) != decode(archive_scratch + ArchivePage, 4))
            return 23;
        unsigned count = ArchivePage - offset;
        if (count > n)
            count = n;
        memcpy(bytes, archive_scratch + offset, count);
        bytes += count;
        pos += count;
        n -= count;
    }
    return 0;
}
static u32 archive_read(const MemoryFile *file, unsigned pos, u8 *bytes, unsigned n) {
    return archive_read_range(file, pos, bytes, n, archive_used);
}
