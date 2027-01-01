// Only the immutable feature/component join survives across calls. The
// broker supplies the registration and current key states on every lookup.
// A fresh worker has no association with any other product volume.
typedef struct {
    Name product, package;
    u16 feature[LinkFeatures][39];
    u64 members[LinkFeatures];
    u8 codes[LinkStates][16];
    unsigned features, components;
} MsiOwners;
_Static_assert(sizeof(MsiOwners) <= 4096 && LinkStates <= 64, "one page of component links");
static MsiOwners msi_owners;
static u32 msi_read_owners(unsigned book, const MsiRegistration *r, MsiOwners *out) {
    MsiData *db = msi_books + book;
    MsiTable *features = msi_table(db, MSI_LITERAL("Feature"));
    MsiTable *components = msi_table(db, MSI_LITERAL("Component"));
    MsiTable *links = msi_table(db, MSI_LITERAL("FeatureComponents"));
    MsiTable *props = msi_table(db, MSI_LITERAL("Property"));
    if (!features || !components || !links || !props || !msi_summary(db) ||
        !msi_product_match(&r->record, ProductPackage, db->summary.field[9].text))
        return 1610;
    MsiCached *cache = msi_cache_reader(book);
    if (cache) {
        u32 status = msi_catalog_load(&cache->catalog, db, features);
        if (!status)
            status = msi_catalog_load(&cache->catalog, db, components);
        if (!status)
            status = msi_catalog_load(&cache->catalog, db, links);
        if (status)
            return status == MsiInvalid ? 1610 : status;
    }
    if (!msi_feature_columns(features, LinkFeatures) ||
        !msi_columns_limit(props, "Property Value", 0, 1, MsiRows) ||
        !msi_columns_limit(components,
                           "Component ComponentId Directory_ Attributes Condition KeyPath", 8, 1,
                           LinkStates) ||
        !msi_columns_limit(links, "Feature_ Component_", 0, 3, MsiRows))
        return 1610;
    unsigned found = 0;
    for (unsigned i = 0; i < props->rows; i++) {
        if (!msi_same(db->strings[msi_raw(props, i, 0)], MSI_LITERAL("ProductCode")))
            continue;
        if (found++ || !msi_product_match(&r->record, ProductId, db->strings[msi_raw(props, i, 1)]))
            return 1610;
    }
    if (!found)
        return 1610;
    for (unsigned i = 0; i < features->rows; i++) {
        MsiText name = db->strings[msi_raw(features, i, 0)];
        if (!name.n || name.n > 38)
            return 1610;
        memcpy(out->feature[i], name.s, 2 * name.n);
    }
    for (unsigned i = 0; i < components->rows; i++) {
        MsiText guid = db->strings[msi_raw(components, i, 1)];
        if (!guid.n)
            continue;
        Name code = {0};
        if (!msi_guid(guid))
            return 1610;
        memcpy(code.ch, guid.s, 76);
        if (!product_code(&code, out->codes[i]))
            return 1610;
    }
    for (unsigned i = 0; i < links->rows; i++) {
        unsigned f = msi_row_key(features, msi_raw(links, i, 0));
        unsigned c = msi_row_key(components, msi_raw(links, i, 1));
        if (f == features->rows || c == components->rows)
            return 1610;
        if (msi_raw(components, c, 1))
            out->members[f] |= 1ul << c;
    }
    out->components = components->rows;
    out->features = features->rows;
    out->product = r->record.fields[ProductId];
    out->package = r->record.fields[ProductPackage];
    return 0;
}
static u32 msi_provide_check(const MsiRegistration *r, const ProductLink *feature,
                             const ProductLink *key, int mode) {
    MsiOwners *map = &msi_owners;
    if (!same_name(&map->product, &r->record.fields[ProductId]) ||
        !same_name(&map->package, &r->record.fields[ProductPackage])) {
        unsigned book;
        u32 status = msi_acquire_local_book(&product_cache, &book, 1);
        if (status)
            return status == 1619 ? 1612 : status == MsiInvalid ? 1610 : status;
        memset(map, 0, sizeof(*map));
        status = msi_read_owners(book, r, map);
        msi_drop(msi_books + book);
        if (status)
            return status;
    }
    ProductLink current = *feature;
    for (unsigned depth = 0; depth < LinkFeatures; depth++) {
        unsigned f = 0;
        for (; f < map->features; f++) {
            unsigned i = 0;
            while (i < 38 && map->feature[f][i] && map->feature[f][i] == current.name.ch[i])
                i++;
            if (!map->feature[f][i] && !current.name.ch[i])
                break;
        }
        if (f == map->features)
            return 1610;
        int member = 0, broken = 0;
        for (unsigned i = 0; i < map->components; i++) {
            if (!(map->members[f] & (1ul << i)))
                continue;
            ProductLink next = {.kind = LinkFile};
            memcpy(next.code, map->codes[i], 16);
            if (product_link_same(key, &next))
                member = 1;
            if (!mode) {
                ProductLink item;
                u32 state;
                u32 status = msi_link_at(r, 0, &next, 0, &item, &state);
                if (status == MsiComponentMissing)
                    continue; // Conditional component excluded at install.
                if (status)
                    return status;
                if (state != 3)
                    broken = 1;
            }
        }
        if (!depth && !member)
            return MsiComponentMissing;
        if (broken)
            return 50;
        if (mode || !current.parent)
            return 0;
        if (msi_link_at(r, 1, 0, current.parent - 1, &current, 0) || current.kind != LinkLocal)
            return 1610;
    }
    return 1610;
}
static u32 msi_provide_component(const u64 *a, int wide) {
    int mode = (int)a[3];
    if (inspect_state || removal_package[0] || borrowed_package)
        return 5;
    Name product = {0};
    ProductLink key, requested;
    if (!msi_read_product_guid(a[0], wide, &product) || !msi_link_key(&requested, 1, a[1], wide) ||
        !msi_link_key(&key, 0, a[2], wide) || (a[4] && !a[5]))
        return 87;
    if (mode > 0 || mode < -3)
        return 50;
    MsiRegistration r;
    u32 status = msi_registration(&r, &product);
    if (status)
        return status;
    ProductLink feature, entry;
    u32 state;
    status = msi_link_at(&r, 1, &requested, 0, &feature, &state);
    if (status)
        return status;
    if (state != 3)
        return mode ? 2 : 50;
    status = msi_link_at(&r, 0, &key, 0, &entry, &state);
    if (status && status != MsiComponentMissing)
        return status;
    int registered = !status;
    status = msi_provide_check(&r, &feature, &key, mode);
    if (status)
        return status;
    if (!registered)
        return 1634;
    if (state != 3 && mode >= -1)
        return mode ? 2 : 50;
    // Buffer queries are supported. A short result does not count as use.
    if (a[5]) {
        status = msi_component_path(&entry, wide, a[4], a[5]);
        if (status)
            return status;
    }
    return msi_use_registration(&product, &feature, 1, 0, 0);
}
