static u32 net_parameter(u64 param, unsigned number) {
    if (param)
        save(param, 4, number);
    return 87;
}
static u32 net_user_edit(unsigned id, const u64 *a) {
    Message m = {.op = IdentityCatalog, .n = CatalogField};
    u64 name = a[1], text = 0;
    if (id == ApiNetUserAdd) {
        if ((u32)a[1] != 1)
            return NetLevel;
        u64 info = a[2];
        if (!info)
            return 87;
        access_at(info, 56, R);
        name = load(info, 8);
        if (!name)
            return net_parameter(a[3], 1);
        if (load(info + 20, 4) != 1)
            return net_parameter(a[3], 5);
        // The session has no authenticator. Do not copy a password, log it
        // or pass one over IPC, and do not create an enabled account.
        const unsigned absent[] = {8, 24, 48};
        for (unsigned i = 0; i < 3; i++) {
            u64 p = load(info + absent[i], 8);
            if (p && load(p, 2))
                return 50;
        }
        m.b = load(info + 40, 4);
        if (!disabled_flags(m.b))
            return 50;
        m.a = UserCreate;
        text = load(info + 32, 8);
        m.n = 2 * CatalogField;
    } else if (id == ApiNetUserDel) {
        m.a = UserRemove;
    } else if (id == ApiNetUserSetInfo) {
        if (!a[3])
            return 87;
        switch ((u32)a[2]) {
        case 0:
            m.a = UserRename;
            break;
        case 1007:
            m.a = UserComment;
            break;
        case 1011:
            m.a = UserFull;
            break;
        case 1008:
            m.a = UserFlags;
            m.b = load(a[3], 4);
            if (!disabled_flags(m.b))
                return 50;
            break;
        default:
            return NetLevel;
        }
        if (m.a != UserFlags) {
            text = load(a[3], 8);
            if (m.a == UserRename && !text)
                return net_parameter(a[4], 1);
            m.n = 2 * CatalogField;
        }
    } else
        return 50;
    u32 status = catalog_text(name, m.data, 0);
    if (!status && text)
        status = catalog_text(text, m.data + CatalogField, 1);
    if (status)
        return status;
    return rpc(&m);
}
