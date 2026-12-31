// Counted UTF-16 shell strings. These operations neither open nor authorize
// paths. In particular a UNC prefix here does not designate an SMB endpoint.
enum { ShellPathLimit = 260 };
typedef struct {
    u16 s[ShellPathLimit];
    unsigned n;
} ShellPath;
static int shl_drive(const u16 *s, unsigned n) {
    if (n < 2 || s[1] != ':')
        return -1;
    unsigned c = s[0] | 32;
    return c >= 'a' && c <= 'z' ? (int)(c - 'a') : -1;
}
static int shl_relative(const u16 *s, unsigned n) {
    return !n || (s[0] != '\\' && (n < 2 || s[1] != ':'));
}
static int shl_spec(const u16 *s, unsigned n) {
    for (unsigned i = 0; i < n; ++i)
        if (s[i] == '\\' || s[i] == ':')
            return 0;
    return 1;
}
static int shl_unc(const u16 *s, unsigned n) {
    return n >= 2 && s[0] == '\\' && s[1] == '\\';
}
static int shl_root(const u16 *s, unsigned n) {
    if (n == 1 && s[0] == '\\')
        return 1;
    if (n == 3 && shl_drive(s, n) >= 0 && s[2] == '\\')
        return 1;
    if (!shl_unc(s, n))
        return 0;
    unsigned separators = 0;
    for (unsigned i = 2; i < n; ++i)
        if (s[i] == '\\' && ++separators == 2)
            return 0;
    return 1;
}
// A zero result denotes no root to skip, distinct from an end pointer.
static unsigned shl_skip_root(const u16 *s, unsigned n) {
    if (n >= 3 && shl_drive(s, n) >= 0 && s[2] == '\\')
        return 3;
    if (shl_unc(s, n)) {
        unsigned separators = 0;
        for (unsigned i = 2; i < n; ++i)
            if (s[i] == '\\' && ++separators == 2)
                return i + 1;
        return n;
    }
    return n && s[0] == '\\' ? 1 : 0;
}
static unsigned shl_next(const u16 *s, unsigned n) {
    unsigned i = 0;
    while (i < n && s[i] != '\\')
        ++i;
    if (i < n)
        ++i;
    if (i < n && s[i] == '\\')
        ++i;
    return i;
}
static unsigned shl_leaf(const u16 *s, unsigned n) {
    unsigned leaf = 0;
    for (unsigned i = 0; i + 1 < n; ++i)
        if ((s[i] == '\\' || s[i] == '/' || s[i] == ':') && s[i + 1] != '\\' && s[i + 1] != '/')
            leaf = i + 1;
    return leaf;
}
static unsigned shl_extension(const u16 *s, unsigned n) {
    unsigned extension = n;
    for (unsigned i = 0; i < n; ++i) {
        if (s[i] == '.')
            extension = i;
        if (s[i] == '\\' || s[i] == ' ')
            extension = n;
    }
    return extension;
}
// Keep a drive or leading backslash, even when removing its only leaf.
static unsigned shl_parent(const u16 *s, unsigned n) {
    unsigned cut = 0, i = 0;
    while (i < n && s[i] == '\\')
        cut = ++i;
    for (; i < n; ++i) {
        if (s[i] == '\\')
            cut = i;
        if (s[i] == ':') {
            cut = i + 1;
            if (cut < n && s[cut] == '\\')
                cut = ++i + 1;
        }
    }
    return cut;
}
static unsigned shl_to_root(const u16 *s, unsigned n) {
    while (!shl_root(s, n)) {
        unsigned cut = shl_parent(s, n);
        if (cut >= n)
            break;
        n = cut;
    }
    return n;
}
static unsigned shl_arguments(const u16 *s, unsigned n) {
    int quoted = 0;
    for (unsigned i = 0; i < n; ++i) {
        if (s[i] == '"')
            quoted = !quoted;
        if (!quoted && s[i] == ' ')
            return i + 1;
    }
    return n;
}
