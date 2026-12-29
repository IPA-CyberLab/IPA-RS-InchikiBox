// The resource tree contains offsets relative to the directory root. Only
// the payload address in a data entry is a module-relative RVA. Validate
// all three levels once after loader fixups, before exposing any handles.
enum { ResourceNodes = 4096, ResourceNameUnits = 127, StringType = 6 };
#define ResourceFlag 0x80000000u
typedef struct {
    u32 first, end;
} ResourceSpan;
typedef struct {
    const u8 *base;
    unsigned rva, size, nodes, metadata_end, data_start;
    // The root has one span. Each counted child contributes exactly
    // one directory or data entry, independent of the RVA or payload size.
    unsigned spans;
    ResourceSpan used[ResourceNodes + 1];
} ResourceCheck;
static unsigned resource_count(const u8 *table) {
    return decode(table + 12, 2) + decode(table + 14, 2);
}
static const u8 *resource_range(ResourceCheck *check, u32 pos, unsigned n) {
    if (pos > check->size || n > check->size - pos)
        fail("resource bounds", pos);
    if (pos + n > check->metadata_end)
        check->metadata_end = pos + n;
    return check->base + pos;
}
// Sorted, disjoint, half-open byte intervals. A name need only probe
// the first entry whose end is past its start, even at a half-word offset.
static unsigned resource_slot(const ResourceCheck *check, unsigned first) {
    unsigned low = 0, high = check->spans;
    while (low < high) {
        unsigned mid = low + (high - low) / 2;
        if (check->used[mid].end <= first)
            low = mid + 1;
        else
            high = mid;
    }
    return low;
}
static void resource_words(ResourceCheck *check, u32 pos, unsigned n) {
    if (pos & 3)
        fail("resource alignment", pos);
    resource_range(check, pos, n);
    unsigned at = resource_slot(check, pos);
    if (at < check->spans && check->used[at].first < pos + n)
        fail("overlapping resource metadata", pos);
    if (check->spans >= ResourceNodes + 1)
        fail("resource metadata quota", pos);
    if (at < check->spans)
        memmove(check->used + at + 1, check->used + at,
                (check->spans - at) * sizeof(*check->used));
    check->used[at] = (ResourceSpan){pos, pos + n};
    ++check->spans;
}
static void string_block(const u8 *p, unsigned size) {
    // A STRINGTABLE block has exactly sixteen counted UTF-16 strings.
    unsigned at = 0;
    for (unsigned i = 0; i < 16; i++) {
        if (at + 2 > size)
            fail("short resource string block", i);
        at += 2 + 2 * decode(p + at, 2);
        if (at > size)
            fail("resource string length", i);
    }
    if (at != size)
        fail("trailing resource string bytes", size - at);
}
static int ordered_names(const u8 *a, const u8 *b) {
    unsigned n = decode(a, 2), m = decode(b, 2);
    for (unsigned i = 0; i < n && i < m; i++) {
        u16 x = decode(a + 2 + i * 2, 2), y = decode(b + 2 + i * 2, 2);
        if (x != y)
            return x < y;
    }
    return n < m;
}
static void resource_tree(ResourceCheck *check, unsigned pos, unsigned level, u32 type,
                          int names_only) {
    if (pos & 3)
        fail("resource alignment", pos);
    const u8 *table = resource_range(check, pos, 16);
    unsigned count = resource_count(table), names = decode(table + 12, 2);
    if (!names_only) {
        if (!count || count > ResourceNodes - check->nodes || decode(table, 4) ||
            (level == 2 && names))
            fail("invalid resource directory", pos);
        check->nodes += count;
        resource_words(check, pos, 16 + 8 * count);
    }
    const u8 *last = 0;
    u32 prior = 0;
    for (unsigned i = 0; i < count; i++) {
        const u8 *row = table + 16 + i * 8;
        u32 key = decode(row, 4), next = decode(row + 4, 4);
        if ((key >> 31) != (i < names) || (next >> 31) != (level < 2))
            fail("resource name or level flag", pos);
        if (i < names) {
            unsigned at = key & ~ResourceFlag;
            const u8 *s = resource_range(check, at, 2);
            unsigned units = decode(s, 2);
            if ((at & 1) || !units || units > ResourceNameUnits)
                fail("invalid resource name", at);
            unsigned end = at + 2 + units * 2;
            resource_range(check, at, end - at);
            if (names_only) {
                // A name may be interned by several tables. Never allow
                // the string to alias a directory or a data entry.
                unsigned slot = resource_slot(check, at);
                if (slot < check->spans && check->used[slot].first < end)
                    fail("overlapping resource name", at);
                for (unsigned j = at + 2; j < end; j += 2) {
                    if (!decode(check->base + j, 2))
                        fail("embedded NUL in resource name", j);
                }
                if (last && !ordered_names(last, s))
                    fail("unsorted resource names", at);
                last = s;
            }
        } else if (key > 65535 || (i > names && key <= prior))
            fail("invalid or unsorted resource ID", key);
        prior = key;
        if (level < 2) {
            resource_tree(check, next & ~ResourceFlag, level + 1, level ? type : key, names_only);
        } else if (!names_only) {
            resource_words(check, next, 16);
            const u8 *info = check->base + next;
            u32 rva = decode(info, 4), bytes = decode(info + 4, 4);
            if (rva < check->rva || rva - check->rva > check->size ||
                bytes > check->size - (rva - check->rva) || !bytes || decode(info + 12, 4))
                fail("resource payload bounds", rva);
            unsigned offset = rva - check->rva;
            if (offset < check->data_start)
                check->data_start = offset;
            if (type == StringType)
                string_block(check->base + offset, bytes);
        }
    }
}
static void validate_resources(Module *m) {
    unsigned rva = m->dir[2], size = m->size[2];
    if (!size)
        return;
    // The payload limit is independent of the metadata entry count.
    if (size > ImageLimit)
        fail("resource directory quota", size);
    if ((rva & 3) || rva >= m->extent || size > m->extent - rva)
        fail("resource section bounds", rva);
    for (unsigned i = rva / Page; i <= (rva + size - 1) / Page; i++)
        if (image_mode(m, i) != R)
            fail("resource section must be read-only", i);
    ResourceCheck check;
    check.base = image_table(m, rva, size);
    check.rva = rva;
    check.size = check.data_start = size;
    check.nodes = check.spans = check.metadata_end = 0;
    resource_tree(&check, 0, 0, 0, 0);
    if (check.metadata_end > check.data_start)
        fail("resource payload overlaps metadata", check.data_start);
    resource_tree(&check, 0, 0, 0, 1);
}
