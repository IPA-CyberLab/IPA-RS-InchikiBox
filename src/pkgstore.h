// An explicit extension of a scoped, locked session volume. Only the
// broker knows the file descriptor. Pages are written exactly once before
// a generation can refer to them. Invalid or abandoned pages are invisible.
enum {
    ArchivePage = VolumeBytes,
    ArchiveBatch = 16,
    ArchiveBurst = 4,
    ArchiveChunk = ArchiveBurst * ArchivePage,
    ArchiveRow = ArchivePage + 4,
    SubmitSize = ArchiveBurst * ArchiveRow,
    ArchiveReads = (64 * 1024 * 1024) / ArchivePage
};
static unsigned archive_used, archive_visits;
_Static_assert(ArchiveBatch % ArchiveBurst == 0, "whole archive frames");
static u8 *archive_pending, *install_page;
// Each allocation receives whole wire packets. Keep the deadline credit
// interval fixed at ArchiveBatch even if the broker flushes more often.
static unsigned archive_rows = ArchiveBatch;
// Start with the rest of the current packet. This permits a single
// partial page shared by the final CAB member and the raw MSI cache.
static unsigned archive_cache_step(unsigned pos, unsigned total) {
    if (pos >= total)
        return 0;
    // Group complete frames up to the next existing deadline boundary.
    // Never mix the first or last partial frame with an offloaded copy.
    unsigned left = total - pos;
    if (pos % ArchiveChunk) {
        unsigned rest = ArchiveChunk - pos % ArchiveChunk;
        return rest < left ? rest : left;
    }
    if (left < ArchiveChunk)
        return left;
    unsigned full = left / ArchiveChunk * ArchiveChunk;
    unsigned interval = ArchiveBatch * ArchivePage;
    unsigned bound = interval - pos % interval;
    return full < bound ? full : bound;
}
// One request covers no more than 8 MiB of full frames and never
// crosses the next such boundary. Offset and total refer to the archive
// payload, excluding the CRC words. Partial frames stay in the broker.
static unsigned media_window(unsigned pos, unsigned total) {
    unsigned step = archive_cache_step(pos, total);
    if (step < ArchiveChunk || pos % ArchiveChunk)
        return step;
    unsigned interval = 8 * 1024 * 1024, left = total - pos;
    unsigned bound = interval - pos % interval;
    return (left < bound ? left : bound) / ArchiveChunk * ArchiveChunk;
}
static unsigned archive_size(void) {
    return archive_capacity / ArchivePage * ArchiveRow;
}
// Shared CRC-32 for volume slots and archive pages. Use only the bitwise
// update for a small standalone record, so it never needs the 16 KiB table.
// Used to detect accidental damage including torn writes.
static u32 volume_crc_byte(u32 crc, u8 value) {
    crc ^= value;
    for (unsigned i = 0; i < 8; ++i)
        crc = (crc >> 1) ^ ((0u - (crc & 1)) & 0xedb88320u);
    return crc;
}
// In each 16-byte group the first four bytes include the previous
// accumulator. Table k advances a byte by k further zero bytes.
static u32 volume_crc_update(u32 x, const u8 *p, unsigned length) {
    static u32 table[16][256];
    if (!table[0][1]) {
        if (length < 1024) {
            for (unsigned i = 0; i < length; ++i)
                x = volume_crc_byte(x, p[i]);
            return x;
        }
        for (unsigned i = 0; i < 256; i++) {
            u32 entry = i;
            for (unsigned row = 0; row < 16; row++) {
                entry = volume_crc_byte(entry, 0);
                table[row][i] = entry;
            }
        }
    }
    unsigned i = 0;
    for (; length - i >= 16; i += 16) {
        // Both supported Linux hosts are little-endian. Load the
        // unaligned word without aliasing the input byte array.
        u32 first;
        __builtin_memcpy_inline(&first, p + i, sizeof first);
        x ^= first;
        x = table[15][x & 255] ^ table[14][(x >> 8) & 255] ^
            table[13][(x >> 16) & 255] ^ table[12][x >> 24] ^
            table[11][p[i + 4]] ^ table[10][p[i + 5]] ^ table[9][p[i + 6]] ^ table[8][p[i + 7]] ^
            table[7][p[i + 8]] ^ table[6][p[i + 9]] ^ table[5][p[i + 10]] ^ table[4][p[i + 11]] ^
            table[3][p[i + 12]] ^ table[2][p[i + 13]] ^ table[1][p[i + 14]] ^ table[0][p[i + 15]];
    }
    for (; i < length; ++i)
        x = (x >> 8) ^ table[0][(x ^ p[i]) & 255];
    return x;
}
// A page also binds the volume serial and position to its checksum.
static u32 archive_crc(unsigned index, const u8 *p) {
    u32 seed = ~(index ^ (u32)volume_serial ^ (u32)(volume_serial >> 32));
    return ~volume_crc_update(seed, p, ArchivePage);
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
