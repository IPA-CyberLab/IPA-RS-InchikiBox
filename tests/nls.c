#include "../src/linux.h"
#include "../src/bytes.h"
static _Noreturn void fail(const char *s, u64 x) {
    (void)s;
    (void)x;
    quit(254);
}
#include "../src/memory.h"
#include "../src/nt.h"
#include "../src/apis.h"
#include "../src/nls.h"
#define CHECK(x)                                                                                   \
    do {                                                                                           \
        if (!(x))                                                                                  \
            quit(__LINE__);                                                                        \
    } while (0)
#define LANGUAGE(id, ...) language_api(Api##id, (const u64[8]){__VA_ARGS__})
#include "../src/messagetable.h"
static void message_table(void) {
    MessageText out;
    u8 data[24] = {0};
    encode(data, 4, 1);
    encode(data + 4, 4, ~0u);
    encode(data + 8, 4, ~0u);
    encode(data + 12, 4, 16);
    encode(data + 16, 2, 8);
    encode(data + 18, 2, 1);
    encode(data + 20, 2, 0x65e5);
    CHECK(!table_text(data, sizeof data, ~0u, &out) && out.used == 1 && out.text[0] == 0x65e5);
    CHECK(table_text(data, sizeof data, 0, &out) == 317);
    for (unsigned n = 0; n < sizeof data; n++)
        CHECK(table_text(data, n, ~0u, &out) == 13);
    for (unsigned i = 0; i <= 32; i++) {
        if (i == 16)
            continue;
        encode(data + 12, 4, i);
        CHECK(table_text(data, sizeof data, ~0u, &out) == 13);
    }
    encode(data + 12, 4, 16);
    encode(data + 22, 2, 0x672c);
    CHECK(table_text(data, sizeof data, ~0u, &out) == 13); // missing NUL
    encode(data + 18, 2, 0);
    encode(data + 20, 4, 0x227ffe81);
    CHECK(table_text(data, sizeof data, ~0u, &out) == 1113);
    encode(data + 20, 4, 0xfa93);
    CHECK(!table_text(data, sizeof data, ~0u, &out) && out.used == 1 && out.text[0] == 0x65e5);
    encode(data + 18, 2, 3);
    CHECK(table_text(data, sizeof data, ~0u, &out) == 13);
    encode(data + 18, 2, 0);
    encode(data + 4, 4, 0); // invalid range length
    CHECK(table_text(data, sizeof data, 0, &out) == 13);
    encode(data, 4, ~0u);
    CHECK(table_text(data, sizeof data, 0, &out) == 13);
}
static void traversal(void) {
    u64 end = STACK + StackSize;
    save(end - 4, 4, 0x0081a082);
    CHECK(LANGUAGE(CharNextA, end - 4) == end - 2);
    CHECK(LANGUAGE(CharNextA, end - 2) == end - 1);
    CHECK(LANGUAGE(CharNextA, end - 1) == end - 1);
    CHECK(LANGUAGE(CharPrevA, end - 4, end - 2) == end - 4);
    CHECK(LANGUAGE(CharPrevA, end - 4, end - 1) == end - 2);
    CHECK(LANGUAGE(CharPrevA, end - 2, end - 2) == end - 2);
    save(end - 2, 2, 0);
    CHECK(LANGUAGE(CharNextW, end - 2) == end - 2);
    CHECK(LANGUAGE(CharPrevW, STACK, STACK) == STACK);
    CHECK(LANGUAGE(CharPrevW, STACK, STACK + 2) == STACK);
    for (unsigned k = 0; k < 257; ++k) {
        save(STACK + k, 1, 0x82);
        CHECK(LANGUAGE(CharPrevA, STACK, STACK + k + 1) == STACK + (k & ~1u));
        CHECK(LANGUAGE(CharPrevExA, 65001, STACK, STACK + k + 1, 0) == STACK + k);
    }
}
static void codepage_layout(void) {
    u64 end = STACK + StackSize;
    u64 e = end - 544;
    CHECK(LANGUAGE(GetOEMCP, 0) == 932);
    CHECK(LANGUAGE(GetCPInfo, 0, end - 20) && load(end - 20, 4) == 2);
    CHECK(LANGUAGE(GetCPInfoExW, 1, 0, e) && load(e + 20, 4) == Japanese);
    CHECK(load(e + 24, 2) == '9' && load(e + 24 + 10, 2) == 0x65e5);
    CHECK(LANGUAGE(GetCPInfoExA, 3, 0, end - 284) && load(end - 264, 4) == Japanese);
    CHECK(load(end - 260, 1) == '9' && load(end - 255, 2) == 0xfa93);
    CHECK(!LANGUAGE(GetCPInfo, 932, 0) && last_error == 87);
    for (unsigned i = 0; i <= 255; i++) {
        u8 b[2] = {i, 0x40};
        unsigned used;
        decode_sjis(b, 2, &used);
        CHECK(LANGUAGE(IsDBCSLeadByte, 0x12340000 | i) == (used == 2));
        CHECK(LANGUAGE(IsDBCSLeadByteEx, 3, i) == (used == 2));
        CHECK(!LANGUAGE(IsDBCSLeadByteEx, 65001, i));
    }
}
// Simulate a guest holding two aliases of the same page. Change the source
// on the first write access to exercise the allocation/commit boundary.
static u8 alias_data[8];
static u8 *alias_range(u64 address, u64 width, int access) {
    if (access == R) {
        CHECK(address == VIEW_BASE && width == 4);
    } else {
        CHECK(access == W && address == VIEW_BASE + ViewStep && width == 2);
        encode(alias_data, 4, 0x672c65e5);
    }
    return alias_data;
}
static void conversion_bounds(void) {
    u64 end = STACK + StackSize;
    save(STACK, 4, 0x26030041);
    save(end - 1, 1, '!');
    CHECK(LANGUAGE(WideCharToMultiByte, 3, 0x400, STACK, 2, STACK + 4, 2, end - 1, STACK + 8) == 2);
    CHECK(load(STACK + 4, 2) == 0x2141 && load(STACK + 8, 4) == 1);
    CHECK(LANGUAGE(WideCharToMultiByte, 932, 0x400, STACK, 2, end - 2, 2000000, 0, STACK + 8) == 2);
    CHECK(load(end - 2, 2) == 0x3f41 && load(STACK + 8, 4) == 1);
    CHECK(!LANGUAGE(MultiByteToWideChar, 932, 0, end - 2, 2, STACK, 1) && last_error == 122);
    CHECK(load(STACK, 4) == 0x26030041);
    save(end - 1, 1, 0x81);
    CHECK(LANGUAGE(MultiByteToWideChar, 932, 0, end - 1, 1, STACK, 1) == 1 &&
          load(STACK, 2) == 0x30fb);
    save(STACK, 2, 0x2041);
    CHECK(!LANGUAGE(WideCharToMultiByte, 932, 0, STACK, 1, end - 1, 1, 0, 0) && last_error == 50);
    view_access = alias_range;
    encode(alias_data, 8, 0xcccccccc00420041ul);
    CHECK(LANGUAGE(WideCharToMultiByte, UTF8, 0, VIEW_BASE, 2, VIEW_BASE + ViewStep, 6, 0, 0) == 2);
    CHECK(decode(alias_data, 8) == 0xcccccccc672c4241ul);
    encode(alias_data, 8, 0xcccccccc3099304bul);
    CHECK(LANGUAGE(NormalizeString, 1, VIEW_BASE, 2, VIEW_BASE + ViewStep, 6) == 1);
    CHECK(decode(alias_data, 8) == 0xcccccccc672c304cul);
    view_access = 0;
}
static void capacity_limit(void) {
    static u8 source[2 * ConversionLimit], output[3 * ConversionLimit + 1];
    for (unsigned i = 0; i < ConversionLimit; i++)
        encode(source + 2 * i, 2, 0x65e5);
    Conversion c = {source, ConversionLimit, 0x7fffffff, UTF8, 0x80, 1, {'?'}, 1};
    output[3 * ConversionLimit] = 0x55;
    Converted r = transcode(&c, output);
    CHECK(!r.status && r.units == 3 * ConversionLimit && r.written == r.units);
    CHECK(decode(output + r.units - 3, 4) == 0x55a597e6);
    c.capacity = 3 * ConversionLimit - 1;
    output[3 * ConversionLimit - 3] = 0x55;
    r = transcode(&c, output);
    CHECK(r.status == 122 && r.written == 3 * ConversionLimit - 3 && output[r.written] == 0x55);
}
static void character_classes(void) {
    CHECK(string_class(0x85, 1) == (ClassDefined | ClassControl | ClassSpace));
    CHECK(string_class(0xac, 1) == (ClassDefined | ClassPunct));
    CHECK(string_class(0xad, 1) == (ClassDefined | ClassPunct | ClassControl));
    CHECK(string_class(0xb5, 1) == (ClassDefined | ClassPunct | ClassLower | ClassAlpha));
    CHECK(string_class(0xd7, 1) == (ClassDefined | ClassPunct));
    CHECK(string_class(0xd8, 1) == (ClassDefined | ClassUpper | ClassAlpha));
    CHECK(string_class(0xdf, 1) == (ClassDefined | ClassLower | ClassAlpha));
    CHECK(string_class(0x20ac, 1) == ClassDefined);
    // An unsupported second unit must leave the entire result alone.
    save(STACK, 4, 0x201b00df);
    save(STACK + 8, 4, 0x55cc1234);
    CHECK(!LANGUAGE(GetStringTypeW, 1, STACK, 2, STACK + 8) && last_error == 50);
    CHECK(load(STACK + 8, 4) == 0x55cc1234);
}
static void normalization_bounds(void) {
    u64 end = STACK + StackSize;
    save(end - 6, 2, 0x30cf);
    save(end - 4, 2, 0x309a);
    save(end - 2, 2, 0);
    CHECK(LANGUAGE(NormalizeString, 1, end - 6, ~0u, STACK, 2) == 2);
    CHECK(load(STACK, 4) == 0x30d1);
    CHECK(LANGUAGE(IsNormalizedString, 1, STACK, 1));
    CHECK(!LANGUAGE(IsNormalizedString, 2, STACK, 1));
    // An oversized capacity must not write or validate past the result.
    CHECK(LANGUAGE(NormalizeString, 2, STACK, 1, end - 4, 500) == 2);
    CHECK(load(end - 4, 4) == 0x309a30cf);
    // A two-unit source may expand to two surrogate pairs.
    save(end - 4, 4, 0xdd5ed834);
    CHECK(LANGUAGE(NormalizeString, 2, end - 4, 2, STACK, 4) == 4);
    CHECK(load(STACK, 8) == 0xdd65d834dd57d834ul);
    CHECK(LANGUAGE(IsNormalizedString, 2, STACK, 4));
    save(end - 2, 2, 0xd800);
    CHECK(!LANGUAGE(IsNormalizedString, 1, end - 2, 1) && last_error == 1113);
    CHECK(!LANGUAGE(NormalizeString, 3, STACK, 2, end - 4, 2) && last_error == 87);
}
void boot(void) {
    normalization_bounds();
    character_classes();
    capacity_limit();
    conversion_bounds();
    message_table();
    traversal();
    codepage_layout();
    u8 buf[4], out[4];
    unsigned used;
    for (u32 cp = 0; cp <= 0x10ffff; cp++) {
        if (cp >= 0xd800 && cp < 0xe000)
            continue;
        unsigned n = encode_utf8(cp, buf);
        CHECK(decode_utf8(buf, n, &used) == cp && used == n);
        n = encode_utf16(cp, buf);
        CHECK(decode_utf16(buf, n, &used) == cp && used == n);
    }
    unsigned pairs = 0;
    for (unsigned i = 0; i <= 65535; i++) {
        buf[0] = i >> 8;
        buf[1] = i;
        unsigned cp = decode_sjis(buf, 2, &used);
        if (cp == ~0u)
            continue;
        CHECK(decoded_sjis_width(cp) == used);
        if (used == 1)
            continue;
        pairs++;
        CHECK(encode_sjis(cp, out) == 2 && decode_sjis(out, 2, &used) == cp && used == 2);
    }
    CHECK(pairs == 7724 + 1880);
    CHECK(decode_utf8((u8 *)"\xed\xa0\x80", 3, &used) == ~0u);
    CHECK(decode_utf8((u8 *)"\xf4\x90\x80\x80", 4, &used) == ~0u);
    CHECK(decode_utf8((u8 *)"\xe3\x81", 2, &used) == ~0u && used == 2);
    CHECK(decode_sjis((u8 *)"\x81", 1, &used) == ~0u);
    CHECK(decode_sjis((u8 *)"\x82\x7f", 2, &used) == ~0u);
    u64 a[8] = {STACK, 6};
    CHECK(language_api(ApiGetACP, a) == 932 &&
          language_api(ApiGetUserDefaultUILanguage, a) == 0x411 &&
          language_api(ApiGetUserDefaultLocaleName, a) == 6);
    CHECK(load(STACK, 8) == 0x004a002d0061006aul && load(STACK + 8, 4) == 'P');
    a[1] = 5;
    CHECK(!language_api(ApiGetUserDefaultLocaleName, a) && last_error == 122);
    u64 conv[8] = {0, 8, STACK, 2, STACK + 32, 2};
    save(STACK, 2, 0xfa93);
    CHECK(convert(0, conv) == 1 && load(STACK + 32, 2) == 0x65e5);
    conv[4] = STACK + 1;
    CHECK(!convert(0, conv) && last_error == 87);
    quit(0);
}
