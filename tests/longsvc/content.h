// A generated service spanning several independent transfer packets.
#undef PRODUCT_NAME
#undef PACKAGE_X64
#undef PACKAGE_A64
#undef PRODUCT_X64
#undef PRODUCT_A64
#ifdef DUAL_EXE
#define PRODUCT_NAME "InchikiBox Two Images"
#define PRODUCT_X64 "{4764BFB1-E0B4-419A-BD8B-F1298DFD2031}"
#define PRODUCT_A64 "{5A0A7564-6FD3-4FB6-B116-21BBF95F7802}"
#elif defined(REGISTER_PRODUCT)
#define PRODUCT_NAME "InchikiBox Cached Service"
#define PRODUCT_X64 "{0C78F314-8DB1-4A5C-98F2-E347115B9614}"
#define PRODUCT_A64 "{2EFA3EE4-74AD-4EB7-99B7-71E9276498BE}"
#define PACKAGE_X64 "{CB6DD9AF-B21F-4D86-97CF-778130B950D2}"
#define PACKAGE_A64 "{CF740F5D-F357-46F5-AD16-F83C5585389E}"
#elif defined(BARE_PROGRAM)
#define PRODUCT_NAME "InchikiBox Unquoted Program"
#define PRODUCT_X64 "{88D50F89-0207-4AC9-95AD-DB69FD8E8A24}"
#define PRODUCT_A64 "{87ED7C27-702B-4388-8A98-819DA61F09D8}"
#define PACKAGE_X64 "{2CE003FA-189E-4208-8A4A-E3919A3D9016}"
#define PACKAGE_A64 "{A39EB4F6-1395-4A30-9BE9-0065BC0E8B51}"
#elif defined(DEFER_PROGRAM)
#define PRODUCT_NAME "InchikiBox Deferred Program"
#define PRODUCT_X64 "{B0D3057A-1ABF-4E40-9B91-DC799E3673E1}"
#define PRODUCT_A64 "{D5185941-25CF-458F-8587-1496E8FADCDB}"
#define PACKAGE_X64 "{5F18E7DC-C638-4C2C-936F-02B25CA82D94}"
#define PACKAGE_A64 "{502F949A-57B3-4499-808D-DAEED8F503FA}"
#elif defined(PAGED_IMAGE)
#define PRODUCT_NAME "InchikiBox Paged Image"
#define PRODUCT_X64 "{6CA04D6E-D528-4393-9A31-8FE6AC957223}"
#define PRODUCT_A64 "{C49EB5EC-8712-47D7-A0FA-0E85B9DDD717}"
#define PACKAGE_X64 "{2BB0BABD-60DA-4749-B134-212D8779D903}"
#define PACKAGE_A64 "{AE291CE4-84FF-4F1E-8DFB-2471BB2E1247}"
#elif defined(LARGE_SERVICE)
#define PRODUCT_NAME "InchikiBox Large Service"
#define PRODUCT_X64 "{24A29878-4754-47AB-ABBA-1EE575CBCBB3}"
#define PRODUCT_A64 "{EDDEE61D-B906-4A41-BAE8-8BBC2FDBE0FE}"
#define PACKAGE_X64 "{77F17769-62D8-4D05-B4D2-D964C3A67D9F}"
#define PACKAGE_A64 "{160A991A-35AF-45E7-A0B2-9993D4203872}"
#else
#define PRODUCT_NAME "InchikiBox Segmented Service"
#define PRODUCT_X64 "{F28A6ECA-8F5D-4C3A-A289-8744F20A16DE}"
#define PRODUCT_A64 "{DACD0BEE-1407-42EB-9A64-C1C18290218E}"
#define PACKAGE_X64 "{564EE263-19DE-41C5-A037-9EC831B4BDCB}"
#define PACKAGE_A64 "{B59C6305-E82B-4F4A-8BA0-15AC430D0633}"
#endif
#define FIXTURE_WORD 2
#define FIXTURE_CABINET "#Job.cab"
#include "../msipkg/bigfat.h"

