// Resolve formatted table fields at the WriteRegistryValues action.
// No registry handle or user pointer leaves this process. Per-user
// installs, 32-bit redirection, removals at install and multi-strings
// are outside this fresh, per-machine profile.
static int msi_reg_hex(u16 c) {
    if (c >= '0' && c <= '9')
        return c - '0';
    if (c >= 'A' && c <= 'F')
        return c - 'A' + 10;
    if (c >= 'a' && c <= 'f')
        return c - 'a' + 10;
    return -1;
}
static u32 msi_reg_value(RegEdit *edit, MsiText text) {
    edit->type = 1;
    if (text.n && text.s[0] == '#') {
        text.s++;
        text.n--;
        if (text.n && (text.s[0] == '%' || text.s[0] == '#')) {
            if (text.s[0] == '%') {
                edit->type = 2;
                text.s++;
                text.n--;
            }
        } else if (text.n && text.s[0] == 'x') {
            if (!(text.n & 1) || text.n == 1 || text.n / 2 > ValueBytes)
                return 13;
            edit->type = 3;
            edit->size = text.n / 2;
            for (unsigned i = 0; i < edit->size; i++) {
                int a = msi_reg_hex(text.s[1 + i * 2]), b = msi_reg_hex(text.s[2 + i * 2]);
                if (a < 0 || b < 0)
                    return 13;
                edit->data[i] = a * 16 + b;
            }
            return 0;
        } else {
            int negative = text.n && text.s[0] == '-';
            u32 number;
            if (!msi_decimal((MsiText){text.s + negative, text.n - negative}, &number) ||
                (negative && number > 0x80000000u))
                return 13;
            edit->type = 4;
            edit->size = 4;
            encode(edit->data, 4, negative ? 0u - number : number);
            return 0;
        }
    }
    if (text.n >= ValueBytes / 2)
        return 8;
    edit->size = 2 * (text.n + 1);
    for (unsigned i = 0; i < text.n; i++)
        encode(edit->data + 2 * i, 2, text.s[i]);
    encode(edit->data + 2 * text.n, 2, 0);
    return 0;
}
static u32 msi_reg_name(MsiPlan *p, MsiText field, Name *out, int path) {
    unsigned n;
    u16 text[NameUnits];
    u32 err = msi_expand_property(p->session, field, text, NameUnits - 1, &n);
    if (err)
        return err;
    if ((field.n && !n) || !registry_name(out, (const u8 *)text, 2 * n, path))
        return 123;
    return 0;
}
static u32 msi_reg_row(MsiPlan *p, MsiTable *t, unsigned row, unsigned owner) {
    const MsiTable *components = p->components;
    unsigned component = msi_row_key(components, owner);
    unsigned flags = msi_int(components, component, 3);
    p->action_stop = "registry-view";
    int root = msi_int(t, row, 1);
    if (root < -1 || root > 2 || !(flags & 256))
        return 50;
    RegEdit edit = {.root = root == -1 ? 2 : root};
    MsiText name = msi_field(p, t, row, 3);
    int special = !msi_raw(t, row, 4) && name.n == 1;
    if (special && name.s[0] == '-')
        return 0; // only an uninstall would remove this key
    p->action_stop = "registry-key";
    u32 status = msi_reg_name(p, msi_field(p, t, row, 2), &edit.key, 1);
    if (status)
        return status;
    Name path;
    if (!product_reg_path(&path, edit.root, &edit.key))
        return 5;
    if (special && (name.s[0] == '+' || name.s[0] == '*'))
        edit.root |= RegKeyOnly;
    else {
        p->action_stop = "registry-name";
        status = msi_reg_name(p, name, &edit.value, 0);
        if (status)
            return status;
        p->action_stop = "registry-value";
        u16 text[ValueBytes / 2 + 2];
        unsigned n;
        status = msi_expand_property(p->session, msi_field(p, t, row, 4), text,
                                     sizeof text / sizeof *text, &n);
        if (!status)
            status = msi_reg_value(&edit, (MsiText){text, n});
        if (status)
            return status;
    }
    p->action_stop = "registry-batch";
    if ((flags & 4) && msi_raw(components, component, 5) == msi_raw(t, row, 0)) {
        if (p->reg_client[component])
            return MsiInvalid;
        p->reg_client[component] = p->reg_batch.n + 1;
    }
    return product_reg_add(&p->reg_batch, &edit) ? 0 : 8;
}
static u32 msi_plan_registry(MsiPlan *p) {
    p->action_stop = "registry-assignment";
    if (!p->session->assignment || p->session->assignment != package_request)
        return 1625;
    p->action_stop = "registry-table";
    MsiTable *t;
    u32 err = msi_action_table(p, MSI_LITERAL("Registry"), &t);
    if (err)
        return err;
    if (!msi_columns_limit(t, "Registry Root Key Name Value Component_", 2, 1, MsiRows))
        return 50;
    for (unsigned i = 0; i < t->rows; i++) {
        unsigned owner = msi_raw(t, i, 5);
        int local;
        p->action_stop = "registry-owner";
        err = msi_selected_row(p, owner, &local);
        if (!err && local)
            err = msi_reg_row(p, t, i, owner);
        if (err)
            return err;
    }
    p->write_registry = 1;
    return 0;
}
