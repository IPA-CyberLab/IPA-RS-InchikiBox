// Additional FAT sectors for one contiguous CAB in the original CFB writer.
enum { ExtraFatSectors = 40 };
static unsigned finish_large_stream(Stream *s, unsigned start, unsigned offset) {
    const unsigned first = start + ExtraFatSectors;
    REQUIRE(first < 128 && (first + 1) * 512 + offset <= sizeof file);
    s->start = first;
    s->size = offset;
    unsigned sectors = first + (offset + 511) / 512;
    unsigned fats = (sectors + 127) / 128;
    REQUIRE(fats > 1 && fats <= ExtraFatSectors + 1);
    encode(file + 44, 4, fats);
    u8 *extra = file + 512 * (start + 1);
    memset(extra, 0xff, 512 * (fats - 1));
    for (unsigned i = 1; i < fats; i++) {
        encode(file + 76 + 4 * i, 4, start + i - 1);
        encode(file + 512 + 4 * (start + i - 1), 4, ~2u);
    }
    for (unsigned j = first; j < sectors; j++) {
        u8 *p = j < 128 ? file + 512 + 4 * j : extra + 4 * (j - 128);
        encode(p, 4, j + 1 == sectors ? ~1u : j + 1);
    }
    return sectors;
}
