// Read PE32 and PE32+ linkage declarations without mapping an image or changing
// any loader state. No imports are called. An entry in our export table
// does not imply full support for all uses of that API.
#include "zeroregion.h"
// Optional wire suffix. Counts describe declarations, not approval.
// Absent lookups, nonzero binding fields, IAT gaps and IAT size
// mismatches are independent of name resolution.
enum {
    LinkMagic,
    LinkSectionAlign,
    LinkFileAlign,
    LinkSubsystem,
    LinkDllFlags,
    LinkDirs,
    LinkImportSize,
    LinkIatSize,
    LinkExceptionSize,
    LinkRelocSize,
    LinkTlsSize,
    LinkConfigSize,
    LinkZero,
    LinkDense,
    LinkImportFlags,
    LinkDebugSize,
    LinkLayoutWords
};
enum { LinkNoLookup = 1, LinkBound = 2, LinkIatOrder = 4, LinkIatLength = 8 };
enum { LinkSections = 96, LinkWords = 12, LinkBytes = 32768 };
enum {
    LinkPolicyWords = 12,
    LinkPolicyBytes = LinkBytes + (LinkLayoutWords + LinkPolicyWords) * 4
};
typedef struct {
    unsigned machine, length, image, sections, descriptors, symbols, missing, ordinal;
    unsigned delay, certificate, omitted, used;
    char names[LinkBytes - LinkWords * 4];
    unsigned layout[LinkLayoutWords];
    unsigned policy[LinkPolicyWords];
} LinkInventory;
typedef struct {
    unsigned va, extent, offset, size, flags;
} LinkSection;
typedef struct {
    void *source;
    int (*read)(void *, unsigned, void *, unsigned);
    int (*known)(const char *, const char *);
    int (*known_number)(const char *, unsigned);
    unsigned count;
    int policy;
    const char *direct_export;
    LinkSection section[LinkSections];
} LinkInput;
static int link_fetch(LinkInput *in, u64 rva, void *dest, unsigned size) {
    for (unsigned i = 0; i < in->count; i++) {
        const LinkSection *s = in->section + i;
        if (rva < s->va || rva - s->va >= s->extent)
            continue;
        unsigned at = rva - s->va;
        // This diagnostic accepts import declarations in data sections only.
        if ((s->flags & 0x20000000u) || at >= s->size || size > s->size - at)
            return 0;
        return in->read(in->source, s->offset + at, dest, size);
    }
    return 0;
}
static int link_word(LinkInput *in, u64 address, char *out, int module) {
    for (unsigned i = 0; i < 128; i++) {
        u8 c;
        if (!link_fetch(in, address + i, &c, 1))
            return 0;
        if (!c) {
            out[i] = 0;
            return i > 0;
        }
        if (module && c >= 'A' && c <= 'Z')
            c += 'a' - 'A';
        if ((c < 'a' || c > 'z') && (c < 'A' || c > 'Z') && (c < '0' || c > '9') && c != '_' &&
            c != '.' && c != '-' && (module || (c != '?' && c != '@' && c != '$')))
            return 0;
        out[i] = c;
    }
    return 0;
}
static void link_gap(LinkInventory *r, const char *module, const char *symbol) {
    r->missing++;
    if (sizeof r->names - r->used < 256) {
        r->omitted++;
        return;
    }
    while (*module)
        r->names[r->used++] = *module++;
    r->names[r->used++] = ' ';
    while (*symbol)
        r->names[r->used++] = *symbol++;
    r->names[r->used++] = '\n';
}
static int link_descriptors(LinkInput *in, LinkInventory *r, unsigned start, unsigned size,
                            unsigned iat_rva) {
    u64 iat_bytes = 0;
    unsigned *issues = &r->layout[LinkImportFlags];
    if (!start || !size) {
        if (iat_rva || r->layout[LinkIatSize])
            *issues |= LinkIatLength;
        return !start && !size;
    }
    if (start >= r->image || size > r->image - start)
        return 0;
    for (unsigned j = 0; j <= 128 && (j + 1) * 20 <= size; j++) {
        u8 entry[20];
        if (!link_fetch(in, start + j * 20, entry, 20))
            return 0;
        u32 table = decode(entry, 4), name = decode(entry + 12, 4), iat = decode(entry + 16, 4);
        if (!table && !name && !iat) {
            if (iat_bytes != r->layout[LinkIatSize])
                *issues |= LinkIatLength;
            return !decode(entry + 4, 8) && j;
        }
        if (iat != iat_rva + iat_bytes)
            *issues |= LinkIatOrder;
        if (decode(entry + 4, 8))
            *issues |= LinkBound;
        char module[128];
        if (j == 128 || !name || !iat || !link_word(in, name, module, 1))
            return 0;
        if (!table) {
            *issues |= LinkNoLookup;
            table = iat;
        }
        r->descriptors++;
        unsigned width = r->machine == 0x14c ? 4 : 8;
        u64 by_number = 1ull << (8 * width - 1);
        for (unsigned k = 0;; k++) {
            u8 raw[8];
            u64 delta = k * width;
            if (!link_fetch(in, (u64)table + delta, raw, width) ||
                (u64)iat + delta + width > r->image)
                return 0;
            u64 thunk = decode(raw, width);
            if (!thunk) {
                if (!k)
                    return 0;
                iat_bytes += delta + width;
                break;
            }
            if (++r->symbols > 2048)
                return 0;
            if (thunk & by_number) {
                if (!(thunk & 0xffff) || (thunk & ~(by_number | 0xffffull)))
                    return 0;
                r->ordinal++;
                if (in->known_number && in->known_number(module, thunk & 0xffff))
                    continue;
                char text[7] = {0}; // # plus the unsigned 16-bit ordinal
                unsigned at = sizeof text - 1, number = thunk & 0xffff;
                do {
                    text[--at] = '0' + number % 10;
                    number /= 10;
                } while (number);
                text[--at] = '#';
                link_gap(r, module, text + at);
            } else {
                char symbol[128];
                if (thunk > 0x7fffffffu || !link_fetch(in, thunk, raw, 2) ||
                    !link_word(in, thunk + 2, symbol, 0))
                    return 0;
                if (!in->known(module, symbol))
                    link_gap(r, module, symbol);
            }
        }
    }
    return 0;
}
#include "linkpolicy.h"
#include "linkexport.h"
// The read-only linkage report and VERSIONINFO lookup use the same
// physical section map. Parsing the map never resolves imports or maps code.
typedef struct {
    u8 bytes[264];
    unsigned directories, zero;
} LinkImageHeader;
static int link_header(LinkInput *in, unsigned length, LinkImageHeader *head) {
    u8 *h = head->bytes;
    if (length < sizeof head->bytes || !in->read(in->source, 0, h, 64) || decode(h, 2) != 0x5a4d)
        return 0;
    u32 pe = decode(h + 60, 4);
    if (pe < 64 || pe > length - sizeof head->bytes ||
        !in->read(in->source, pe, h, sizeof head->bytes) || decode(h, 4) != 0x4550)
        return 0;
    unsigned machine = decode(h + 4, 2);
    // An x86 DLL in a 64-bit package still uses the PE32 directory
    // offsets and four-byte lookup entries. This grants no execution.
    if (in->direct_export && (decode(h + 22, 2) & 0x2002) != 0x2002)
        return 0;
    int x86 = machine == 0x14c;
    unsigned nt = x86 ? 248 : 264;
    unsigned directories = nt - 16 * 8;
    if ((!x86 && machine != 0x8664 && machine != 0xaa64) || decode(h + 20, 2) != nt - 24 ||
        decode(h + 24, 2) != (x86 ? 0x10bu : 0x20bu) || decode(h + directories - 4, 4) != 16)
        return 0;
    head->directories = directories;
    head->zero = 0;
    in->count = decode(h + 6, 2);
    unsigned image = decode(h + 80, 4), headers = decode(h + 84, 4);
    if (!in->count || in->count > LinkSections || headers > length || headers > image ||
        (u64)pe + nt + 40 * in->count > headers)
        return 0;
    u8 row[40];
    for (unsigned i = 0; i < in->count; i++) {
        if (!in->read(in->source, pe + nt + i * 40, row, sizeof row))
            return 0;
        LinkSection *s = in->section + i;
        s->va = decode(row + 12, 4);
        s->size = decode(row + 16, 4);
        s->offset = decode(row + 20, 4);
        s->extent = decode(row + 8, 4);
        if (s->size > s->extent)
            s->extent = s->size;
        s->flags = decode(row + 36, 4);
        if (s->va < headers || s->va > image || s->extent > image - s->va ||
            (s->size &&
             (s->offset < headers || s->offset > length || s->size > length - s->offset)))
            return 0;
        u64 first;
        unsigned omitted = zero_region(s->va, s->extent, s->size, s->flags, &first);
        if (omitted > head->zero)
            head->zero = omitted;
        for (unsigned j = 0; j < i; j++) {
            const LinkSection *p = in->section + j;
            if ((s->va < p->va + p->extent && p->va < s->va + s->extent) ||
                (s->size && p->size && s->offset < p->offset + p->size &&
                 p->offset < s->offset + s->size))
                return 0;
        }
    }
    return 1;
}
static int link_inventory(LinkInput *in, unsigned length, LinkInventory *r) {
    LinkImageHeader head;
    if (!link_header(in, length, &head))
        return 0;
    u8 *h = head.bytes;
    unsigned directories = head.directories;
    memset(r, 0, sizeof *r);
    r->machine = decode(h + 4, 2);
    // A managed AnyCPU assembly can declare I386 without requiring an
    // x86 execution engine. Keep CLR images outside this native report.
    if (decode(h + directories + 14 * 8, 8))
        return 0;
    r->length = length;
    r->sections = in->count;
    r->image = decode(h + 80, 4);
    r->delay = decode(h + directories + 13 * 8 + 4, 4);
    r->certificate = decode(h + directories + 4 * 8 + 4, 4);
    u64 exports = decode(h + directories, 8);
    u64 debug = decode(h + directories + 6 * 8, 8);
    u64 config = decode(h + directories + 10 * 8, 8);
    unsigned *layout = r->layout, iat_rva = decode(h + directories + 12 * 8, 4);
    layout[LinkMagic] = decode(h + 24, 2);
    layout[LinkSectionAlign] = decode(h + 56, 4);
    layout[LinkFileAlign] = decode(h + 60, 4);
    layout[LinkSubsystem] = decode(h + 92, 2);
    layout[LinkDllFlags] = decode(h + 94, 2);
    for (unsigned i = 0; i < 16; i++)
        if (decode(h + directories + 8 * i, 8))
            layout[LinkDirs] |= 1u << i;
    const unsigned dirs[] = {1, 12, 3, 5, 9, 10};
    for (unsigned i = 0; i < sizeof dirs / sizeof dirs[0]; i++)
        layout[LinkImportSize + i] = decode(h + directories + 8 * dirs[i] + 4, 4);
    layout[LinkDebugSize] = decode(h + directories + 6 * 8 + 4, 4);
    unsigned import_rva = decode(h + directories + 8, 4), bytes = decode(h + directories + 12, 4);
    layout[LinkZero] = head.zero;
    layout[LinkDense] = r->image - layout[LinkZero];
    if (in->direct_export && !link_direct_export(in, exports, in->direct_export, r->machine))
        return 0;
    if (in->policy && !link_policy(in, r, exports, debug, config))
        return 0;
    return link_descriptors(in, r, import_rva, bytes, iat_rva);
}
