// Resolve only inside this session. ReadValueInfo uses the same tagged
// handle and value-copy path as RegGetValueW. There is no host registry.
static u32 msi_expand_property(MsiSession *session, MsiText input, u16 *dest, unsigned capacity,
                               unsigned *length) {
    unsigned used = 0;
    for (unsigned i = 0; i < input.n;) {
        if (input.s[i] != '[') {
            if (used == capacity)
                return 8;
            if (input.s[i] == ']' || input.s[i] == '{' || input.s[i] == '}')
                return 50;
            dest[used++] = input.s[i++];
            continue;
        }
        unsigned start = ++i;
        while (i < input.n && input.s[i] != ']')
            i++;
        MsiText name = {input.s + start, i - start};
        if (i == input.n)
            return 50;
        u32 status = msi_formatted_field(session, name, dest, capacity, &used);
        if (status)
            return status;
        i++;
    }
    *length = used;
    return 0;
}
static u32 msi_locator_snapshot(MsiPlan *p, const MsiTable *reg, unsigned row, int wide,
                                Message *value) {
    unsigned root = msi_int(reg, row, 1);
    if (root != 1 && root != 2)
        return 50;
    Message open = {.op = OpenKey,
                    .a = KeyQuery | (wide ? KeyView64 : KeyView32),
                    .value = root == 1 ? USER_HIVE : MACHINE_HIVE};
    MsiText path = msi_field(p, reg, row, 2);
    if (!path.n || path.n >= NameUnits)
        return 50;
    for (unsigned i = 0; i < path.n; i++)
        if (path.s[i] == '[' || path.s[i] == ']')
            return 50;
    memcpy(open.data, path.s, 2 * path.n);
    open.n = open.b = 2 * path.n;
    Name name = {0};
    unsigned n;
    u32 err =
        msi_expand_property(p->session, msi_field(p, reg, row, 3), name.ch, NameUnits - 1, &n);
    if (err)
        return err;
    err = rpc(&open);
    if (err)
        return err;
    *value = (Message){.op = ReadValueInfo, .value = open.a, .n = 2 * n, .b = 2 * n};
    if (n)
        memcpy(value->data, name.ch, 2 * n);
    err = value_info(value);
    Message close = {.op = CloseKey, .value = open.a};
    if (rpc(&close))
        fail("lost MSI registry handle", open.a);
    return err;
}
static u32 msi_locator_string(const u8 *raw, unsigned bytes, u16 *out, unsigned *length) {
    if ((bytes & 1) || bytes > ValueBytes)
        return 13;
    unsigned n = bytes / 2;
    if (n && !decode(raw + 2 * n - 2, 2))
        n--;
    for (unsigned i = 0; i < n; i++) {
        u16 ch = decode(raw + i * 2, 2);
        if (!ch)
            return 13;
        out[i] = ch;
    }
    *length = n;
    return 0;
}
// Raw-value prefixes are defined by the RegLocator table, independent
// of the PE's ANSI code page. Unsupported types do not become strings.
static u32 msi_locator_raw(const Message *v, MsiText *result) {
    _Static_assert(MsiStringMax >= 2 * ValueBytes + 2, "hex registry expansion");
    const u8 *input = v->data + v->b;
    unsigned n = v->n - v->b;
    u16 *dest = msi.scratch;
    unsigned pos = 0;
    if (!valid_type(v->a, n))
        return 13;
    switch (v->a) {
    case 1:
    case 2: {
        if (v->a == 2) {
            dest[pos++] = '#';
            dest[pos++] = '%';
        } else if (n >= 2 && decode(input, 2) == '#')
            dest[pos++] = '#';
        unsigned count;
        u32 status = msi_locator_string(input, n, dest + pos, &count);
        if (status)
            return status;
        pos += count;
        break;
    }
    case 3: {
        static const char hex[] = "0123456789ABCDEF";
        dest[pos++] = '#';
        dest[pos++] = 'x';
        for (unsigned i = 0; i < n; i++) {
            dest[pos++] = hex[input[i] >> 4];
            dest[pos++] = hex[input[i] & 15];
        }
        break;
    }
    case 4: {
        u32 x = decode(input, 4);
        dest[pos++] = '#';
        if ((int)x < 0) {
            x = 0u - x;
            dest[pos++] = '-';
        }
        u16 digits[10];
        unsigned count = 0;
        do {
            digits[count++] = '0' + x % 10;
            x /= 10;
        } while (x);
        while (count)
            dest[pos++] = digits[--count];
        break;
    }
    default:
        return 50;
    }
    *result = (MsiText){dest, pos};
    return 0;
}
static u32 msi_locator_dir(const Message *v, MsiText *result) {
    if (v->a != 1)
        return 50;
    unsigned count;
    u32 err = msi_locator_string(v->data + v->b, v->n - v->b, msi.scratch, &count);
    if (err || !count)
        return err;
    // Do not turn a relative name into a search of the installer's cwd.
    if (count < 3 || msi.scratch[1] != ':' || msi.scratch[2] != '\\')
        return 50;
    ResolvedPath path;
    if (!resolve_counted((const u8 *)msi.scratch, 2 * count, 0, &path))
        return 50;
    Message m = {.op = AttributesDisk};
    put_path(&m, &path.relative);
    unsigned attributes = rpc(&m);
    if (attributes == ~0u)
        return m.error == 2 || m.error == 3 ? 0 : m.error ? m.error : 13;
    if ((attributes & 16) != 0)
        *result = (MsiText){msi.scratch, full_path(&path.relative, 1, (u8 *)msi.scratch)};
    return 0;
}
static u32 msi_locator_result(MsiPlan *p, MsiTable *reg, MsiTable *dirs, MsiText id,
                              MsiText *value) {
    unsigned row = reg->rows;
    int parent = 0;
    // A DrLocator with no Path and zero depth uses the exact parent
    // directory found via RegLocator. Never search drives or recurse.
    if (dirs) {
        for (unsigned i = 0; i < dirs->rows; i++) {
            if (!msi_same(id, msi_field(p, dirs, i, 0)))
                continue;
            if (parent || !msi_raw(dirs, i, 1) || msi_raw(dirs, i, 2) ||
                (msi_raw(dirs, i, 3) && msi_int(dirs, i, 3)))
                return 50;
            parent = i + 1;
        }
    }
    MsiText key = parent ? msi_field(p, dirs, parent - 1, 1) : id;
    for (unsigned i = 0; i < reg->rows; i++) {
        MsiText candidate = msi_field(p, reg, i, 0);
        if (parent && msi_same(id, candidate))
            return 50;
        if (msi_same(key, candidate))
            row = i;
    }
    if (row == reg->rows)
        return 50;
    unsigned type = msi_raw(reg, row, 4) ? msi_int(reg, row, 4) : 1;
    if ((type & ~18u) || (parent && (type & 2)))
        return 50;
    Message v;
    u32 status = msi_locator_snapshot(p, reg, row, type & 16, &v);
    if (status)
        return status == 2 ? 0 : status;
    return type & 2 ? msi_locator_raw(&v, value) : msi_locator_dir(&v, value);
}
// Only AppSearch needs a staged copy of the session and its own directory plan.
static __attribute__((noinline)) u32 msi_app_search(MsiSession *session) {
    MsiPlan p = {.session = session, .db = msi_books + session->index};
    MsiTable *apps, *reg, *dirs = 0;
    u32 err = msi_action_table(&p, MSI_LITERAL("AppSearch"), &apps);
    if (err)
        return err;
    err = msi_action_table(&p, MSI_LITERAL("RegLocator"), &reg);
    if (err)
        return err;
    if (!msi_columns_limit(apps, "Property Signature_", 0, 3, MsiPropertyCount) ||
        !msi_columns_limit(reg, "Signature_ Root Key Name Type", 18, 1, MsiPropertyCount))
        return 50;
    const MsiText excluded[] = {MSI_LITERAL("CompLocator"), MSI_LITERAL("IniLocator"),
                                MSI_LITERAL("Signature")};
    for (unsigned i = 0; i < sizeof(excluded) / sizeof(*excluded); i++) {
        MsiTable *t = msi_table(p.db, excluded[i]);
        if (!t)
            continue;
        err = msi_action_table(&p, excluded[i], &t);
        if (err || t->rows)
            return err ? err : 50;
    }
    if (msi_table(p.db, MSI_LITERAL("DrLocator"))) {
        err = msi_action_table(&p, MSI_LITERAL("DrLocator"), &dirs);
        if (err)
            return err;
        if (dirs->rows &&
            !msi_columns_limit(dirs, "Signature_ Parent Path Depth", 8, 7, MsiPropertyCount))
            return 50;
    }
    MsiSession staged = *session;
    p.session = &staged;
    for (unsigned i = 0; i < apps->rows; i++) {
        MsiText key = msi_field(&p, apps, i, 0);
        if (!msi_name(key))
            return MsiInvalid;
        for (unsigned j = 0; j < i; j++)
            if (msi_same(key, msi_field(&p, apps, j, 0)))
                return 50;
        MsiText result = {0};
        err = msi_locator_result(&p, reg, dirs, msi_field(&p, apps, i, 1), &result);
        if (!err && result.n)
            err = msi_assign(&staged, key, result);
        if (err)
            return err;
    }
    *session = staged;
    return 0;
}
