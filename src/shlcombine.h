// Lexical DOS/UNC combination for the legacy MAX_PATH functions only.
// Never feed a result to the volume without resolve_counted and broker checks.
static unsigned shl_prefix_end(const u16 *s, unsigned n) {
    if (shl_unc(s, n)) {
        unsigned root = shl_skip_root(s, n);
        return root > 2 && s[root - 1] == '\\' ? root - 1 : root;
    }
    if (shl_drive(s, n) >= 0)
        return 2;
    return 0;
}
static int shl_canonical(const u16 *s, unsigned n, ShellPath *out) {
    if (n >= ShellPathLimit)
        return 0;
    unsigned prefix = shl_prefix_end(s, n), used = prefix;
    int drive = shl_drive(s, n) >= 0;
    if (used < n && s[used] == '\\')
        ++used;
    unsigned floor = used;
    memcpy(out->s, s, used * 2);
    for (unsigned i = used; i < n;) {
        if (s[i] == '\\') {
            ++i;
            continue;
        }
        unsigned start = i;
        while (i < n && s[i] != '\\')
            ++i;
        unsigned length = i - start;
        if (length == 1 && s[start] == '.')
            continue;
        if (length == 2 && s[start] == '.' && s[start + 1] == '.') {
            while (used > floor && out->s[used - 1] != '\\')
                --used;
            if (used > floor)
                --used;
            continue;
        }
        if (used > floor)
            out->s[used++] = '\\';
        if (used + length >= ShellPathLimit)
            return 0;
        memcpy(out->s + used, s + start, length * 2);
        used += length;
    }
    if ((!used || (drive && used == 2) || (n && s[n - 1] == '\\' && out->s[used - 1] != '\\'))) {
        if (used + 1 >= ShellPathLimit)
            return 0;
        out->s[used++] = '\\';
    }
    out->s[used] = 0;
    out->n = used;
    return 1;
}
static int shl_join(ShellPath *dir, const ShellPath *file, int append, ShellPath *out) {
    const u16 *s = file->s;
    unsigned n = file->n, used = dir->n;
    if (append && !shl_unc(s, n))
        while (n && *s == '\\') {
            ++s;
            --n;
        }
    if (!used || shl_unc(s, n) || shl_drive(s, n) >= 0)
        return shl_canonical(s, n, out);
    if (n && s[0] == '\\')
        used = shl_prefix_end(dir->s, used);
    else if (n && dir->s[used - 1] != '\\') {
        if (used + 1 >= ShellPathLimit)
            return 0;
        dir->s[used++] = '\\';
    }
    if (n + used >= ShellPathLimit)
        return 0;
    memcpy(dir->s + used, s, 2 * n);
    return shl_canonical(dir->s, used + n, out);
}
