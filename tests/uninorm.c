// Fast unit cases in CI. With one argument, read a separately verified
// Unicode 17 NormalizationTest.txt on stdin and check every invariant.
#include "../src/linux.h"
#include "../src/bytes.h"
#include "../src/uninorm.h"
static Normalization work;
static unsigned row, source, form;
static void number(unsigned n) {
    char out[12];
    unsigned i = sizeof out;
    do {
        out[--i] = '0' + n % 10;
        n /= 10;
    } while (n);
    call(Write, 2, out + i, sizeof out - i);
}
#define PRINT(s) call(Write, 2, s, sizeof(s) - 1)
static _Noreturn void failure(unsigned line) {
    PRINT("normalization failure at C line ");
    number(line);
    PRINT(", case ");
    number(row);
    PRINT(", column ");
    number(source + 1);
    PRINT(", form ");
    number(form);
    PRINT("\n");
    quit(1);
}
#define CHECK(expr)                                                                                \
    do {                                                                                           \
        if (!(expr))                                                                               \
            failure(__LINE__);                                                                     \
    } while (0)
typedef struct {
    u32 cp[64];
    unsigned count;
} Sequence;
static void compare(const Sequence *in, const Sequence *expected) {
    unsigned n = 0;
    for (unsigned i = 0; i < in->count; i++)
        CHECK(norm_expand(work.points, &n, in->cp[i], form >= 5));
    n = norm_finish(&work, n, form & 1);
    CHECK(n == expected->count);
    for (unsigned i = 0; i < n; i++)
        CHECK(work.points[i] == expected->cp[i]);
}
static void check_row(const Sequence *columns) {
    for (source = 0; source < 5; source++) {
        for (unsigned i = 0; i < 4; i++) {
            form = (i < 2 ? 1 : 5) + (i & 1);
            compare(columns + source, columns + ((source >= 3 || i >= 2) ? 3 : 1) + (i & 1));
        }
    }
}
static void small(void) {
    static const Sequence kana[5] = {{{0xff76, 0xff9e}, 2},
                                     {{0xff76, 0xff9e}, 2},
                                     {{0xff76, 0xff9e}, 2},
                                     {{0x30ac}, 1},
                                     {{0x30ab, 0x3099}, 2}};
    check_row(kana);
    static const Sequence end[5] = {{{0xd7a3}, 1},
                                    {{0xd7a3}, 1},
                                    {{0x1112, 0x1175, 0x11c2}, 3},
                                    {{0xd7a3}, 1},
                                    {{0x1112, 0x1175, 0x11c2}, 3}};
    check_row(end);
    // Equal classes block composition. The first mark cannot be composed.
    Sequence blocked = {{'A', 0x0305, 0x0301}, 3};
    form = 1;
    compare(&blocked, &blocked);
    Sequence nonstarter = {{0x0315, 0x0300, 0x0316, 0x0301}, 4};
    Sequence sorted = {{0x0316, 0x0300, 0x0301, 0x0315}, 4};
    compare(&nonstarter, &sorted);
    // Each pair has the same composition. A newly inserted, earlier-class
    // mark exposes an intermediate starter only in the second ordering.
    for (unsigned reverse = 0; reverse < 2; reverse++) {
        unsigned size = 0;
        CHECK(norm_expand(work.points, &size, 'e', 0));
        CHECK(norm_expand(work.points, &size, reverse ? 0x302 : 0x323, 0));
        CHECK(norm_expand(work.points, &size, reverse ? 0x323 : 0x302, 0));
        CHECK(size == 3);
        for (unsigned i = 0; i < size; i++)
            work.source[i] = i;
        NormShift shift;
        CHECK(norm_compact(&work, size, 1, &shift) == 1 && work.points[0] == 0x1ec7);
        if (reverse)
            CHECK(!shift.at && shift.origin == 2 && shift.base == 0x1eb9 && shift.accent == 0x302);
        else
            CHECK(!shift.accent);
    }
    // Long reversed class runs, stably sorted at the exact workspace boundary.
    unsigned n = 0;
    for (unsigned i = 0; i < NormScalars; ++i)
        CHECK(norm_expand(work.points, &n, i % 2 ? 0x0300 : 0x0315, 0));
    for (unsigned i = 0; i < n; ++i)
        work.source[i] = i + NormScalars;
    CHECK(!norm_expand(work.points, &n, 'Z', 0));
    CHECK(norm_finish(&work, n, 1) == NormScalars);
    for (unsigned i = 0; i < n; ++i) {
        CHECK(work.points[i] == (i < n / 2 ? 0x0300u : 0x0315u));
        unsigned origin = i < n / 2 ? i * 2 + 1 : (i - n / 2) * 2;
        CHECK(work.source[i] == NormScalars + origin);
    }
    n = NormScalars - 2;
    CHECK(!norm_expand(work.points, &n, 0xd7a3, 1));
    CHECK(n == NormScalars - 2);
}
static u8 specific[0x110000 / 8], input[4096];
static int next(void) {
    static unsigned position, size;
    if (position == size) {
        long n = call(Read, 0, input, sizeof input);
        CHECK(n >= 0);
        if (!n)
            return -1;
        size = n;
        position = 0;
    }
    return input[position++];
}
static void consume_line(void) {
    int ch;
    while ((ch = next()) != '\n' && ch >= 0) {
    }
}
static void conformance(void) {
    unsigned part = ~0u;
    for (;;) {
        int c = next();
        if (c < 0)
            break;
        if (c == '\n')
            continue;
        if (c == '@') {
            CHECK(next() == 'P' && next() == 'a' && next() == 'r' && next() == 't');
            part = next() - '0';
            CHECK(part <= 5);
            consume_line();
            continue;
        }
        if (c == '#') {
            consume_line();
            continue;
        }
        Sequence columns[5] = {0};
        row++;
        for (unsigned i = 0; i < 5; i++) {
            do {
                CHECK(columns[i].count < 64);
                u32 cp = 0;
                do {
                    CHECK((c >= '0' && c <= '9') || (c >= 'A' && c <= 'F'));
                    cp = cp * 16 + (c >= 'A' ? c - 'A' + 10 : c - '0');
                    CHECK(cp <= 0x10ffff);
                    c = next();
                } while (c != ';' && c != ' ');
                columns[i].cp[columns[i].count++] = cp;
                if (c == ';')
                    break;
                c = next();
            } while (1);
            if (i < 4)
                c = next();
        }
        if (part == 1) {
            CHECK(columns[0].count == 1);
            unsigned cp = columns[0].cp[0];
            specific[cp / 8] |= 1u << (cp % 8);
        }
        check_row(columns);
        consume_line();
    }
    CHECK(row == 20034 && part == 5);
    PRINT("Unicode 17.0.0 rows ");
    number(row);
    PRINT(", conversions ");
    number(row * 20);
    unsigned total = 0;
    for (row = 0; row <= 0x10ffff; row++) {
        if ((row >= 0xd800 && row <= 0xdfff) || (specific[row / 8] & (1u << (row % 8))))
            continue;
        Sequence cp = {{row}, 1};
        for (form = 1; form <= 6; form++) {
            if (form == 3 || form == 4)
                continue;
            compare(&cp, &cp);
            total++;
        }
    }
    PRINT(", remaining scalar identity checks ");
    number(total);
    PRINT("\n");
}
void boot(long *args) {
    small();
    if (args[0] == 2)
        conformance();
    quit(0);
}
