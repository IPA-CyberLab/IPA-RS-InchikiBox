#include "encoding.h"
// The broker receives canonical names relative to the private volume root.
// Event, pipe, service and device names retain their separate parsers.
static unsigned disk_fold(unsigned c) {
    return c >= 'A' && c <= 'Z' ? c + 32 : c;
}
static int disk_prefix(const Name *a, const Name *b, unsigned n) {
    for (unsigned i = 0; i < n; i++)
        if (disk_fold(a->ch[i]) != disk_fold(b->ch[i]))
            return 0;
    return 1;
}
static int same_disk_name(const Name *a, const Name *b) {
    unsigned n = units(a);
    return n == units(b) && disk_prefix(a, b, n);
}
static unsigned leaf_index(const Name *a) {
    unsigned i = units(a);
    while (i && a->ch[i - 1] != '\\')
        i--;
    return i;
}
static Name parent_name(const Name *path) {
    Name result = *path;
    unsigned n = leaf_index(path);
    result.ch[n ? n - 1 : 0] = 0;
    return result;
}
static int disk_component(const u16 *s, unsigned n, int pattern) {
    if (!n || s[n - 1] == '.' || s[n - 1] == ' ')
        return 0;
    unsigned stem = 0;
    for (unsigned i = 0; i < n; i++) {
        unsigned c = disk_fold(s[i]);
        if (c != '.' && stem == i)
            stem++;
        if (!((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '_' || c == '-' ||
              c == '.' || c == ' ' || c == '(' || c == ')' || c == '+' || c == '=' || c == '@' ||
              (pattern && (c == '*' || c == '?')) || (c >= 0x3000 && c <= 0x303f) ||
              (c >= 0x3041 && c <= 0x3096) || (c >= 0x30a1 && c <= 0x30fe) ||
              (c >= 0x4e00 && c <= 0x9fff) || (c >= 0xff10 && c <= 0xff19) ||
              (c >= 0xff21 && c <= 0xff3a) || (c >= 0xff41 && c <= 0xff5a) ||
              (c >= 0xff61 && c <= 0xff9f)))
            return 0;
    }
    while (stem && s[stem - 1] == ' ')
        stem--;
    if (stem == 3 || (stem == 4 && s[3] >= '1' && s[3] <= '9')) {
        const char *names[] = {"con", "prn", "aux", "nul", "com", "lpt"};
        for (unsigned i = stem == 3 ? 0 : 4; i < (stem == 3 ? 4u : 6u); i++)
            if (disk_fold(s[0]) == (unsigned)names[i][0] &&
                disk_fold(s[1]) == (unsigned)names[i][1] &&
                disk_fold(s[2]) == (unsigned)names[i][2])
                return 0;
    }
    return 1;
}
static int disk_name(Name *name, const u8 *p, unsigned length, int pattern) {
    if (!length || (length & 1) || length >= 2 * NameUnits)
        return 0;
    unsigned n = length / 2, begin = 0;
    for (unsigned i = 0; i < n; i++) {
        name->ch[i] = decode(p + 2 * i, 2);
        if (name->ch[i] == '\\') {
            if (!disk_component(name->ch + begin, i - begin, 0))
                return 0;
            begin = i + 1;
        }
    }
    name->ch[n] = 0;
    return disk_component(name->ch + begin, n - begin, pattern);
}
