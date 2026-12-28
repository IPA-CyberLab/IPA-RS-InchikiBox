// A generated service spanning several independent transfer packets.
#undef PRODUCT_NAME
#undef PACKAGE_X64
#undef PACKAGE_A64
#undef PRODUCT_X64
#undef PRODUCT_A64
#define PRODUCT_NAME "InchikiBox Segmented Service"
#define PRODUCT_X64 "{F28A6ECA-8F5D-4C3A-A289-8744F20A16DE}"
#define PRODUCT_A64 "{DACD0BEE-1407-42EB-9A64-C1C18290218E}"
#define PACKAGE_X64 "{564EE263-19DE-41C5-A037-9EC831B4BDCB}"
#define PACKAGE_A64 "{B59C6305-E82B-4F4A-8BA0-15AC430D0633}"
#define FIXTURE_WORD 2
#define FIXTURE_CABINET "#Job.cab"
#include "../msipkg/bigfat.h"

static u8 service_data[2232832 + 1];
static unsigned service_bytes;
static const char *read_service(int arm) {
    for (;;) {
        REQUIRE(service_bytes < sizeof service_data);
        long n = call(Read, 0, service_data + service_bytes, sizeof service_data - service_bytes);
        REQUIRE(n >= 0);
        if (!n)
            break;
        service_bytes += n;
    }
    REQUIRE(service_bytes == (arm ? 2232832u : 2232320u));
    return arm ? "2232832" : "2232320";
}
static void make_cabinet(void) {
    Stream *s = stream(FIXTURE_CABINET);
    append(s, 44);
    u8 *h = s->bytes;
    encode(h, 4, 0x4643534d);
    encode(h + 16, 4, 44);
    h[24] = 3;
    h[25] = h[26] = h[28] = h[32] = h[42] = 1;
    number(s, 4, service_bytes);
    number(s, 4, 0);
    number(s, 2, 0);
    number(s, 2, 0x5821);
    number(s, 2, 0);
    number(s, 2, 0x20);
    bytes(s, "First", 6);
    encode(h + 36, 4, s->size);
}
static unsigned service_pack(Stream *s, unsigned start) {
    // Each 32 KiB CFDATA record carries a stored MSZIP block.
    u8 *cab = file + (start + ExtraFatSectors + 1) * 512;
    unsigned offset = s->size, blocks = 0;
    memcpy(cab, s->bytes, offset);
    for (unsigned pos = 0; pos < service_bytes; blocks++) {
        unsigned n = service_bytes - pos;
        if (n > 32768)
            n = 32768;
        REQUIRE((unsigned)(cab - file) + offset + 15 + n <= sizeof file);
        u8 *p = cab + offset;
        encode(p, 4, 0);
        encode(p + 4, 2, n + 7);
        encode(p + 6, 2, n);
        memcpy(p + 8, "CK\1", 3);
        encode(p + 11, 2, n);
        encode(p + 13, 2, n ^ 0xffffu);
        memcpy(p + 15, service_data + pos, n);
        offset += 15 + n;
        pos += n;
    }
    encode(cab + 8, 4, offset);
    encode(cab + 40, 2, blocks);
    return finish_large_stream(s, start, offset);
}
