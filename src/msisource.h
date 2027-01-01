// The only publishable source in this runtime is the read-only package
// at the root of the session's installation disk (msi_cache_product).
// A query does not mount it or redirect searches to the host.
static const MsiText msi_media_root = MSI_LITERAL("D:\\"),
                     msi_media_package = MSI_LITERAL("Package.msi");
enum { MsiSourceNetwork = 1, MsiSourceUrl = 2, MsiCodePatch = 0x40000000 };
static u32 msi_source_product(const u64 *a, int wide, int enumerate, ProductRecord *record) {
    Name product = {0};
    if (!msi_read_product_guid(a[0], wide, &product))
        return 87;
    u32 options = a[3];
    if (options & MsiCodePatch)
        return 120;
    if (enumerate ? options != MsiSourceNetwork && options != MsiSourceUrl : options != 0)
        return 87;
    u32 status = msi_machine_lookup(a[1], a[2]);
    if (status)
        return status;
    status = msi_registered(record);
    if (status)
        return status;
    return same_name(record->fields + ProductId, &product) ? 0 : 1605;
}
static u32 msi_disk_info(const u64 *a, int wide, const ProductRecord *r, int enumerate);
static u32 msi_source_query(unsigned id, const u64 *a) {
    int wide = id == ApiMsiSourceListGetInfoW || id == ApiMsiSourceListEnumSourcesW;
    int enumerate = id == ApiMsiSourceListEnumSourcesA || id == ApiMsiSourceListEnumSourcesW;
    if ((!enumerate && !a[4]) || (a[5] && !a[6]))
        return 87;
    ProductRecord record;
    u32 status = msi_source_product(a, wide, enumerate, &record);
    if (status)
        return status;
    // The validated machine record has no network or URL entries.
    if (enumerate)
        return 259;
    unsigned n;
    status = msi_read_text(a[4], wide, &n);
    if (status)
        return status;
    MsiText key = {msi.scratch, n}, value;
    if (msi_same(key, MSI_LITERAL("LastUsedSource")))
        value = msi_media_root;
    else if (msi_same(key, MSI_LITERAL("PackageName")))
        value = msi_media_package;
    else if (msi_same(key, MSI_LITERAL("MediaPackagePath")))
        value = MSI_LITERAL("");
    else if (msi_same(key, MSI_LITERAL("LastUsedType")))
        value = MSI_LITERAL("m");
    else if (msi_same(key, MSI_LITERAL("DiskPrompt")))
        return msi_disk_info(a, wide, &record, 0);
    else
        return 1608;
    return a[6] ? msi_copy_text(value.s, value.n, wide, a[5], a[6]) : 0;
}
