// Only disk trees rooted in a canonical, local guest subdirectory.
// Unsupported security descriptors must never become an unrestricted share.
static u32 catalog_text(u64 p, u8 *field, int optional) {
    if (!p)
        return optional ? 0 : 87;
    unsigned n;
    if (!guest_text(&p, 1, field, CatalogField - 2, &n))
        return last_error;
    return n || optional ? 0 : 123;
}
static u32 share_root(u64 p, u8 *field) {
    u16 path[260];
    unsigned n;
    if (!guest_text(&p, 1, (u8 *)path, sizeof path, &n))
        return last_error;
    if (n >= 4 && path[0] == '\\' && path[1] == '\\')
        return 2117;
    if (n <= 2 * (RootLength + 1) || path[RootLength] != '\\')
        return MissingDirectory;
    for (unsigned i = 0; i < RootLength; i++)
        if (disk_fold(path[i]) != disk_fold(volume_root[i]))
            return MissingDirectory;
    unsigned size = n - 2 * (RootLength + 1);
    Name relative = {0};
    if (!disk_name(&relative, (u8 *)(path + RootLength + 1), size, 0))
        return 123;
    memcpy(field, relative.ch, size);
    return 0;
}
static u32 net_share_info(const Message *m, unsigned level, u64 output) {
    if (m->n != ShareBytes)
        return 13;
    Name name = {0}, remark = {0}, path = {0};
    if (!catalog_field(&name, m->data, 0) || !catalog_field(&remark, m->data + CatalogField, 1))
        return 13;
    NetDraft draft = {.used = level == 0 ? 8 : level == 1 ? 24 : level == 2 ? 56 : 72};
    if (!net_string(&draft, 0, name.ch) || (level && !net_string(&draft, 16, remark.ch)))
        return 8;
    if (level == 2 || level == 502) {
        unsigned size = 0;
        while (size < CatalogField && decode(m->data + 2 * CatalogField + size, 2))
            size += 2;
        if (!disk_name(&path, m->data + 2 * CatalogField, size, 0))
            return 13;
        u16 full[PathUnits] = {0};
        full_path(&path, 0, (u8 *)full);
        encode(draft.bytes + 28, 4, 0xffffffffu);
        if (!net_string(&draft, 40, full))
            return 8;
    }
    return net_emit(&draft, output);
}
static u32 net_share(unsigned id, const u64 *a) {
    int add = id == ApiNetShareAdd, set = id == ApiNetShareSetInfo;
    unsigned level = (u32)a[add ? 1 : 2];
    Message m = {.op = ShareCatalog, .n = CatalogField};
    u64 name = a[1], remark = 0;
    if (add || set) {
        u64 info = a[add ? 2 : 3];
        if (!info)
            return 87;
        if (add) {
            if (level != 2 && level != 502)
                return NetLevel;
            access_at(info, level == 502 ? 72 : 56, R);
            if (level == 502 && load(info + 56, 4))
                return 87;
            if (level == 502 && load(info + 64, 8))
                return 50;
            if (load(info + 8, 4) || load(info + 24, 4) || load(info + 28, 4) != 0xffffffffu)
                return 50;
            u64 password = load(info + 48, 8);
            if (password && load(password, 2))
                return 50;
            name = load(info, 8);
            remark = load(info + 16, 8);
            u32 status = share_root(load(info + 40, 8), m.data + 2 * CatalogField);
            if (status)
                return status;
            m.a = ShareCreate;
            m.n = ShareBytes;
        } else {
            if (level != 1004)
                return NetLevel;
            m.a = ShareComment;
            m.n = 2 * CatalogField;
            remark = load(info, 8);
        }
        u32 status = catalog_text(remark, m.data + CatalogField, 1);
        if (status)
            return status;
    } else if (id == ApiNetShareGetInfo) {
        if (level != 0 && level != 1 && level != 2 && level != 502)
            return NetLevel;
        if (!a[3])
            return 87;
        access_at(a[3], 8, W);
        m.a = ShareRead;
        m.b = level > 1;
    } else if (id == ApiNetShareDel) {
        if (level)
            return 87;
        m.a = ShareRemove;
    } else
        return 50;
    u32 status = catalog_text(name, m.data, 0);
    if (status)
        return status;
    status = rpc(&m);
    if (status || id != ApiNetShareGetInfo)
        return status;
    return net_share_info(&m, level, a[3]);
}
