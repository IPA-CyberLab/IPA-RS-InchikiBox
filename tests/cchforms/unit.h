#include "../../src/editbuffer.h"
#include "../../src/textwork.h"
#include "../../src/shlparts.h"
#include "../../src/pathcch.h"
// The input is deliberately counted and not terminated. The output
// guard includes room for an UNC prefix change and one trailing slash.
static void cch_enumerate(u16 *s, unsigned n) {
    static const u16 alphabet[] = {'.', '\\', 'a', ' ', '*'};
    static const unsigned flags[] = {0, CchExtended, CchKeep, CchTrailing};
    CchText path = {(const u8 *)s, n};
    for (unsigned i = 0; i < sizeof flags / sizeof flags[0]; ++i) {
        unsigned used = ~0u;
        u16 *out = text_work->paths.result;
        out[n + 10] = 0x5656;
        s[n] = 0x7272;
        CHECK(!cch_reduce(path, flags[i], &used));
        CHECK(used && used < n + 10 && !out[used] && out[n + 10] == 0x5656 && s[n] == 0x7272);
        if (flags[i] == CchTrailing)
            CHECK(out[used - 1] == '\\');
        for (unsigned k = 0; k < used; ++k)
            CHECK(out[k] && out[k] != 0x7272);
    }
    if (n == 7)
        return;
    for (unsigned j = 0; j < sizeof alphabet / sizeof alphabet[0]; ++j) {
        s[n] = alphabet[j];
        cch_enumerate(s, n + 1);
    }
}
static void test_pathcch(void) {
    static TextWork work;
    text_work = &work;
    u16 small[8];
    cch_enumerate(small, 0);
    for (unsigned drive = 'a'; drive <= 'z'; ++drive) {
        small[0] = drive;
        small[1] = ':';
        cch_enumerate(small, 2);
    }
    u16 *data = work.paths.joined;
    memcpy(data, u"C:\\", 6);
    for (unsigned i = 3; i < CchMax; ++i)
        data[i] = (i % 32 == 0) ? '\\' : 0x8868;
    CchText path = {(const u8 *)data, CchMax - 1};
    unsigned used = ~0u;
    CHECK(!cch_reduce(path, CchAllowLong | CchForceLong, &used));
    CHECK(used == CchMax - 1 && !work.paths.result[used] && work.paths.result[used - 1] == 0x8868);
    CHECK(cch_reduce(path, CchAllowLong | CchForceLong | CchTrailing, &used) == CchTooLong);
    CHECK(cch_reduce(path, CchExtended, &used) == CchTooLong);
    path.n -= 4;
    CHECK(!cch_reduce(path, CchExtended, &used) && used == CchMax - 1 && !work.paths.result[used]);
    // Insufficient space with the output overlapping an input span.
    memcpy(access_at(NAME, 12, W), u"C:\\a.", 12);
    CHECK(cch_api(ApiPathCchCanonicalize, (u64[]){NAME, 4, NAME}) == CchShort);
    CHECK(load(NAME + 8, 4) == '.');
    CHECK(!cch_api(ApiPathCchCanonicalize, (u64[]){NAME, 5, NAME}));
    CHECK(!load(NAME + 8, 4));
    text_work = 0;
}
