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
#define LANGUAGE(id, ...) language_api(Api##id, (const u64[13]){__VA_ARGS__})
static void names(void) {
    u64 end = STACK + StackSize;
    memcpy(access_at(end - 12, 12, W), u"ja-JP", 12);
    CHECK(LANGUAGE(LocaleNameToLCID, end - 12, 0) == 0x411);
    CHECK(LANGUAGE(LocaleNameToLCID, 0, 0) == 0x411);
    CHECK(LANGUAGE(LCIDToLocaleName, 0x411, end - 12, 6, 0) == 6);
    CHECK(LANGUAGE(GetSystemDefaultLocaleName, end - 12, 6) == 6);
    CHECK(LANGUAGE(GetThreadLocale, 0) == 0x411);
    CHECK(LANGUAGE(GetThreadUILanguage, 0) == 0x411);
    CHECK(LANGUAGE(GetSystemDefaultLCID, 0) == 0x411);
    CHECK(LANGUAGE(GetSystemDefaultUILanguage, 0) == 0x411);
    CHECK(LANGUAGE(GetUserDefaultLangID, 0) == 0x411);
    memcpy(access_at(STACK, 12, W), u"JA-jP", 12);
    CHECK(LANGUAGE(ResolveLocaleName, STACK, end - 12, 6) == 6);
    CHECK(load(end - 12, 8) == 0x004a002d0061006aul);
    CHECK(load(end - 4, 4) == 'P');
    memcpy(access_at(STACK, 16, W), u"ja-Jpan", 16);
    CHECK(LANGUAGE(LocaleNameToLCID, STACK, 0) == 0x1000);
    CHECK(!LANGUAGE(LCIDToLocaleName, 0x10000, end - 12, 6, 0) && last_error == 87);
    CHECK(!LANGUAGE(LCIDToLocaleName, 0x10001, end - 12, 6, 0) && last_error == 87);
    memset(access_at(end - 170, 170, W), 0x41, 170);
    CHECK(!LANGUAGE(IsValidLocaleName, end - 170));
}
static void width(void) {
    for (u16 c = 0xff61; c <= 0xff9f; c++) {
        save(STACK, 2, c);
        CHECK(LANGUAGE(LCMapStringW, 0x411, MapFull, STACK, 1, STACK + 2, 2) == 1);
        CHECK(LANGUAGE(LCMapStringEx, 0, MapHalf, STACK + 2, 1, STACK + 4, 2, 0, 0, 0) == 1);
        CHECK(load(STACK + 4, 2) == c);
    }
    // The terminating NUL is the last mapped code unit.
    u64 p = STACK + StackSize - 8;
    memcpy(access_at(p, 8, W), u"ﾊﾟン", 8);
    CHECK(LANGUAGE(LCMapStringEx, 0, MapFull | MapHira, p, -1, 0, 0, 0, 0, 0) == 3);
    CHECK(LANGUAGE(LCMapStringEx, 0, MapFull | MapHira, p, -1, STACK, 3, 0, 0, 0) == 3);
    CHECK(load(STACK, 4) == 0x30933071 && !load(STACK + 4, 2));
    CHECK(LANGUAGE(LCMapStringW, 0x411, MapHalf | MapKata, STACK, -1, p, 4) == 4);
    CHECK(load(p, 8) == 0x00ff9dff9fff8aul);
    CHECK(!LANGUAGE(LCMapStringEx, 0, MapUpper, STACK, -1, p, 4, 0, 1, 0) && last_error == 87);
}
static u8 mapping[Capacity];
static void longest(void) {
    exe.bytes = mapping;
    exe.va = 0x1000000;
    for (unsigned i = 0; i < sizeof mapping / Page; ++i)
        set_image_mode(&exe, i, R | W);
    unsigned n = ConversionLimit;
    u64 src = exe.va, dest = src + 2 * n;
    for (unsigned i = 0; i < n; i++)
        encode(mapping + 2 * i, 2, 0x30d1);
    save(dest + 4 * n, 2, 0x1234);
    CHECK(LANGUAGE(LCMapStringW, 0x411, MapHalf, src, n, dest, 2 * n) == 2 * n);
    CHECK(load(dest, 4) == 0xff9fff8a && load(dest + 4 * n - 4, 4) == 0xff9fff8a);
    CHECK(load(dest + 4 * n, 2) == 0x1234);
    CHECK(LANGUAGE(CompareStringOrdinal, src, n, src, n, 1) == 2);
    CHECK(LANGUAGE(FindStringOrdinal, 0x800000, src, n, src, n, 1) == 0);
    CHECK(LANGUAGE(FindStringOrdinal, 0x800000, src, n, src, n - 1, 0) == 1);
    save(src + 2 * n - 2, 2, 0x30cf);
    CHECK(LANGUAGE(FindStringOrdinal, 0x400000, src, n, src + n, n / 2, 0) == n / 2);
    CHECK(LANGUAGE(FindStringOrdinal, 0x800000, src, n, src, n / 2, 0) == n / 2 - 1);
}
static void classify(void) {
    const u64 edge = STACK + StackSize;
    u64 text = edge - 8, dst = STACK;
    memcpy(access_at(text, 8, W), u"A\t日", 8);
    memset(access_at(dst, 10, W), 0xcc, 10);
    last_error = 75;
    CHECK(LANGUAGE(lstrlenW, text) == 3);
    CHECK(LANGUAGE(lstrlenW, 0) == 0);
    CHECK(LANGUAGE(lstrlenA, text) == 1);
    CHECK(LANGUAGE(GetStringTypeW, 1, text, -2, dst) == 1 && last_error == 75);
    CHECK(load(dst, 2) == 0x381 && load(dst + 2, 2) == 0x268);
    CHECK(load(dst + 4, 2) == 0x300 && load(dst + 6, 2) == 0x220 && load(dst + 8, 2) == 0xcccc);
    CHECK(LANGUAGE(GetStringTypeExW, 0x411, 4, text, 3, dst));
    CHECK(load(dst + 4, 2) == 0x8100 && load(dst + 6, 2) == 0x220);
    CHECK(!LANGUAGE(GetStringTypeW, 1, text, 4, text) && last_error == 87);
    CHECK(!LANGUAGE(GetStringTypeW, 0, text, 1, dst) && last_error == 1004);
    CHECK(!LANGUAGE(GetStringTypeW, 2, text, 1, 0) && last_error == 87);
    save(dst, 8, 0xdeadbeef);
    save(text + 4, 2, 0x27e8);
    CHECK(!LANGUAGE(GetStringTypeW, 1, text, 3, dst) && last_error == 50 &&
          load(dst, 8) == 0xdeadbeef);
    // The final two code units may be counted without a terminator.
    save(edge - 4, 4, 0xde00d83d);
    CHECK(LANGUAGE(GetStringTypeW, 4, edge - 4, 2, dst) && load(dst, 4) == 0x10000800);
    CHECK(LANGUAGE(GetStringTypeW, 2, text, 2, text + 2));
    CHECK(load(text + 2, 4) == 0x00090001);
}
static void words(void) {
    u64 a = STACK, b = STACK + 128;
    memcpy(access_at(a, 10, W), u"Ab0a", 10);
    memcpy(access_at(b, 10, W), u"aB0A", 10);
    CHECK((int)LANGUAGE(lstrcmpW, a, b) > 0);
    CHECK((int)LANGUAGE(lstrcmpW, b, a) < 0);
    CHECK(LANGUAGE(lstrcmpiW, a, b) == 0);
    CHECK(LANGUAGE(CompareStringEx, 0, 1, a, -1, b, -1, 0, 0, 0) == 2);
    CHECK(!LANGUAGE(CompareStringEx, 0, 0, a, -1, b, -1, 0, 1, 0) && last_error == 87);
    CHECK(!LANGUAGE(CompareStringW, 0x411, 0x80000000, a, -1, b, -1) && last_error == 1004);
    CHECK(!LANGUAGE(CompareStringW, 0x20000, 1, a, -1, b, -1) && last_error == 87);
    save(a + 6, 2, '0');
    CHECK((int)LANGUAGE(lstrcmpW, a, b) < 0);
    CHECK(LANGUAGE(CompareStringW, 0x411, 1, a, 3, b, 3) == 2);
    CHECK(LANGUAGE(CompareStringW, 0x411, 1, a, 2, b, 3) == 1);
    CHECK(LANGUAGE(CompareStringW, 0x411, 1, a, 3, b, 2) == 3);
    memcpy(access_at(a, 10, W), u"ﾊﾟﾝＡ", 10);
    memcpy(access_at(b, 8, W), u"ぱんa", 8);
    CHECK(LANGUAGE(CompareStringW, 0x411, 0x30001, a, -1, b, -1) == 2);
    CHECK(LANGUAGE(CompareStringW, 0x411, 0x30000, a, -1, b, -1) == 3);
    memcpy(access_at(a, 6, W), u"東西", 6);
    memcpy(access_at(b, 6, W), u"東京", 6);
    CHECK(!LANGUAGE(CompareStringW, 0x411, 0, a, -1, b, -1) && last_error == 50);
    CHECK(LANGUAGE(CompareStringW, 0x411, 0, a, 1, b, 1) == 2);
}
void boot(void) {
    classify();
    words();
    names();
    width();
    longest();
    quit(0);
}
