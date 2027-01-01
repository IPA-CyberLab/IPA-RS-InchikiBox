// One broker snapshot per operation. Registered objects and the current
// presence of their key paths are separate. A missing file does not erase
// the component's registration. No guest supplies another user's scope.
enum { MsiMachine = 4, MsiFeatureMissing = 1606, MsiComponentMissing = 1607 };
typedef struct {
    ProductRecord record;
    u8 states[LinkStates];
} MsiRegistration;
static u32 msi_registration(MsiRegistration *out, const Name *wanted) {
    Message m = {.op = QueryProduct, .a = 1};
    u32 status = rpc(&m);
    if (status)
        return status;
    if (m.n < ProductBytes || m.n > FileBytes ||
        !product_decode(&out->record, m.data, ProductBytes))
        return 1610;
    if (wanted && !same_name(out->record.fields + ProductId, wanted))
        return 1605;
    if (m.n == ProductBytes)
        return 0;
    unsigned pos = ProductBytes + LinkStates;
    if (m.n <= pos || !product_link_decode(&out->record.links, m.data + pos, m.n - pos))
        return 1610;
    memcpy(out->states, m.data + ProductBytes, LinkStates);
    return 0;
}
static int msi_link_key(ProductLink *key, int feature, u64 value, int wide) {
    *key = (ProductLink){.kind = feature ? LinkLocal : LinkFile};
    if (feature) {
        unsigned n;
        if (!value || msi_read_text(value, wide, &n) || !n || n > 38)
            return 0;
        memcpy(key->name.ch, msi.scratch, 2 * n);
        return product_feature(&key->name);
    }
    Name component = {0};
    return msi_read_product_guid(value, wide, &component) && product_code(&component, key->code);
}
// Match an exact key or the ordinal within just this class of objects.
static u32 msi_link_at(const MsiRegistration *r, int feature, const ProductLink *key, u32 number,
                       ProductLink *entry, u32 *presence) {
    const ProductLinks *list = &r->record.links;
    unsigned index = 0;
    for (unsigned at = 0; at < list->n;) {
        if (!product_link_read(list, &at, entry))
            return 1610;
        int is_feature = !product_component(entry->kind);
        if (is_feature != feature)
            continue;
        if (index >= (feature ? LinkFeatures : LinkStates))
            return 1610;
        if (key ? product_link_same(key, entry) : index == number) {
            if (presence)
                *presence = feature ? (entry->kind == LinkLocal ? 3 : 2) : r->states[index];
            return 0;
        }
        index++;
    }
    if (!key)
        return 259;
    return feature ? MsiFeatureMissing : MsiComponentMissing;
}
// Feature IDs are restricted to MSI identifiers. All characters of an
// identifier or a braced GUID have the same representation in CP932.
static void msi_store_identifier(const Name *name, int wide, u64 output) {
    unsigned n = units(name), width = wide ? 2 : 1;
    u8 *p = access_at(output, (n + 1) * width, W);
    for (unsigned i = 0; i <= n; i++)
        encode(p + width * i, width, name->ch[i]);
}
static void msi_component_id(Name *name, const u8 code[16]) {
    static const char digits[] = "0123456789ABCDEF";
    unsigned n = 0;
    name->ch[n++] = '{';
    for (unsigned i = 0; i < 16; i++) {
        if (i == 4 || i == 6 || i == 8 || i == 10)
            name->ch[n++] = '-';
        name->ch[n++] = digits[code[i] >> 4];
        name->ch[n++] = digits[code[i] & 15];
    }
    name->ch[n++] = '}';
    name->ch[n] = 0;
}
static u32 msi_enumerate_links(unsigned id, const u64 *a) {
    int wide = id == ApiMsiEnumClientsW || id == ApiMsiEnumComponentsW ||
               id == ApiMsiEnumFeaturesW || id == ApiMsiGetProductCodeW;
    int features = id == ApiMsiEnumFeaturesW || id == ApiMsiEnumFeaturesA;
    int components = id == ApiMsiEnumComponentsW || id == ApiMsiEnumComponentsA;
    int clients = id == ApiMsiEnumClientsW || id == ApiMsiEnumClientsA;
    u64 dest = a[features || clients ? 2 : 1];
    Name product = {0};
    ProductLink key;
    if (!dest || (features && !msi_read_product_guid(a[0], wide, &product)) ||
        (!features && !components && !msi_link_key(&key, 0, a[0], wide)))
        return 87;
    MsiRegistration data;
    u32 status = msi_registration(&data, features ? &product : 0);
    if (status == 1605 && !features)
        return components ? 259 : MsiComponentMissing;
    if (status)
        return status;
    ProductLink entry;
    if (features) {
        status = msi_link_at(&data, 1, 0, a[1], &entry, 0);
        if (status)
            return status;
        ProductLink parent = {0};
        if (entry.parent && msi_link_at(&data, 1, 0, entry.parent - 1, &parent, 0))
            return 1610;
        msi_store_identifier(&entry.name, wide, dest);
        if (a[3])
            msi_store_identifier(&parent.name, wide, a[3]);
    } else if (components) {
        status = msi_link_at(&data, 0, 0, a[0], &entry, 0);
        if (status)
            return status;
        Name id_text = {0};
        msi_component_id(&id_text, entry.code);
        msi_store_identifier(&id_text, wide, dest);
    } else {
        status = msi_link_at(&data, 0, &key, 0, &entry, 0);
        if (status)
            return status;
        if (clients && (u32)a[1])
            return 259;
        msi_store_identifier(data.record.fields + ProductId, wide, dest);
    }
    return 0;
}
#include "msienum.h"
// Registration is per-machine in this volume. A per-user lookup must not
// fall back to that registration, and explicit user SIDs are unsupported.
static u32 msi_machine_lookup(u64 sid, u32 context) {
    if (context == MsiMachine)
        return sid ? 87 : 0;
    if (context == 1 || context == 2)
        return sid ? 50 : 1605;
    return 87;
}
static u32 msi_query_registration(unsigned id, const u64 *a) {
    int feature = id == ApiMsiQueryFeatureStateExA || id == ApiMsiQueryFeatureStateExW;
    int wide = id == ApiMsiQueryFeatureStateExW || id == ApiMsiQueryComponentStateW;
    Name product = {0};
    ProductLink key, entry;
    if (!msi_read_product_guid(a[0], wide, &product) || !msi_link_key(&key, feature, a[3], wide))
        return 87;
    u32 status = msi_machine_lookup(a[1], a[2]);
    if (status)
        return status;
    MsiRegistration data;
    status = msi_registration(&data, &product);
    if (status)
        return status;
    status = msi_link_at(&data, feature, &key, 0, &entry, 0);
    if (status)
        return status;
    // Only selected local components have entries. A feature can be
    // published even when no component was selected for it.
    if (a[4])
        save(a[4], 4, entry.kind == LinkAbsent ? 2 : 3);
    return 0;
}
// Only the validated identifiers cross the process boundary. A reader
// cannot update a feature through the read-only maintenance profile.
static u32 msi_use_registration(const Name *product, const ProductLink *feature, int use,
                                u32 *count, u16 *when) {
    if (use && (inspect_state || removal_package[0] || borrowed_package))
        return 5;
    Message m = {.op = ProductFeatureUse, .a = use, .n = 38 + units(&feature->name)};
    for (unsigned i = 0; i < m.n; i++)
        m.data[i] = i < 38 ? product->ch[i] : feature->name.ch[i - 38];
    u32 status = rpc(&m);
    if (!status && !use) {
        *count = m.b;
        *when = m.c;
    }
    return status;
}
static u32 msi_feature_usage(unsigned id, const u64 *a) {
    int query = id == ApiMsiGetFeatureUsageW || id == ApiMsiGetFeatureUsageA;
    int wide = id == ApiMsiGetFeatureUsageW || id == ApiMsiUseFeatureW || id == ApiMsiUseFeatureExW;
    int extended = id == ApiMsiUseFeatureExA || id == ApiMsiUseFeatureExW;
    if (extended && (((u32)a[2] && (u32)a[2] != (u32)-2) || (u32)a[3]))
        return (u32)-2;
    if (query && (!a[2] || !a[3]))
        return 87;
    Name product = {0};
    ProductLink feature;
    if (!msi_read_product_guid(a[0], wide, &product) || !msi_link_key(&feature, 1, a[1], wide))
        return query ? 1603 : (u32)-2;
    u32 calls = 0;
    u16 when = 0;
    u32 status = msi_use_registration(&product, &feature, !query, &calls, &when);
    if (!query) {
        if (!status)
            return 3;
        if (status == 5)
            error(5);
        if (status == 1603)
            return 2;
        return status == 1610 ? (u32)-6 : (u32)-1;
    }
    if (status)
        return status == 1605 || status == 1606 ? 1603 : status;
    u8 *count = access_at(a[2], 4, W), *date = access_at(a[3], 2, W);
    encode(count, 4, calls);
    encode(date, 2, when);
    return 0;
}
