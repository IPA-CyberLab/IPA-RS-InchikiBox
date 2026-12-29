// One locally registered machine product per fresh scoped package volume.
// Its installer database is a separate, immutable VFS file. Only these
// public fields, never an MSI database, cross this broker interface.
enum {
    ProductId,
    ProductUpgrade,
    ProductPackage,
    ProductVersion,
    ProductLanguage,
    ProductTitle,
    ProductPublisher,
    ProductFields,
    ProductBytes = ProductFields * 2 * NameUnits,
    ProductCacheLimit = 256 * 1024 * 1024
};
enum { LinkLimit = 2048 };
typedef struct {
    unsigned n;
    u8 bytes[LinkLimit];
} ProductLinks;
typedef struct {
    Name fields[ProductFields];
    ProductLinks links;
} ProductRecord;
static ProductRecord saved_product;
static const Name product_cache = {u"Installer\\Local.msi"};
static const u8 product_marker[8] = {'I', 'B', 'M', 'S', 'I', 0, 0, 1};
static int product_guid(const Name *value) {
    if (units(value) != 38 || value->ch[0] != '{' || value->ch[37] != '}')
        return 0;
    for (unsigned i = 1; i < 37; i++) {
        unsigned c = value->ch[i];
        if (i == 9 || i == 14 || i == 19 || i == 24) {
            if (c != '-')
                return 0;
        } else if (!(c >= '0' && c <= '9') && !(c >= 'A' && c <= 'F'))
            return 0;
    }
    return 1;
}
#include "productregistry.h"
#include "productlinks.h"
static int product_number(const Name *value, int version, u32 *out) {
    unsigned k = 0, n = 0, part = 0, result = 0;
    for (unsigned i = 0; i < NameUnits; i++) {
        unsigned c = value->ch[i];
        if (!c || c == '.') {
            if (!n || (version && k < 2 && part > 255) || (!version && c) || k >= 4)
                return 0;
            if (k < 3)
                result |= part << (!version || k == 2 ? 0 : k ? 16 : 24);
            k++;
            if (!c) {
                if (version && k < 3)
                    return 0;
                *out = result;
                return 1;
            }
            n = part = 0;
        } else {
            if (c < '0' || c > '9')
                return 0;
            n++;
            part = part * 10 + c - '0';
            if (part > 65535)
                return 0;
        }
    }
    return 0;
}
static void product_encode(u8 *dst, const ProductRecord *record) {
    for (unsigned i = 0; i < ProductFields; i++)
        for (unsigned j = 0; j < NameUnits; j++)
            encode(dst + (i * NameUnits + j) * 2, 2, record->fields[i].ch[j]);
}
static int product_decode(ProductRecord *out, const u8 *src, unsigned bytes) {
    if (bytes != ProductBytes)
        return 0;
    ProductRecord r = {0};
    for (unsigned i = 0; i < ProductFields; i++) {
        Name *field = r.fields + i;
        unsigned done = 0;
        for (unsigned j = 0; j < NameUnits; j++) {
            unsigned c = decode(src + (i * NameUnits + j) * 2, 2);
            if (!c) {
                done = 1;
                continue;
            }
            if (done || c < 32 || c == 127 || (c >= 0xd800 && c < 0xe000))
                return 0;
            field->ch[j] = c;
        }
        if (!done || !field->ch[0] || (i <= ProductPackage && !product_guid(field)))
            return 0;
    }
    u32 version, language;
    if (!product_number(r.fields + ProductVersion, 1, &version) ||
        !product_number(r.fields + ProductLanguage, 0, &language) || !language)
        return 0;
    *out = r;
    return 1;
}
static int product_valid_cache(const MemoryFile *f) {
    return f && !f->directory && f->archive && f->length >= 1536 &&
           f->length <= ProductCacheLimit && !(f->length % 512);
}
static unsigned save_product_record(u8 *p, unsigned pos) {
    if (!saved_product.fields[ProductId].ch[0])
        return pos;
    unsigned extra = product_link_size(&saved_product.links);
    if (extra > LinkLimit + LinkHeader || pos > SlotBytes - 8 - ProductBytes - extra ||
        !archive_capacity || !state_scope[0] ||
        !product_valid_cache(find_disk(&product_cache)))
        fail("product requires scoped package cache", pos);
    memcpy(p + pos, product_marker, 8);
    product_encode(p + pos + 8, &saved_product);
    product_link_encode(p + pos + 8 + ProductBytes, &saved_product.links);
    return pos + 8 + ProductBytes + extra;
}
static unsigned load_product_record(const u8 *p, unsigned pos, unsigned used) {
    if (pos > used)
        fail("short product volume", pos);
    if (used - pos < 8 || decode(p + pos, 8) != decode(product_marker, 8))
        return pos;
    if (!archive_capacity || !state_scope[0] || used - pos < 8 + ProductBytes + IdentityHeader ||
        !product_valid_cache(find_disk(&product_cache)) ||
        !product_decode(&saved_product, p + pos + 8, ProductBytes))
        fail("invalid product registration", pos);
    pos += 8 + ProductBytes;
    if (used - pos >= LinkHeader && decode(p + pos, 8) == decode(links_marker, 8)) {
        unsigned n = decode(p + pos + 8, 2) + LinkHeader;
        // A key directory can legitimately disappear after registration.
        // Check its current presence at query time, without losing the volume.
        if (n + IdentityHeader > used - pos ||
            !product_link_decode(&saved_product.links, p + pos, n))
            fail("invalid product component links", pos);
        pos += n;
    }
    return pos;
}
// Only registered keys from the broker's snapshot are considered. Never
// accept a path for this query or persist the current availability of a key.
static int product_presence(u8 *states, const ProductLinks *links) {
    memset(states, 0, LinkStates);
    unsigned index = 0;
    for (unsigned i = 0; i < links->n;) {
        ProductLink entry;
        if (!product_link_read(links, &i, &entry))
            return 0;
        if (!product_component(entry.kind))
            continue;
        if (index == LinkStates)
            return 0;
        if (entry.kind == LinkRegistry) {
            Name path;
            if (!registry || !product_reg_path(&path, entry.root, &entry.name))
                return 0;
            unsigned id = registry_key_at(registry->keys, &path, (entry.root & ~RegKeyOnly) != 1);
            states[index++] = id && !registry->keys[id].deleted &&
                              ((entry.root & RegKeyOnly) || find_value(id, &entry.value)) ? 3 : 2;
            continue;
        }
        MemoryFile *f = find_disk(&entry.name);
        if (!f || f->pending)
            states[index] = 2;
        else if (file_permits(f, ReadMetadata))
            states[index] = (entry.kind == LinkFolder) == !!f->directory ? 3 : 2;
        index++;
    }
    return 1;
}
static void product_request(Message *m) {
    m->value = m->n || m->a > 1 ? 87 : 1605;
    if (!m->n && m->a <= 1 && saved_product.fields[ProductId].ch[0]) {
        product_encode(m->data, &saved_product);
        m->value = 0;
        m->n = ProductBytes;
        if (m->a && saved_product.links.n) {
            if (!product_presence(m->data + m->n, &saved_product.links)) {
                m->value = 1610;
                m->n = 0;
                return;
            }
            m->n += LinkStates;
            product_link_encode(m->data + m->n, &saved_product.links);
            m->n += product_link_size(&saved_product.links);
        }
    } else
        m->n = 0;
}
