// An optional record indexed by the validated, immutable feature order.
// Neither timestamps nor counts are supplied by the worker.
#include "dateparts.h"
// The first two fields each contain exactly 38 UTF-16 units and a NUL.
// Store eight six-byte rows at the end of each field only in revisions
// 5..8 of the on-disk record. The ordinary IPC record is always padded.
enum { ProductUsageBytes = 6 * LinkFeatures, UsagePart = ProductUsageBytes / 2 };
_Static_assert(ProductId == 0 && ProductUpgrade == 1 && 2 * (NameUnits - 39) >= UsagePart,
               "feature use fits behind two immutable GUIDs");
static unsigned usage_offset(unsigned part) {
    return 2 * NameUnits * (part + 1) - UsagePart;
}
static int product_has_usage(const ProductRecord *r) {
    for (unsigned i = 0; i < LinkFeatures; i++)
        if (r->uses[i])
            return 1;
    return 0;
}
static void save_product_usage(u8 *fields, const ProductRecord *r) {
    u8 p[ProductUsageBytes];
    for (unsigned i = 0; i < LinkFeatures; i++) {
        encode(p + 6 * i, 4, r->uses[i]);
        encode(p + 6 * i + 4, 2, r->used_on[i]);
    }
    for (unsigned j = 0; j < 2; j++)
        memcpy(fields + usage_offset(j), p + j * UsagePart, UsagePart);
}
static int load_product_usage(ProductRecord *r, const u8 *p, unsigned bytes) {
    if (bytes != ProductUsageBytes)
        return 0;
    unsigned available = 0, index = 0;
    for (unsigned at = 0; at < r->links.n;) {
        ProductLink entry;
        if (!product_link_read(&r->links, &at, &entry))
            return 0;
        if (product_component(entry.kind))
            continue;
        if (index >= LinkFeatures)
            return 0;
        if (entry.kind == LinkLocal)
            available |= 1u << index;
        index++;
    }
    unsigned touched = 0;
    for (unsigned i = 0; i < LinkFeatures; i++) {
        unsigned count = decode(p + 6 * i, 4), day = decode(p + 6 * i + 4, 2);
        if (!count && !day)
            continue;
        Civil d = {.year = 1980 + (day >> 9), .month = (day >> 5) & 15, .day = day & 31};
        if (!count || !(available & (1u << i)) || !valid_date(d))
            return 0;
        touched++;
    }
    if (!touched)
        return 0;
    for (unsigned i = 0; i < LinkFeatures; i++) {
        r->uses[i] = decode(p + 6 * i, 4);
        r->used_on[i] = decode(p + 6 * i + 4, 2);
    }
    return 1;
}
// The broker serializes updates. Look up both names on every request,
// including a second use after removal or a failed installation.
static u32 product_usage_request(Message *m, u64 utc) {
    if (m->n <= 38 || m->n > 76 || m->a > 1)
        return 87;
    Name product = {0};
    ProductLink feature = {.kind = LinkLocal};
    for (unsigned i = 0; i < m->n; i++) {
        if (!m->data[i])
            return 87;
        if (i < 38)
            product.ch[i] = m->data[i];
        else
            feature.name.ch[i - 38] = m->data[i];
    }
    if (!product_guid(&product) || !product_feature(&feature.name))
        return 87;
    ProductRecord *r = &saved_product;
    if (!same_name(r->fields + ProductId, &product))
        return 1605;
    unsigned index = 0;
    for (unsigned at = 0; at < r->links.n;) {
        ProductLink entry;
        if (!product_link_read(&r->links, &at, &entry))
            return 1610;
        if (product_component(entry.kind))
            continue;
        if (index >= LinkFeatures)
            return 1610;
        if (!product_link_same(&entry, &feature)) {
            index++;
            continue;
        }
        if (entry.kind != LinkLocal)
            return 1603; // No usage data for an absent feature.
        if (m->a) {
            if (utc >= (1ul << 63) - JST_OFFSET || r->uses[index] == ~0u)
                return 1610;
            Civil d = civil_time(utc + JST_OFFSET);
            if (d.year < 1980 || d.year > 2107)
                return 1610;
            r->used_on[index] = ((d.year - 1980) << 9) | (d.month << 5) | d.day;
            r->uses[index]++;
            state_dirty = 1;
        }
        if (!r->uses[index])
            return 1603;
        m->b = r->uses[index];
        m->c = r->used_on[index];
        return 0;
    }
    return 1606;
}
