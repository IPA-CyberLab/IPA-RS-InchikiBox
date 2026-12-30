// File.Version uses the fixed binary version, independent of the localized
// display string and of ProductVersion. Each decimal component is a WORD.
enum { MsiFileLanguages = 32 };
static unsigned msi_version_number(u16 *dest, unsigned pos, u16 value, u16 separator) {
    if (pos)
        dest[pos++] = separator;
    MsiCell word = {.integer = value};
    return pos + msi_text(&word, dest + pos, 5);
}
static u32 msi_languages(const u8 *bytes, VersionNode node, u16 *out, unsigned *length) {
    const MsiText path = MSI_LITERAL("\\VarFileInfo\\Translation");
    *length = 0;
    if (!version_lookup(bytes, &node, path.s, path.n))
        return 0;
    if (node.text || (node.count & 3))
        return 13;
    // Several code pages can refer to the same language. Never return
    // a partial list when the File table limit of this worker is exceeded.
    u16 ids[MsiFileLanguages];
    unsigned count = 0;
    for (unsigned i = 0; i < node.count; i += 4) {
        u16 id = decode(bytes + node.value + i, 2);
        unsigned k = 0;
        while (k < count && ids[k] != id)
            k++;
        if (k < count)
            continue;
        if (count == MsiFileLanguages)
            return 50;
        ids[count++] = id;
    }
    // The measured MSI result lists the first occurrence of each
    // language in reverse order. A later code page does not move it.
    while (count)
        *length = msi_version_number(out, *length, ids[--count], ',');
    return 0;
}
static u32 msi_file_version(const u64 *a, int wide) {
    if (!a[0] || (!a[2] && a[1]) || (!a[4] && a[3]))
        return 87;
    VersionNode node;
    const u8 *bytes = version_resource(a[0], wide, &node);
    if (!bytes) {
        switch (last_error) {
        case NoResourceData:
        case NoResourceType:
        case NoResourceName:
        case NoResourceLanguage:
            return 1006;
        default:
            return last_error;
        }
    }
    u16 version[4 * 6], languages[MsiFileLanguages * 6];
    unsigned length = 0, n = 0;
    if (a[4]) {
        u32 status = msi_languages(bytes, node, languages, &n);
        if (status)
            return status;
    }
    for (unsigned i = 0; i < 4; i++) {
        u16 word = decode(bytes + node.value + 8 + 2 * (i ^ 1), 2);
        length = msi_version_number(version, length, word, '.');
    }
    // A short first output still reports and fills the second one.
    u32 v = a[2] ? msi_copy_text(version, length, wide, a[1], a[2]) : 0;
    u32 l = a[4] ? msi_copy_text(languages, n, wide, a[3], a[4]) : 0;
    return v ? v : l;
}
