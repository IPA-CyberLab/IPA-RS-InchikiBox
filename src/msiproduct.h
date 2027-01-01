// A worker has only its own broker pipe. There is no enumeration by
// tenant name, Linux path or incoming guest handle.
static u32 msi_registered(ProductRecord *record) {
    Message m = {.op = QueryProduct};
    u32 status = rpc(&m);
    if (status)
        return status;
    return product_decode(record, m.data, m.n) ? 0 : 1610;
}
static MsiText msi_registered_field(const ProductRecord *r, unsigned i) {
    const Name *f = r->fields + i;
    return (MsiText){f->ch, units(f)};
}
static int msi_product_match(const ProductRecord *r, unsigned field, MsiText value) {
    return msi_same(msi_registered_field(r, field), value);
}
// Read only the registration stored with this volume's cached package.
// QueryProduct with selector 1 returns the base record and its optional
// component/feature records in a single snapshot.
static int msi_read_product_code(u64 src, int wide, Name *out) {
    unsigned n;
    if (!src || msi_read_text(src, wide, &n) || n != 38 || msi.scratch[0] != '{' ||
        msi.scratch[37] != '}')
        return 0;
    for (unsigned i = 0; i < n; i++) {
        unsigned c = msi.scratch[i];
        out->ch[i] = c >= 'a' && c <= 'f' ? c - 32 : c;
    }
    return 1;
}
static int msi_read_product_guid(u64 src, int wide, Name *out) {
    return msi_read_product_code(src, wide, out) && product_guid(out);
}
#include "msiregistration.h"
#include "msisource.h"
static u32 msi_component_path(const ProductLink *entry, int wide, u64 dest, u64 length) {
    u16 text[2 * NameUnits + 5];
    _Static_assert(sizeof text >= PathUnits * 2, "component path capacity");
    unsigned n;
    if (entry->kind == LinkRegistry) {
        text[0] = '2';
        text[1] = '0' + (entry->root & ~RegKeyOnly);
        text[2] = ':';
        text[3] = '\\';
        n = 4;
        for (unsigned i = 0; entry->name.ch[i]; i++)
            text[n++] = entry->name.ch[i];
        if ((entry->root & RegKeyOnly) || entry->value.ch[0])
            text[n++] = '\\';
        for (unsigned i = 0; entry->value.ch[i]; i++)
            text[n++] = entry->value.ch[i];
        text[n] = 0;
    } else
        n = full_path(&entry->name, entry->kind == LinkFolder, (u8 *)text);
    return msi_copy_text(text, n, wide, dest, length);
}
static u32 msi_product_state(unsigned id, const u64 *a) {
    int feature = id == ApiMsiQueryFeatureStateW || id == ApiMsiQueryFeatureStateA;
    int locate = id == ApiMsiLocateComponentW || id == ApiMsiLocateComponentA;
    int extended = id == ApiMsiGetComponentPathExW || id == ApiMsiGetComponentPathExA;
    int wide = id == ApiMsiGetComponentPathW || id == ApiMsiGetComponentPathExW ||
               id == ApiMsiQueryFeatureStateW || id == ApiMsiLocateComponentW;
    Name product = {0};
    ProductLink key, entry;
    if ((!locate && !msi_read_product_guid(a[0], wide, &product)) ||
        !msi_link_key(&key, feature, a[locate ? 0 : 1], wide))
        return (u32)-2;
    unsigned index = extended ? 4 : locate ? 1 : 2;
    u64 dest = feature ? 0 : a[index], length = feature ? 0 : a[index + 1];
    if (dest && !length)
        return (u32)-2;
    u32 context = extended ? (u32)a[3] : MsiMachine;
    if (extended && (context & ~7u || a[2]))
        return (u32)-2;
    MsiRegistration data;
    u32 status = (context & MsiMachine) ? msi_registration(&data, locate ? 0 : &product) : 1605;
    u32 state;
    if (!status)
        status = msi_link_at(&data, feature, &key, 0, &entry, &state);
    if (status == 1610)
        return (u32)-6;
    if (status || (state != 2 && state != 3)) {
        // On an unknown component only the extended ANSI entry point
        // clears the path count. The wide entry point preserves it.
        if (extended && !wide && length)
            save(length, 4, 0);
        return (u32)-1;
    }
    if (!length)
        return state;
    u32 error = msi_component_path(&entry, wide, dest, length);
    return error == 234 ? (u32)-3 : error ? (u32)-2 : state;
}
static u32 msi_product_info(const ProductRecord *record, int wide, const u64 *a) {
    unsigned n;
    if (!a[1] || (!a[3] && a[2]))
        return 87;
    u32 error = msi_read_text(a[1], wide, &n);
    if (error)
        return error;
    MsiText key = {msi.scratch, n}, value;
    u16 local[PathUnits];
    if (msi_same(key, MSI_LITERAL("LocalPackage")))
        value = (MsiText){local, full_path(&product_cache, 0, (u8 *)local)};
    else if (msi_same(key, MSI_LITERAL("AssignmentType")))
        value = MSI_LITERAL("1"); // ProductRecord currently describes a machine registration.
    else if (msi_same(key, MSI_LITERAL("PackageName")))
        value = msi_media_package;
    else if (msi_same(key, MSI_LITERAL("InstallSource")))
        value = msi_media_root;
    else if (msi_same(key, MSI_LITERAL("ProductName")) ||
             msi_same(key, MSI_LITERAL("InstalledProductName")))
        value = msi_registered_field(record, ProductTitle);
    else if (msi_same(key, MSI_LITERAL("Publisher")))
        value = msi_registered_field(record, ProductPublisher);
    else if (msi_same(key, MSI_LITERAL("PackageCode")))
        value = msi_registered_field(record, ProductPackage);
    else if (msi_same(key, MSI_LITERAL("Language")) ||
             msi_same(key, MSI_LITERAL("InstalledLanguage")))
        value = msi_registered_field(record, ProductLanguage);
    else if (msi_same(key, MSI_LITERAL("VersionString")))
        value = msi_registered_field(record, ProductVersion);
    else if (msi_same(key, MSI_LITERAL("Version")) || msi_same(key, MSI_LITERAL("VersionMajor")) ||
             msi_same(key, MSI_LITERAL("VersionMinor"))) {
        u32 version;
        if (!product_number(record->fields + ProductVersion, 1, &version))
            return 1610;
        if (msi_same(key, MSI_LITERAL("VersionMajor")))
            version >>= 24;
        else if (msi_same(key, MSI_LITERAL("VersionMinor")))
            version = version >> 16 & 255;
        unsigned pos = PathUnits;
        do {
            local[--pos] = '0' + version % 10;
            version /= 10;
        } while (version);
        value = (MsiText){local + pos, PathUnits - pos};
    } else
        return 1608;
    return a[3] ? msi_copy_text(value.s, value.n, wide, a[2], a[3]) : 0;
}
static u32 msi_info_extended(unsigned id, const u64 *a) {
    int wide = id == ApiMsiGetProductInfoExW;
    Name product = {0};
    if (!msi_read_product_guid(a[0], wide, &product) || !a[3] || (a[4] && !a[5]))
        return 87;
    u32 status = msi_machine_lookup(a[1], a[2]);
    if (status)
        return status;
    ProductRecord record;
    status = msi_registered(&record);
    if (status)
        return status;
    if (!same_name(record.fields + ProductId, &product))
        return 1605;
    u64 args[] = {a[0], a[3], a[4], a[5]};
    return msi_product_info(&record, wide, args);
}
static u32 msi_product_api(unsigned id, const u64 *a) {
    int wide = id == ApiMsiEnumProductsW || id == ApiMsiEnumRelatedProductsW ||
               id == ApiMsiQueryProductStateW || id == ApiMsiGetProductInfoW ||
               id == ApiMsiIsProductElevatedW;
    int managed = id == ApiMsiIsProductElevatedA || id == ApiMsiIsProductElevatedW;
    if (managed && (!a[0] || !a[1]))
        return 87;
    int state = id == ApiMsiQueryProductStateW || id == ApiMsiQueryProductStateA;
    int enumerate = id == ApiMsiEnumProductsW || id == ApiMsiEnumProductsA;
    int related = id == ApiMsiEnumRelatedProductsW || id == ApiMsiEnumRelatedProductsA;
    MsiText key = {0};
    if (!enumerate) {
        unsigned n;
        u32 status = msi_read_text(a[0], wide, &n);
        if (status || n != 38)
            return state ? (u32)-2 : 87;
        for (unsigned i = 0; i < n; i++)
            if (msi.scratch[i] >= 'a' && msi.scratch[i] <= 'f')
                msi.scratch[i] -= 32;
        key = (MsiText){msi.scratch, n};
        if (!msi_guid(key))
            return state ? (u32)-2 : 87;
    }
    if ((related && ((u32)a[1] || !a[3])) || (enumerate && !a[1]))
        return 87;
    ProductRecord record;
    u32 status = msi_registered(&record);
    if (!status && !enumerate &&
        !msi_product_match(&record, related ? ProductUpgrade : ProductId, key))
        status = 1605;
    if (state)
        return status ? (u32)-1 : 5;
    if (managed) {
        // The broker accepts only machine installations. This is a property
        // of the matched registration and never affects the caller's token.
        // Matched Windows probes clear exactly the BOOL for a valid but
        // unregistered product. Propagate all other broker errors untouched.
        if (status && status != 1605)
            return status;
        save(a[1], 4, !status);
        return status;
    }
    if (!enumerate && !related)
        return status ? status : msi_product_info(&record, wide, a);
    if (status && status != 1605)
        return status;
    if (status || (u32)a[related ? 2 : 0])
        return 259;
    unsigned width = wide ? 2 : 1;
    u8 *dest = access_at(a[related ? 3 : 1], 39 * width, W);
    for (unsigned i = 0; i < 39; i++)
        encode(dest + width * i, width, record.fields[ProductId].ch[i]);
    return 0;
}
