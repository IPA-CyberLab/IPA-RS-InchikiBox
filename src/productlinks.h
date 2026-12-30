// Optional records for one scoped product. A component carries its
// normalized GUID (16 bytes) and a relative key path. Feature names are
// case sensitive. No pointer, handle or native struct is persisted.
enum {
    LinkFile = 1,
    LinkFolder,
    LinkLocal,
    LinkAbsent,
    LinkRegistry,
    LinkHeader = 10,
    LinkStates = 64,
    LinkFeatures = 16
};
_Static_assert(ProductBytes + LinkStates + LinkLimit + LinkHeader <= FileBytes, "product reply");
static const u8 links_marker[8] = {'I', 'B', 'L', 'I', 'N', 'K', 0, 1};
typedef struct {
    unsigned kind, parent;
    u8 code[16];
    Name name;
    unsigned root;
    Name value;
} ProductLink;
static int product_component(unsigned kind) {
    return kind == LinkFile || kind == LinkFolder || kind == LinkRegistry;
}
static unsigned product_link_header(unsigned kind) {
    return kind == LinkRegistry ? 20 : product_component(kind) ? 18 : 2;
}
static int product_code(const Name *id, u8 *bytes) {
    if (!product_guid(id))
        return 0;
    unsigned at = 0;
    for (unsigned i = 1; i < 37; i++) {
        unsigned c = id->ch[i];
        if (c == '-')
            continue;
        unsigned value = c <= '9' ? c - '0' : c - 'A' + 10;
        if (at & 1)
            bytes[at / 2] |= value;
        else
            bytes[at / 2] = value << 4;
        at++;
    }
    return at == 32;
}
static int product_feature(const Name *name) {
    unsigned n = units(name);
    if (!n || n > 38)
        return 0;
    for (unsigned i = 0; i < n; i++) {
        u16 c = name->ch[i];
        if ((c < 'A' || c > 'Z') && (c < 'a' || c > 'z') && c != '_' &&
            (!i || (c != '.' && (c < '0' || c > '9'))))
            return 0;
    }
    return 1;
}
static int product_link_read(const ProductLinks *links, unsigned *at, ProductLink *entry) {
    if (links->n > LinkLimit || *at > links->n || links->n - *at < 2)
        return 0;
    const u8 *src = links->bytes + *at;
    // Bits 3..7 carry a one-based feature parent index. Zero is
    // the original encoding, a root feature or any component.
    unsigned kind = src[0] & 7, parent = src[0] >> 3, length = src[1];
    unsigned header = product_link_header(kind);
    if (parent && (product_component(kind) || parent > LinkFeatures))
        return 0;
    if (!kind || kind > LinkRegistry || !length || length >= NameUnits ||
        links->n - *at < header + length * 2)
        return 0;
    *entry = (ProductLink){.kind = kind, .parent = parent};
    if (kind == LinkRegistry) {
        Name path;
        unsigned bytes = src[19] * 2;
        entry->root = src[18];
        memcpy(entry->code, src + 2, 16);
        if (header + 2 * length + bytes > links->n - *at ||
            ((entry->root & RegKeyOnly) && bytes) ||
            !registry_name(&entry->name, src + header, 2 * length, 1) ||
            !registry_name(&entry->value, src + header + 2 * length, bytes, 0) ||
            !product_reg_path(&path, entry->root, &entry->name))
            return 0;
        *at += bytes;
    } else if (kind <= LinkFolder) {
        memcpy(entry->code, src + 2, 16);
        if (!disk_name(&entry->name, src + header, length * 2, 0) ||
            same_disk_name(&entry->name, &product_cache))
            return 0;
    } else {
        for (unsigned i = 0; i < length; i++)
            entry->name.ch[i] = decode(src + header + 2 * i, 2);
        if (units(&entry->name) != length || !product_feature(&entry->name))
            return 0;
    }
    *at += header + length * 2;
    return 1;
}
static int product_link_same(const ProductLink *a, const ProductLink *b) {
    if (product_component(a->kind) != product_component(b->kind))
        return 0;
    if (product_component(a->kind))
        return decode(a->code, 8) == decode(b->code, 8) &&
               decode(a->code + 8, 8) == decode(b->code + 8, 8);
    for (unsigned i = 0; i < NameUnits; i++)
        if (a->name.ch[i] != b->name.ch[i])
            return 0;
    return 1;
}
static int product_link_add(ProductLinks *links, const ProductLink *entry) {
    if (!entry->kind || entry->kind > LinkRegistry || entry->parent > LinkFeatures ||
        (entry->parent && product_component(entry->kind)))
        return 0;
    unsigned n = units(&entry->name), header = product_link_header(entry->kind);
    unsigned extra = entry->kind == LinkRegistry ? units(&entry->value) : 0;
    if (links->n > LinkLimit || !n || n >= NameUnits ||
        extra >= NameUnits || header + 2 * (n + extra) > LinkLimit - links->n)
        return 0;
    u8 *dst = links->bytes + links->n;
    dst[0] = entry->kind | (entry->parent << 3);
    dst[1] = n;
    if (header >= 18)
        memcpy(dst + 2, entry->code, 16);
    for (unsigned i = 0; i < n; i++)
        encode(dst + header + 2 * i, 2, entry->name.ch[i]);
    if (entry->kind == LinkRegistry) {
        dst[18] = entry->root;
        dst[19] = extra;
        for (unsigned i = 0; i < extra; i++)
            encode(dst + header + 2 * (n + i), 2, entry->value.ch[i]);
    }
    links->n += header + 2 * (n + extra);
    return 1;
}
static unsigned product_link_size(const ProductLinks *links) {
    return links->n ? LinkHeader + links->n : 0;
}
static void product_link_encode(u8 *dst, const ProductLinks *links) {
    if (links->n) {
        memcpy(dst, links_marker, 8);
        encode(dst + 8, 2, links->n);
        memcpy(dst + LinkHeader, links->bytes, links->n);
    }
}
static int product_link_decode(ProductLinks *links, const u8 *src, unsigned n) {
    if (n <= LinkHeader || n > LinkHeader + LinkLimit ||
        decode(src, 8) != decode(links_marker, 8) || decode(src + 8, 2) != n - LinkHeader)
        return 0;
    ProductLinks staged = {.n = n - LinkHeader};
    memcpy(staged.bytes, src + LinkHeader, staged.n);
    unsigned components = 0, features = 0;
    u8 parents[LinkFeatures];
    for (unsigned i = 0; i < staged.n;) {
        ProductLink a;
        unsigned start = i;
        if (!product_link_read(&staged, &i, &a))
            return 0;
        if (product_component(a.kind)) {
            if (++components > LinkStates)
                return 0;
        } else {
            if (features == LinkFeatures)
                return 0;
            parents[features++] = a.parent;
        }
        for (unsigned j = 0; j < start;) {
            ProductLink b;
            if (!product_link_read(&staged, &j, &b) || product_link_same(&a, &b))
                return 0;
        }
    }
    // Parents can be published after their children. Resolve only
    // after reading the whole list, and validate every chain.
    for (unsigned i = 0; i < features; ++i) {
        unsigned seen = 1u << i;
        for (unsigned j = parents[i]; j; j = parents[j - 1]) {
            if (j > features || (seen & (1u << (j - 1))))
                return 0;
            seen |= 1u << (j - 1);
        }
    }
    *links = staged;
    return 1;
}
// Independently check the key paths against the broker's own VFS. New
// files must be part of this transaction. Existing parent directories
// can be shared by components of this same scoped volume.
static int product_link_targets(const ProductLinks *links, unsigned old) {
    for (unsigned i = 0; i < links->n;) {
        ProductLink link;
        if (!product_link_read(links, &i, &link))
            return 0;
        if (link.kind > LinkFolder)
            continue;
        MemoryFile *f = find_disk(&link.name);
        if (!f || f->pending || (link.kind == LinkFolder) != !!f->directory)
            return 0;
        if (link.kind == LinkFile && (f < files + old || !f->archive || !f->length))
            return 0;
    }
    return 1;
}
