// Build a large regular CFB stream. Two files deliberately share a
// 32-KiB block at their boundary. Only the first 40 blocks and the
// last short block are stored. The rest use fixed Huffman and distance 1.
#undef PACKAGE_X64
#undef PACKAGE_A64
#define PACKAGE_X64 "{3CDE61BB-CEB0-42AF-8B95-52D12D3AA991}"
#define PACKAGE_A64 "{14432A8B-DC45-47CE-A271-325A9B249014}"
#define FIRST_LENGTH "67108871"
#define SECOND_LENGTH "58720281"
enum { BigFirst = 64 * 1024 * 1024 + 7, BigSecond = 56 * 1024 * 1024 + 25 };
static void big_symbol(Stream *s, unsigned *at, unsigned prefix, int bits) {
    while (bits)
        cab_bit(s, at, prefix >> --bits);
}
static unsigned big_packet(u8 *p, unsigned i, unsigned size) {
    u8 ch = 'A' + i % 26;
    if (i < 40 || size < 32768) {
        memcpy(p, "CK\1", 3);
        encode(p + 3, 2, size);
        encode(p + 5, 2, ~size);
        memset(p + 7, ch, size);
        return size + 7;
    }
    Stream s = {0};
    bytes(&s, "CK", 2);
    unsigned at = 0;
    big_symbol(&s, &at, 6, 3); // BFINAL=1, BTYPE=01
    big_symbol(&s, &at, 48 + ch, 8);
    for (unsigned j = 0; j < 127; j++) {
        big_symbol(&s, &at, 0xc5, 8); // length 258
        big_symbol(&s, &at, 0, 5);
    }
    big_symbol(&s, &at, 48 + ch, 8);
    big_symbol(&s, &at, 0, 7);
    memcpy(p, s.bytes, s.size);
    return s.size;
}
static u32 big_sum(const u8 *p, unsigned n) {
    u32 word = 0;
    unsigned i = 0;
    for (; n - i >= 4; i += 4)
        word ^= decode(p + i, 4);
    for (; i < n; i++)
        word ^= (u32)p[i] << (8 * (n - i - 1));
    return word;
}
static unsigned big_pack(Stream *s, unsigned start) {
    // Reserve 40 additional FAT sectors between the mini stream and
    // the cabinet. Represent unused sectors explicitly in the FAT.
    const unsigned first = start + 40;
    u8 *cab = file + 512 * (first + 1);
    unsigned offset = decode(s->bytes + 36, 4);
    REQUIRE(offset == 89);
    memcpy(cab, s->bytes, offset);
    encode(cab + 44, 4, BigFirst);
    encode(cab + 66, 4, BigSecond);
    encode(cab + 70, 4, BigFirst);
    unsigned pending = BigFirst + BigSecond;
    unsigned blocks = 0;
    while (pending) {
        unsigned n = pending < 32768 ? pending : 32768;
        REQUIRE((unsigned)(cab - file) + offset + 32788 <= sizeof(file));
        u8 *p = cab + offset;
        unsigned size = big_packet(p + 8, blocks++, n);
        encode(p + 4, 2, size);
        encode(p + 6, 2, n);
        encode(p, 4, big_sum(p + 4, 4 + size));
        offset += 8 + size;
        pending -= n;
    }
    encode(cab + 8, 4, offset);
    encode(cab + 40, 2, blocks);
    s->start = first;
    s->size = offset;
    unsigned sectors = first + (offset + 511) / 512;
    unsigned fats = (sectors + 127) / 128;
    REQUIRE(fats > 1 && fats <= 41);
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
