#include "../src/linux.h"
#include "../src/bytes.h"
#include "../src/shlparts.h"
#include "../src/shlcombine.h"
#define CHECK(x)                                                                                   \
    do {                                                                                           \
        if (!(x))                                                                                  \
            quit(1 + __LINE__ % 253);                                                              \
    } while (0)
// Vary every component boundary and check indices against counted storage.
// The character immediately after the end is deliberately not a terminator.
static void bounds(const u16 *s, unsigned n) {
    ShellPath normalized;
    CHECK(shl_canonical(s, n, &normalized) && normalized.n < ShellPathLimit &&
          normalized.s[normalized.n] == 0);
    unsigned cut = shl_parent(s, n), root = shl_to_root(s, n);
    CHECK(cut <= n && root <= n);
    CHECK(shl_to_root(s, root) == root);
    CHECK(shl_leaf(s, n) <= n);
    unsigned ext = shl_extension(s, n);
    CHECK(ext == n || (ext < n && s[ext] == '.'));
    CHECK(shl_next(s, n) <= n && shl_skip_root(s, n) <= n);
    CHECK(shl_arguments(s, n) <= n);
    CHECK(!shl_unc(s, n) || (!shl_relative(s, n) && !shl_spec(s, n)));
}
static void explore(u16 *s, unsigned n) {
    const u16 alphabet[] = u"a.:\\/ \"";
    s[n] = 0xffff;
    bounds(s, n);
    if (n < 6)
        for (unsigned i = 0; i < 7; ++i) {
            s[n] = alphabet[i];
            explore(s, n + 1);
        }
}
static void join(ShellPath dir, ShellPath file, int append, const u16 *expected) {
    ShellPath out;
    CHECK(shl_join(&dir, &file, append, &out));
    unsigned i = 0;
    while (expected[i]) {
        CHECK(i < out.n && out.s[i] == expected[i]);
        ++i;
    }
    CHECK(out.n == i && !out.s[i]);
}
#define PART(text)                                                                                 \
    (ShellPath) {                                                                                  \
        text, sizeof(text) / 2 - 1                                                                 \
    }
void boot(void) {
    join(PART(u"C:\\表\\一"), PART(u"..\\二\\a"), 0, u"C:\\表\\二\\a");
    join(PART(u"C:\\one"), PART(u"\\a"), 0, u"C:\\a");
    join(PART(u"C:\\one"), PART(u"\\a"), 1, u"C:\\one\\a");
    join(PART(u"C:\\one"), PART(u"D:\\two\\."), 0, u"D:\\two");
    join(PART(u""), PART(u"C:\\..\\..\\a"), 0, u"C:\\a");
    join(PART(u"\\\\box\\docs\\one"), PART(u"..\\..\\a"), 0, u"\\\\box\\docs\\a");
    join(PART(u"\\\\box\\docs\\one"), PART(u"\\two"), 0, u"\\\\box\\docs\\two");
    ShellPath a, b = PART(u"x"), out;
    a.n = ShellPathLimit - 2;
    for (unsigned i = 0; i < a.n; ++i)
        a.s[i] = 'q';
    CHECK(!shl_join(&a, &b, 0, &out));
    --a.n;
    CHECK(shl_join(&a, &b, 0, &out) && out.n == ShellPathLimit - 1);
    u16 s[ShellPathLimit];
    explore(s, 0);
    for (unsigned i = 0; i < ShellPathLimit; ++i)
        s[i] = i & 1 ? '\\' : 0x8868;
    bounds(s, ShellPathLimit - 1);
    CHECK(shl_drive(u"c:\\", 3) == 2 && shl_drive(u"C", 1) == -1);
    CHECK(shl_leaf(u"C:\\表\\a.x", 8) == 5 && shl_extension(u"C:\\表\\a.x", 8) == 6);
    CHECK(shl_spec(u"表.x", 3) && shl_relative(u"表.x", 3));
    CHECK(shl_skip_root(u"\\\\box\\drive\\a", 13) == 12);
    CHECK(shl_skip_root(u"\\a", 2) == 1);
    CHECK(shl_skip_root(u"\\\\box", 5) == 5);
    CHECK(shl_skip_root(u"\\\\box\\drive", 11) == 11);
    CHECK(shl_to_root(u"C:leaf", 6) == 2 && !shl_root(u"C:", 2));
    CHECK(shl_to_root(u"C:\\a\\b", 6) == 3 && shl_parent(u"C:\\a\\b", 6) == 4);
    CHECK(shl_arguments(u"\"a b\" x", 7) == 6);
    quit(0);
}
