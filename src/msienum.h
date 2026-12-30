// The broker exposes one session-private, machine-installed product. The
// SID selector is a filter in this session, never a route to another one.
static int sid_parse(const u16 *text, unsigned n, GuestSid *sid);
static u32 msi_enum_context(u64 sid, u32 mask, int wide, int clients) {
    if ((!mask && !clients) || (mask & ~7u) || (sid && mask == MsiMachine))
        return 87;
    if (!sid)
        return 0;
    unsigned n;
    GuestSid key, known;
    if (msi_read_text(sid, wide, &n) || n < 5 || !sid_parse(msi.scratch, n, &key))
        return 87;
    if (sid_known(1, 0, &known) && sid_equal(&key, &known)) // Everyone
        return 0;
    if (sid_known(22, 0, &known) && sid_equal(&key, &known)) // Local System
        return 87;
    return 50; // Per-user registrations are not available in this volume.
}
// This registration has an empty user SID. The required character
// count excludes the NUL, while a supplied buffer must include it.
static u32 msi_machine_entry(const Name *id, int wide, u64 code, u64 context, u64 sid, u64 count) {
    if (sid && !load(count, 4)) {
        save(count, 4, 0);
        return 234;
    }
    if (code)
        msi_store_identifier(id, wide, code);
    if (context)
        save(context, 4, MsiMachine);
    if (sid)
        save(sid, wide ? 2 : 1, 0);
    if (count)
        save(count, 4, 0);
    return 0;
}
static u32 msi_enumerate_extended(unsigned id, const u64 *a) {
    int components = id == ApiMsiEnumComponentsExW || id == ApiMsiEnumComponentsExA;
    int clients = id == ApiMsiEnumClientsExW || id == ApiMsiEnumClientsExA;
    int wide =
        id == ApiMsiEnumComponentsExW || id == ApiMsiEnumClientsExW || id == ApiMsiEnumProductsExW;
    // Products and clients have one extra leading parameter.
    const u64 *p = a + !components;
    u32 mask = p[1], index = p[2];
    if (p[5] && !p[6])
        return 87;
    // ClientsEx initializes a supplied SID even if no matching client
    // exists. A product enumeration leaves the same output untouched.
    if (clients && p[5] && load(p[6], 4))
        save(p[5], wide ? 2 : 1, 0);
    if (clients && !p[3])
        return 87;
    u32 status = msi_enum_context(p[0], mask, wide, clients);
    if (status)
        return status;
    Name filter = {0};
    ProductLink key, entry;
    if (clients) {
        if (!msi_link_key(&key, 0, a[0], wide))
            return 87;
    } else if (!components && a[0] && !msi_read_product_guid(a[0], wide, &filter))
        return 87;
    if (!(mask & MsiMachine))
        return 259;
    MsiRegistration data;
    status = msi_registration(&data, filter.ch[0] ? &filter : 0);
    if (status) {
        if (status == 1605) {
            // An absent product cannot have a successful first query.
            // A filtered sequence must begin with index zero.
            return index && filter.ch[0] ? 87 : 259;
        }
        return status;
    }
    const Name *code = data.record.fields + ProductId;
    Name component = {0};
    if (components) {
        status = msi_link_at(&data, 0, 0, index, &entry, 0);
        if (status)
            return status;
        msi_component_id(&component, entry.code);
        code = &component;
    } else {
        if (clients) {
            status = msi_link_at(&data, 0, &key, 0, &entry, 0);
            if (status)
                return status == MsiComponentMissing ? 259 : status;
        }
        if (index)
            return 259;
    }
    return msi_machine_entry(code, wide, p[3], p[4], p[5], p[6]);
}
