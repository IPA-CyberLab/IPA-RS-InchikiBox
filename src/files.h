// Private working directory for a single process. No host filesystem mapping.
enum { FileCount = 8, OpenCount = 32, FileBytes = 4096, NameBytes = 64, FirstFile = 16 };
typedef struct {
    char name[NameBytes];
    u8 data[FileBytes];
    u32 length;
} MemoryFile;
typedef struct {
    MemoryFile *file;
    u32 cursor, rights, share;
} OpenFile;
static MemoryFile files[FileCount];
static OpenFile opened[OpenCount];
static unsigned file_count, opens;

static OpenFile *find_file(u64 h) {
    if (h < FirstFile || h % 4 || (h - FirstFile) / 4 >= opens)
        return 0;
    OpenFile *o = &opened[(h - FirstFile) / 4];
    return o->file ? o : 0;
}
static int same_name(const char *a, const char *b) {
    while (*a && *a == *b) {
        a++;
        b++;
    }
    return *a == *b;
}
static u64 file_error(u32 e) {
    last_error = e;
    return ~0ul;
}
static u64 create_file(u64 path, u32 access, u32 share, u64 security, u32 mode, u32 flags,
                       u64 template) {
    // CREATE_ALWAYS and OPEN_EXISTING, plain synchronous disk files only.
    if (security || template || flags != 128 || (mode != 2 && mode != 3) || !access ||
        (access & 0x3fffffff) || (share & ~3u))
        fail("unsupported CreateFileW options", mode);
    u32 rights = (access >> 31) | ((access >> 29) & 2);
    if (mode == 2 && !(rights & 2))
        return file_error(AccessDenied);
    char name[NameBytes];
    unsigned n = 0;
    for (; n < NameBytes; n++) {
        unsigned c = load(path + n * 2, 2);
        if (c >= 'A' && c <= 'Z')
            c += 32;
        if (!c)
            break;
        if (!((c >= 'a' && c <= 'z') || (c >= '0' && c <= '9') || c == '.' || c == '_' || c == '-'))
            fail("unsupported filename character", c);
        name[n] = c;
    }
    if (!n || n == NameBytes || name[n - 1] == '.')
        fail("unsupported filename", n);
    name[n] = 0;
    unsigned stem = 0;
    while (name[stem] && name[stem] != '.')
        stem++;
    char end = name[stem];
    name[stem] = 0;
    if (same_name(name, "con") || same_name(name, "aux") || same_name(name, "prn") ||
        same_name(name, "nul") ||
        (stem == 4 && name[3] >= '1' && name[3] <= '9' &&
         ((name[0] == 'c' && name[1] == 'o' && name[2] == 'm') ||
          (name[0] == 'l' && name[1] == 'p' && name[2] == 't'))))
        fail("unsupported DOS device", path);
    name[stem] = end;
    unsigned i = 0;
    while (i < file_count && !same_name(files[i].name, name))
        i++;
    int exists = i < file_count;
    if (!exists && mode == 3)
        return file_error(2);
    if (i == FileCount || opens == OpenCount)
        fail("file quota", opens);
    MemoryFile *f = &files[i];
    // Check both directions before creating/truncating the file.
    for (unsigned j = 0; j < opens; j++) {
        OpenFile *other = &opened[j];
        if (other->file == f && ((rights & ~other->share) || (other->rights & ~share)))
            return file_error(32);
    }
    if (!exists) {
        for (unsigned j = 0; j <= n; j++)
            f->name[j] = name[j];
        file_count++;
    }
    if (mode == 2) {
        f->length = 0;
        last_error = exists ? 183 : 0;
    }
    opened[opens] = (OpenFile){f, 0, rights, share};
    return FirstFile + 4 * opens++;
}
static int file_io(OpenFile *o, int reading, u64 buffer, u32 n, u64 count) {
    if (!(o->rights & (reading ? 1 : 2)))
        return error(AccessDenied);
    MemoryFile *f = o->file;
    unsigned pos = o->cursor;
    if (reading) {
        unsigned remaining = pos < f->length ? f->length - pos : 0;
        if (n > remaining)
            n = remaining;
    } else if (n > FileBytes - pos)
        return error(112);
    if (n) {
        u8 *p = access_at(buffer, n, reading ? W : R);
        if (reading) {
            for (unsigned i = 0; i < n; i++)
                p[i] = f->data[pos + i];
        } else {
            while (f->length < pos)
                f->data[f->length++] = 0;
            for (unsigned i = 0; i < n; i++)
                f->data[pos + i] = p[i];
            if (pos + n > f->length)
                f->length = pos + n;
        }
        o->cursor += n;
    }
    save(count, 4, n);
    return 1;
}
