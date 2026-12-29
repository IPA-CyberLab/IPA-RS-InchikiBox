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
static int msi_read_product_guid(u64 src, int wide, Name *out) {
    unsigned n;
    if (!src || msi_read_text(src, wide, &n) || n != 38)
        return 0;
    for (unsigned i = 0; i < n; i++) {
        unsigned c = msi.scratch[i];
        out->ch[i] = c >= 'a' && c <= 'f' ? c - 32 : c;
    }
    return product_guid(out);
}
static u32 msi_product_state(unsigned id, const u64 *a) {
    int feature = id == ApiMsiQueryFeatureStateW || id == ApiMsiQueryFeatureStateA;
    int wide = id == ApiMsiGetComponentPathW || id == ApiMsiQueryFeatureStateW;
    Name product = {0};
    ProductLink key = {.kind = feature ? LinkLocal : LinkFile};
    if (!msi_read_product_guid(a[0], wide, &product) || !a[1])
        return (u32)-2;
    if (feature) {
        unsigned n;
        if (msi_read_text(a[1], wide, &n) || !n || n >= NameUnits)
            return (u32)-2;
        memcpy(key.name.ch, msi.scratch, n * 2);
        if (!product_feature(&key.name))
            return (u32)-2;
    } else {
        Name component = {0};
        if ((a[2] && !a[3]) || !msi_read_product_guid(a[1], wide, &component) ||
            !product_code(&component, key.code))
            return (u32)-2;
    }
    Message m = {.op = QueryProduct, .a = 1};
    ProductRecord record;
    if (rpc(&m) || m.n <= ProductBytes + LinkStates || m.n > FileBytes ||
        !product_decode(&record, m.data, ProductBytes) ||
        !same_name(record.fields + ProductId, &product))
        return (u32)-1;
    unsigned pos = ProductBytes + LinkStates;
    if (!product_link_decode(&record.links, m.data + pos, m.n - pos))
        return (u32)-6;
    unsigned index = 0;
    for (unsigned i = 0; i < record.links.n;) {
        ProductLink entry;
        if (!product_link_read(&record.links, &i, &entry))
            return (u32)-6;
        if (!product_link_same(&key, &entry)) {
            index += product_component(entry.kind);
            continue;
        }
        if (feature)
            return entry.kind == LinkLocal ? 3 : 2;
        if (index >= LinkStates)
            return (u32)-6;
        u32 state = m.data[ProductBytes + index];
        if (state != 2 && state != 3)
            return (u32)-1;
        if (!a[3])
            return state;
        u16 text[2 * NameUnits + 5];
        _Static_assert(sizeof text >= PathUnits * 2, "component path capacity");
        unsigned n;
        if (entry.kind == LinkRegistry) {
            text[0] = '2';
            text[1] = '0' + (entry.root & ~RegKeyOnly);
            text[2] = ':';
            text[3] = '\\';
            n = 4;
            for (unsigned i = 0; entry.name.ch[i]; i++)
                text[n++] = entry.name.ch[i];
            if ((entry.root & RegKeyOnly) || entry.value.ch[0])
                text[n++] = '\\';
            for (unsigned i = 0; entry.value.ch[i]; i++)
                text[n++] = entry.value.ch[i];
            text[n] = 0;
        } else
            n = full_path(&entry.name, entry.kind == LinkFolder, (u8 *)text);
        u32 error = msi_copy_text(text, n, wide, a[2], a[3]);
        return error == 234 ? (u32)-3 : error ? (u32)-2 : state;
    }
    return (u32)-1;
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
    else if (msi_same(key, MSI_LITERAL("PackageName")))
        value = MSI_LITERAL("Package.msi");
    else if (msi_same(key, MSI_LITERAL("InstallSource")))
        value = MSI_LITERAL("D:\\");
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
static u32 msi_product_api(unsigned id, const u64 *a) {
    int wide = id == ApiMsiEnumProductsW || id == ApiMsiEnumRelatedProductsW ||
               id == ApiMsiQueryProductStateW || id == ApiMsiGetProductInfoW;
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
