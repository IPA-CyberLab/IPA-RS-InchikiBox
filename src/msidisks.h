// Check both identities before exposing any fields of the cached snapshot.
// The product code on its own is not specific to this installation package.
static MsiTable *msi_cache_properties(MsiData *db, const ProductRecord *r) {
    MsiTable *props = msi_table(db, MSI_LITERAL("Property"));
    if (!props || !msi_summary(db) ||
        !msi_product_match(r, ProductPackage, db->summary.field[9].text) ||
        !msi_columns_limit(props, "Property Value", 0, 1, MsiRows))
        return 0;
    unsigned found = 0;
    for (unsigned i = 0; i < props->rows; i++) {
        if (!msi_same(db->strings[msi_raw(props, i, 0)], MSI_LITERAL("ProductCode")))
            continue;
        if (found++ || !msi_product_match(r, ProductId, db->strings[msi_raw(props, i, 1)]))
            return 0;
    }
    return found ? props : 0;
}
// Immutable per-worker snapshot. The broker rechecks the registration on
// every call. Keep values only, never pointers into a released MSI book.
typedef struct {
    Name product, package;
    unsigned disk, label_n, prompt_n, format_n;
    u16 label[32], prompt[64], format[1024];
} MsiDisk;
_Static_assert(sizeof(MsiDisk) <= 4096, "one page of disk metadata");
static MsiDisk msi_disk;
static u32 msi_read_disk(unsigned index, const ProductRecord *r, MsiDisk *out) {
    MsiData *db = msi_books + index;
    MsiTable *props = msi_cache_properties(db, r);
    MsiTable *media = msi_table(db, MSI_LITERAL("Media"));
    if (!props || !media)
        return 1610;
    MsiCached *cached = msi_cache_reader(index);
    if (cached) {
        u32 status = msi_catalog_load(&cached->catalog, db, media);
        if (status)
            return status == MsiInvalid ? 1610 : status;
    }
    // msi_layout and msi_media_members admit exactly one disk today.
    if (!msi_columns(media, "DiskId LastSequence DiskPrompt Cabinet VolumeLabel Source", 3, 1) ||
        media->rows != 1 || msi_int(media, 0, 0) != 1)
        return 1610;
    // Keep the property template and individual disk caption separate.
    MsiText label = db->strings[msi_raw(media, 0, 4)], prompt = db->strings[msi_raw(media, 0, 2)],
            format = {0};
    for (unsigned i = 0; i < props->rows; i++) {
        if (!msi_same(db->strings[msi_raw(props, i, 0)], MSI_LITERAL("DiskPrompt")))
            continue;
        if (format.n)
            return 1610;
        format = db->strings[msi_raw(props, i, 1)];
        if (!format.n)
            return 1610;
    }
    if (label.n > sizeof(out->label) / 2 || prompt.n > sizeof(out->prompt) / 2 ||
        format.n > sizeof(out->format) / 2)
        return 50;
    out->disk = msi_int(media, 0, 0);
    out->label_n = label.n;
    if (label.n)
        memcpy(out->label, label.s, 2 * label.n);
    out->prompt_n = prompt.n;
    if (prompt.n)
        memcpy(out->prompt, prompt.s, 2 * prompt.n);
    out->format_n = format.n;
    if (format.n)
        memcpy(out->format, format.s, 2 * format.n);
    out->product = r->fields[ProductId];
    out->package = r->fields[ProductPackage];
    return 0;
}
static u32 msi_disk_info(const u64 *a, int wide, const ProductRecord *r, int enumerate) {
    MsiDisk *d = &msi_disk;
    if (!same_name(&d->product, r->fields + ProductId) ||
        !same_name(&d->package, r->fields + ProductPackage)) {
        unsigned book;
        u32 status = msi_acquire_local_book(&product_cache, &book, 1);
        if (status)
            return status == 1619 ? 1612 : status == MsiInvalid ? 1610 : status;
        memset(d, 0, sizeof(*d));
        status = msi_read_disk(book, r, d);
        msi_drop(msi_books + book);
        if (status)
            return status;
    }
    if (!enumerate) {
        if (!d->format_n)
            return 1608;
        return a[6] ? msi_copy_text(d->format, d->format_n, wide, a[5], a[6]) : 0;
    }
    if ((u32)a[4])
        return 259;
    if (a[5])
        save(a[5], 4, d->disk);
    // Return both sizes, even if one of the output buffers is short.
    u32 left = a[7] ? msi_copy_text(d->label, d->label_n, wide, a[6], a[7]) : 0;
    u32 right = a[9] ? msi_copy_text(d->prompt, d->prompt_n, wide, a[8], a[9]) : 0;
    return left ? left : right;
}
static u32 msi_enum_disks(const u64 *a, int wide) {
    // Both entry points check the prompt size before product lookup.
    // A missing volume size is reported after lookup. Neither failure
    // path writes the disk number or either output string.
    if (a[8] && !a[9])
        return 87;
    ProductRecord record;
    u32 status = msi_source_product(a, wide, 0, &record);
    if (status)
        return status;
    if (a[6] && !a[7])
        return 87;
    return msi_disk_info(a, wide, &record, 1);
}
