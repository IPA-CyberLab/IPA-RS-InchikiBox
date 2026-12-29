// Enumeration state belongs to a file object, not to its Win32 handle.
// Each reply is made from one broker-side view of the current directory.
// The worker supplies the byte limit and never sends a destination pointer.
enum {
    ScanRestart = 1,
    ScanSingle = 2,
    ScanOverflow = 0x80000005u,
    ScanEnd = 0x80000006u,
    ScanEmpty = 0xc000000fu,
    ScanShort = 0xc0000004u
};
static unsigned directory_header(unsigned kind) {
    switch (kind) {
    case 1:
        return 64;
    case 2:
        return 68;
    case 3:
        return 94;
    case 12:
        return 12;
    case 37:
        return 104;
    case 38:
        return 80;
    case 60:
        return 88;
    default:
        return 0;
    }
}
// A single entry always fits the wire. Continue larger scans from the
// last complete name using the existing handle cursor.
_Static_assert(104 + 2 * (NameUnits - 1) <= FileBytes, "directory entry fits one RPC");
typedef struct {
    const MemoryFile *file;
    const u16 *name;
} Candidate;
static int directory_before(const u16 *left, const u16 *right) {
    for (unsigned i = 0;; i++) {
        unsigned a = disk_fold(left[i]), b = disk_fold(right[i]);
        if (a != b)
            return a < b;
        if (!a)
            return 0;
    }
}
static unsigned directory_entries(Candidate *out, const MemoryFile *dir) {
    Name parent = parent_name(&dir->name);
    out[0] = (Candidate){dir, u"."};
    out[1] = (Candidate){parent.ch[0] ? find_disk(&parent) : &volume_root_file, u".."};
    unsigned n = 2;
    for (unsigned i = 0; i < file_count; i++) {
        const MemoryFile *f = files + i;
        Name prefix = parent_name(&f->name);
        if (f->pending || !same_disk_name(&prefix, &dir->name))
            continue;
        const u16 *leaf = f->name.ch + leaf_index(&f->name);
        unsigned j = n++;
        while (j && directory_before(leaf, out[j - 1].name)) {
            out[j] = out[j - 1];
            j--;
        }
        out[j] = (Candidate){f, leaf};
    }
    return n;
}
static void directory_record(u8 *row, unsigned kind, unsigned header, const Candidate *item,
                             unsigned bytes) {
    const MemoryFile *f = item->file;
    memset(row, 0, header);
    if (kind == 12)
        encode(row + 8, 4, bytes);
    else {
        disk_times(row + 8, f);
        encode(row + 32, 8, f->changed);
        encode(row + 40, 8, f->length);
        encode(row + 48, 8, stream_allocation(f, &f->name));
        encode(row + 56, 4, file_flags(f));
        encode(row + 60, 4, bytes);
        if (kind == 37 || kind == 38 || kind == 60)
            encode(row + (kind == 37 ? 96 : 72), 8, f->identity);
    }
    memcpy(row + header, item->name, bytes);
}
static u32 enumerate_directory(unsigned owner, Message *m, unsigned n) {
    unsigned kind = m->a, flags = m->b, capacity = m->c;
    unsigned header = directory_header(kind);
    if (capacity > FileBytes)
        capacity = FileBytes;
    if (!header || (flags & ~(ScanSingle | ScanRestart)))
        return 0xc00000bbu;
    unsigned align = kind == 12 ? 4 : 8;
    if (capacity < ((header + 2 + align - 1) & ~(align - 1)))
        return ScanShort;
    Handle *h = lookup(owner, m->value);
    if (!h || !h->file)
        return 0xc0000008u;
    if (!(h->rights & 1))
        return 0xc0000022u;
    if (!h->cursor || !h->file->directory)
        return 0xc000000du;
    DirectoryCursor *c = &h->cursor->scan;
    int first = !c->pattern.ch[0];
    // A supplied expression takes effect at a restart. Otherwise the
    // previous pattern remains active across queries and duplicates.
    if (first || ((flags & ScanRestart) && n)) {
        if (n) {
            Name pattern = {0};
            if (!disk_name(&pattern, m->data, n, 1) || leaf_index(&pattern))
                return 0xc0000033u;
            c->pattern = pattern;
        } else
            c->pattern.ch[0] = '*';
    }
    if (flags & ScanRestart)
        c->after.ch[0] = 0;
    Candidate entries[PackageEntries + 2];
    unsigned count = directory_entries(entries, h->file);
    unsigned previous = 0;
    for (unsigned i = 0; i < count; i++) {
        const u16 *name = entries[i].name;
        if (!directory_before(c->after.ch, name) || !disk_match(c->pattern.ch, name))
            continue;
        unsigned length = 0;
        while (name[length])
            length++;
        unsigned bytes = length * 2, start = (m->n + 7) & ~7u, end = start + header + bytes;
        if (end > capacity) {
            if (m->n) {
                // NTFS consumes the virtual parent when only the dot
                // entry fits in a multi-entry query. A single-entry query
                // stops before visiting the parent.
                if (name[0] == '.' && name[1] == '.' && !name[2])
                    memcpy(c->after.ch, name, bytes + 2);
                break;
            }
            // Returning a prefix does not consume this entry. Retrying
            // with a larger buffer must yield its full name.
            directory_record(m->data, kind, header, entries + i, bytes);
            m->n = capacity;
            return ScanOverflow;
        }
        if (m->n) {
            memset(m->data + m->n, 0, start - m->n);
            encode(m->data + previous, 4, start - previous);
        }
        directory_record(m->data + start, kind, header, entries + i, bytes);
        memcpy(c->after.ch, name, bytes + 2);
        previous = start;
        m->n = end;
        if (flags & ScanSingle)
            break;
    }
    return m->n ? 0 : first ? ScanEmpty : ScanEnd;
}
static void directory_request(unsigned owner, Message *m) {
    unsigned length = m->n;
    m->n = 0;
    m->value = enumerate_directory(owner, m, length);
}
