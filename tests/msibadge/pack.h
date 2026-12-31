// The resource image arrives on a dedicated descriptor. Store all bytes,
// including sector padding, in its own regular FAT chain.
static Stream *badge;
static unsigned pack_badge(unsigned start) {
    unsigned offset = (start + 1) * 512;
    REQUIRE(badge && !badge->size && offset < sizeof file);
    for (;;) {
        REQUIRE(badge->size < sizeof file - offset);
        long n = call(Read, 3, file + offset + badge->size, sizeof file - offset - badge->size);
        REQUIRE(n >= 0);
        if (!n)
            break;
        badge->size += n;
    }
    unsigned end = start + (badge->size + 511) / 512;
    REQUIRE(badge->size >= 4096 && end <= 128);
    badge->start = start;
    for (unsigned i = start; i < end; ++i)
        encode(file + 512 + i * 4, 4, i + 1 == end ? ~1u : i + 1);
    return end;
}
