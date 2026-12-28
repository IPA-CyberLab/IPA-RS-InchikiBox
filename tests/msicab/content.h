// The embedded-media configuration has distinct package codes. Two short
// files share a folder and one fixed-Huffman MSZIP block (RFC 1951).
#undef PACKAGE_X64
#undef PACKAGE_A64
#define PACKAGE_X64 "{30390D2E-F39C-4B6E-B3B8-9FB4096B8651}"
#define PACKAGE_A64 "{9789440E-C205-4AEB-8EA5-4794F11BAF2F}"
#define FIXTURE_WORD 10
#define FIXTURE_CABINET "#Desk.cab"
static void cab_member(Stream *s, const char *id, unsigned start, unsigned size) {
    number(s, 4, size);
    number(s, 4, start);
    number(s, 2, 0);
    number(s, 2, 0x5821); // 2024-01-01
    number(s, 2, 0);
    number(s, 2, 0x20);
    bytes(s, id, length(id) + 1);
}
static void cab_bit(Stream *s, unsigned *at, unsigned value) {
    if (!(*at % 8))
        append(s, 1);
    s->bytes[s->size - 1] |= (value & 1u) << (*at % 8);
    (*at)++;
}
static void make_cabinet(void) {
    Stream *s = stream(FIXTURE_CABINET);
    append(s, 44);
    u8 *h = s->bytes;
    encode(h, 4, 0x4643534d);
    encode(h + 16, 4, 44);
    h[24] = 3;
    h[25] = 1;
    h[26] = 1;
    h[28] = 2;
    h[32] = 1;
    h[40] = 1;
    h[42] = 1;
    static const char payload[] = PAYLOAD_A PAYLOAD_B;
    cab_member(s, "First", 0, sizeof(PAYLOAD_A) - 1);
    cab_member(s, "Second", sizeof(PAYLOAD_A) - 1, sizeof(PAYLOAD_B) - 1);
    unsigned block = s->size;
    encode(h + 36, 4, block);
    append(s, 8);
    bytes(s, "CK", 2);
    unsigned at = 0;
    cab_bit(s, &at, 1);
    cab_bit(s, &at, 1);
    cab_bit(s, &at, 0);
    for (unsigned i = 0; i + 1 < sizeof(payload); i++) {
        unsigned c = (u8)payload[i];
        REQUIRE(c < 144);
        for (int bit = 7; bit >= 0; --bit)
            cab_bit(s, &at, (c + 48) >> bit);
    }
    for (unsigned i = 0; i < 7; i++)
        cab_bit(s, &at, 0); // end of block
    encode(h + block + 4, 2, s->size - block - 8);
    encode(h + block + 6, 2, sizeof(payload) - 1);
    encode(h + 8, 4, s->size);
}
