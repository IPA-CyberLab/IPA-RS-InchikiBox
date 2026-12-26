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
void boot(void) {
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
        if (cp == ~0u || used == 1)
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