#ifdef DUAL_EXE
enum { HelperBytes = 29363712 };
static u8 service_data[26743296 + HelperBytes + 1];
static unsigned job_bytes;
#elif defined(PAGED_IMAGE)
static u8 service_data[29363712 + 1];
#elif defined(LARGE_SERVICE)
static u8 service_data[26743296 + 1];
#else
static u8 service_data[2232832 + 1];
#endif
static unsigned service_bytes;
static const char *read_service(int arm) {
#ifdef DUAL_EXE
    job_bytes = arm ? 26743296u : 26742784u;
    // Both original files, followed by the small Binary stream.
    unsigned total = job_bytes + HelperBytes;
    while (service_bytes < total) {
        long n = call(Read, 0, service_data + service_bytes, total - service_bytes);
        REQUIRE(n > 0);
        service_bytes += n;
    }
    return arm ? "26743296" : "26742784";
#else
    for (;;) {
        REQUIRE(service_bytes < sizeof service_data);
        long n = call(Read, 0, service_data + service_bytes, sizeof service_data - service_bytes);
        REQUIRE(n >= 0);
        if (!n)
            break;
        service_bytes += n;
    }
#ifdef PAGED_IMAGE
    (void)arm;
    REQUIRE(service_bytes == 29363712u);
    return "29363712";
#elif defined(LARGE_SERVICE)
    REQUIRE(service_bytes == (arm ? 26743296u : 26742784u));
    return arm ? "26743296" : "26742784";
#else
    REQUIRE(service_bytes == (arm ? 2232832u : 2232320u));
    return arm ? "2232832" : "2232320";
#endif
#endif
}
static void make_cabinet(void) {
    Stream *s = stream(FIXTURE_CABINET);
    append(s, 44);
    u8 *h = s->bytes;
    encode(h, 4, 0x4643534d);
    encode(h + 16, 4, 44);
    h[24] = 3;
    h[25] = h[26] = h[28] = h[32] = h[42] = 1;
#ifdef DUAL_EXE
    h[28] = 2;
    number(s, 4, job_bytes);
#else
    number(s, 4, service_bytes);
#endif
    number(s, 4, 0);
    number(s, 2, 0);
    number(s, 2, 0x5821);
    number(s, 2, 0);
    number(s, 2, 0x20);
    bytes(s, "First", 6);
#ifdef DUAL_EXE
    number(s, 4, HelperBytes);
    number(s, 4, job_bytes);
    number(s, 2, 0);
    number(s, 2, 0x5821);
    number(s, 2, 0);
    number(s, 2, 0x20);
    bytes(s, "Second", 7);
#endif
    encode(h + 36, 4, s->size);
}
#ifdef LARGE_SERVICE
// RFC 1951 fixed Huffman: one zero, 127 overlapping copies of
// 258 bytes at distance 1, one final zero and the end-of-block code.
// All other records stay in stored form so this encoder needs no library.
static void bits(u8 *p, unsigned *at, unsigned value, unsigned count) {
    while (count) {
        if (!(*at % 8))
            p[*at / 8] = 0;
        p[*at / 8] |= ((value >> --count) & 1u) << (*at % 8);
        ++*at;
    }
}
static unsigned zeros_packet(u8 *p, const u8 *data, unsigned n) {
    if (n != 32768)
        return 0;
    for (unsigned i = 0; i < n; ++i)
        if (data[i])
            return 0;
    memcpy(p, "CK", 2);
    unsigned at = 0;
    p += 2;
    bits(p, &at, 6, 3);
    bits(p, &at, 48, 8);
    for (unsigned i = 0; i < 127; i++) {
        bits(p, &at, 0xc5, 8);
        bits(p, &at, 0, 5);
    }
    bits(p, &at, 48, 8);
    bits(p, &at, 0, 7);
    return 2 + (at + 7) / 8;
}
#endif
static unsigned service_pack(Stream *s, unsigned start) {
    // Each CFDATA record carries an independent MSZIP block.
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
        unsigned packed = 0;
#ifdef LARGE_SERVICE
        packed = zeros_packet(p + 8, service_data + pos, n);
#endif
        if (!packed) {
            memcpy(p + 8, "CK\1", 3);
            encode(p + 11, 2, n);
            encode(p + 13, 2, n ^ 0xffffu);
            memcpy(p + 15, service_data + pos, n);
            packed = n + 7;
        }
        encode(p + 4, 2, packed);
        encode(p + 6, 2, n);
        offset += 8 + packed;
        pos += n;
    }
    encode(cab + 8, 4, offset);
    encode(cab + 40, 2, blocks);
    return finish_large_stream(s, start, offset);
}
