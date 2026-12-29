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
typedef struct {
    Name fields[ProductFields];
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
    if (pos > SlotBytes - 8 - ProductBytes || !archive_capacity || !state_scope[0] ||
        !product_valid_cache(find_disk(&product_cache)))
        fail("product requires scoped package cache", pos);
    memcpy(p + pos, product_marker, 8);
    product_encode(p + pos + 8, &saved_product);
    return pos + 8 + ProductBytes;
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
    return pos + 8 + ProductBytes;
}
static void product_request(Message *m) {
    m->value = m->n ? 87 : 1605;
    if (!m->n && saved_product.fields[ProductId].ch[0]) {
        product_encode(m->data, &saved_product);
        m->value = 0;
        m->n = ProductBytes;
    } else
        m->n = 0;
}
