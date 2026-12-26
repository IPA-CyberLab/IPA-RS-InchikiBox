#pragma once
// A counted sequence of UTF-16LE name=value records. Both sides of the
// channel check it independently before using offsets or transferring handles.
enum { EnvBytes = 2048 };
typedef struct {
    unsigned start, separator, next;
} Variable;
static unsigned env_lower(unsigned c) {
    if ((c >= 'A' && c <= 'Z') || (c >= 0xff21 && c <= 0xff3a))
        return c + 32;
    return c;
}
static int env_order(const u8 *a, unsigned an, const u8 *b, unsigned bn) {
    for (unsigned i = 0; i < an && i < bn; i += 2) {
        unsigned x = env_lower(decode(a + i, 2)), y = env_lower(decode(b + i, 2));
        if (x != y)
            return x < y ? -1 : 1;
    }
    return an == bn ? 0 : an < bn ? -1 : 1;
}
static int env_record(const u8 *block, unsigned n, unsigned start, Variable *out) {
    unsigned separator = start;
    for (unsigned i = start; i + 2 <= n; i += 2) {
        unsigned c = decode(block + i, 2);
        if (c == '=' && separator == start) {
            if (i == start)
                return 0;
            separator = i;
        }
        if (!c) {
            if (separator == start)
                return 0;
            *out = (Variable){start, separator, i + 2};
            return 1;
        }
    }
    return 0;
}
static int valid_environment(const u8 *block, unsigned n) {
    if ((n & 1) || n < 4 || n > EnvBytes || decode(block + n - 4, 4))
        return 0;
    if (n == 4)
        return 1;
    Variable last = {0};
    while (last.next < n - 2) {
        Variable cur;
        if (!env_record(block, n - 2, last.next, &cur))
            return 0;
        if (last.next && env_order(block + last.start, last.separator - last.start,
                                   block + cur.start, cur.separator - cur.start) >= 0)
            return 0;
        last = cur;
    }
    return last.next == n - 2;
}
