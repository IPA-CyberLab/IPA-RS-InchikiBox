// LSTATUS is returned directly. Unlike CreateFileW, a registry operation
// does not convey its status through the guest thread's last-error slot.
static int reg_name_arg(Message *m, u64 address) {
    if (!address)
        return 1;
    for (unsigned i = 0; i < NameUnits; i++) {
        u16 c = load(address + i * 2, 2);
        if (!c) {
            m->n = m->b = i * 2;
            return 1;
        }
        encode(m->data + i * 2, 2, c);
    }
    return 0;
}
static unsigned value_info(Message *m) {
    unsigned status = rpc(m);
    if (!status && ((m->b & 1) || m->b >= NameUnits * 2 || m->b > m->n || m->n - m->b > ValueBytes))
        fail("registry value reply", m->n);
    return status;
}
static u32 reg_enum_value(const u64 *a) {
    if (!a[2] || !a[3] || a[4] || (a[6] && !a[7]))
        return 87;
    unsigned chars = load(a[3], 4);
    unsigned capacity = a[6] ? load(a[7], 4) : 0;
    Message m = {.op = IndexValue, .value = a[0], .a = a[1]};
    u32 status = value_info(&m);
    if (a[5])
        save(a[5], 4, status ? 0 : m.a);
    if (status)
        return status;
    unsigned n = m.n - m.b;
    if (a[7])
        save(a[7], 4, n);
    if (chars <= m.b / 2)
        return 234;
    u8 *name = access_at(a[2], m.b + 2, W);
    memcpy(name, m.data, m.b);
    encode(name + m.b, 2, 0);
    save(a[3], 4, m.b / 2);
    if (a[6]) {
        if (n > capacity)
            return 234;
        if (n)
            memcpy(access_at(a[6], n, W), m.data + m.b, n);
    }
    return 0;
}
static u32 registry_api(unsigned id, const u64 *a) {
    Message m = {.value = a[0]};
    if (id == ApiRegEnumValueW)
        return reg_enum_value(a);
    if (id == ApiRegCloseKey || id == ApiRegFlushKey) {
        m.op = id == ApiRegCloseKey ? CloseKey : FlushKey;
        return rpc(&m);
    }
    if (!reg_name_arg(&m, a[1]))
        return 87;
    if (id == ApiRegOpenKeyExW || id == ApiRegCreateKeyExW) {
        int create = id == ApiRegCreateKeyExW;
        u64 out = a[create ? 7 : 4];
        if (!out || !m.n || (u32)a[2])
            return 87;
        if (create && (a[3] || (u32)a[4] || a[6]))
            return 50;
        access_at(out, 8, W);
        if (create && a[8])
            access_at(a[8], 4, W);
        m.op = create ? CreateKey : OpenKey;
        m.a = a[create ? 5 : 3];
        u32 result = rpc(&m);
        if (!result) {
            save(out, 8, m.a);
            if (create && a[8])
                save(a[8], 4, m.c);
        }
        return result;
    }
    if (id == ApiRegDeleteKeyW || id == ApiRegDeleteValueW) {
        m.op = id == ApiRegDeleteKeyW ? DeleteKey : DeleteValue;
        return rpc(&m);
    }
    if (id == ApiRegSetValueExW) {
        u32 bytes = a[5];
        if ((u32)a[2] || bytes > ValueBytes || (bytes && !a[4]))
            return 87;
        m.op = SetValue;
        m.a = a[3];
        if (bytes)
            memcpy(m.data + m.n, access_at(a[4], bytes, R), bytes);
        m.n += bytes;
        return rpc(&m);
    }
    if (id == ApiRegQueryValueExW) {
        if (a[2] || (a[4] && !a[5]))
            return 87;
        m.op = QueryValue;
        m.c = !!a[4];
        m.a = a[4] ? load(a[5], 4) : 0;
        u32 status = rpc(&m);
        if (status == 2 && a[3])
            save(a[3], 4, 0);
        if (status == 0 || status == 234) {
            if (a[3])
                save(a[3], 4, m.a);
            if (a[5])
                save(a[5], 4, m.b);
            if (!status && m.n)
                memcpy(access_at(a[4], m.n, W), m.data, m.n);
        }
        return status;
    }
    fail("unsupported registry function", id);
}
