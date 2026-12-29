// A v3 compound file with spare sectors after all allocated streams.
// Keep the original Cabinet and PE images byte-for-byte. Only this
// optional stress fixture has a larger FAT and an extension DIFAT.
enum { CachedMedia = 164 * 1024 * 1024 };
static void cache_write(const u8 *bytes, unsigned size) {
    while (size) {
        long n = call(Write, 1, bytes, size);
        REQUIRE(n > 0 && (unsigned long)n <= size);
        bytes += n;
        size -= n;
    }
}
static void emit_cache(unsigned n) {
    enum { Entries = Sector / 4, Inline = 109, Links = Entries - 1 };
    unsigned sectors = CachedMedia / Sector - 1;
    unsigned first = n / Sector - 1, old = decode(file + 44, 4);
    unsigned count = (sectors + Entries - 1) / Entries;
    unsigned blocks = (count - Inline + Links - 1) / Links;
    REQUIRE(n % Sector == 0 && old && old <= Inline && first <= old * Entries);
    REQUIRE(count > Inline && decode(file + 72, 4) == 0 && decode(file + 68, 4) == ~1u);
    unsigned difat = first + count - old, end = difat + blocks;
    REQUIRE(end <= sectors && (end + 1) * Sector <= sizeof file);
    memset(file + n, 0xff, (end - first) * Sector);
    encode(file + 44, 4, count);
    encode(file + 68, 4, difat);
    encode(file + 72, 4, blocks);
    u8 *tables = file + (difat + 1) * Sector;
    for (unsigned i = old; i < count; i++) {
        unsigned j = i - Inline;
        u8 *p = i < Inline ? file + 76 + 4 * i : tables + j / Links * Sector + 4 * (j % Links);
        encode(p, 4, first + i - old);
    }
    for (unsigned i = 0; i < blocks; ++i)
        encode(tables + (i + 1) * Sector - 4, 4, i + 1 == blocks ? ~1u : difat + i + 1);
    // FAT entries for existing streams stay in place. The new FAT
    // and DIFAT sectors occupy the first former free slots.
    for (unsigned i = first; i < end; ++i) {
        unsigned k = i / Entries;
        unsigned page = k < old ? decode(file + 76 + k * 4, 4) : first + k - old;
        REQUIRE(page < difat);
        u8 *p = file + (page + 1) * Sector + 4 * (i % Entries);
        REQUIRE(decode(p, 4) == ~0u);
        encode(p, 4, i < difat ? ~2u : ~3u);
    }
    unsigned header = (end + 1) * Sector;
    cache_write(file, header);
    memset(file, 0, sizeof file);
    for (unsigned left = CachedMedia - header; left;) {
        unsigned size = left < sizeof file ? left : sizeof file;
        cache_write(file, size);
        left -= size;
    }
}
