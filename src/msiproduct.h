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
