// LSTATUS is returned directly. Unlike CreateFileW, a registry operation
// does not convey its status through the guest thread's last-error slot.
static int reg_bounded_name(Message *m, u64 address, unsigned limit) {
    if (!address)
        return 1;
    for (unsigned i = 0; i < limit; i++) {
        u16 c = load(address + i * 2, 2);
        if (!c) {
            m->n = m->b = i * 2;
            return 1;
        }
        encode(m->data + i * 2, 2, c);
    }
    return 0;
}
static int reg_name_arg(Message *m, u64 address) {
    return reg_bounded_name(m, address, NameUnits);
}
static int reg_open_arg(Message *m, u64 address) {
    return reg_bounded_name(m, address, 2 * NameUnits);
}
static unsigned value_info(Message *m) {
    unsigned status = rpc(m);
    if (!status && ((m->b & 1) || m->b >= NameUnits * 2 || m->b > m->n || m->n - m->b > ValueBytes))
        fail("registry value reply", m->n);
    return status;
}
#include "getvalue.h"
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
static u32 key_details(Message *m) {
    u32 status = rpc(m);
    if (!status &&
        (m->n < KeySummaryBytes || (m->n & 1) || m->n >= KeySummaryBytes + NameUnits * 2 ||
         (m->op == IndexKey && m->n == KeySummaryBytes)))
        fail("registry key reply", m->n);
    return status;
}
static u32 reg_enum_key(const u64 *a, int extended) {
    if (!a[2] || (extended && (!a[3] || a[4] || (a[5] && !a[6]))))
        return 87;
    Message m = {.op = IndexKey, .value = a[0], .a = a[1]};
    unsigned capacity = extended ? load(a[3], 4) : (u32)a[3];
    unsigned classes = extended && a[5] ? load(a[6], 4) : 0;
    u32 status = key_details(&m);
    if (extended && a[6])
        save(a[6], 4, 0);
    if (status)
        return status;
    unsigned name = m.n - KeySummaryBytes;
    if (extended && a[7])
        save(a[7], 8, decode(m.data, 8));
    // Name and class must both fit, including their terminators. The
    // timestamp is available even when no string can be returned.
    if (capacity <= name / 2 || (extended && a[5] && !classes))
        return 234;
    u8 *text = access_at(a[2], name + 2, W);
    memcpy(text, m.data + KeySummaryBytes, name);
    encode(text + name, 2, 0);
    if (extended) {
        save(a[3], 4, name / 2);
        if (a[5])
            save(a[5], 2, 0);
    }
    return 0;
}
static u32 reg_query_info(const u64 *a) {
    if (a[3] || (a[1] && !a[2]))
        return 87;
    if (a[10])
        return 50; // No security descriptor for virtual HKCU yet.
    unsigned cap = a[1] ? load(a[2], 4) : 0;
    Message m = {.op = ReadKeyInfo, .value = a[0]};
    u32 status = key_details(&m);
    if (a[2])
        save(a[2], 4, 0);
    if (!status && cap)
        save(a[1], 2, 0);
    // RegCreateKeyExW and NtCreateKey currently accept classless keys.
    u32 fields[] = {decode(m.data + 8, 4),  decode(m.data + 12, 4) / 2, 0,
                    decode(m.data + 16, 4), decode(m.data + 20, 4) / 2, decode(m.data + 24, 4)};
    for (unsigned i = 0; i < 6; i++)
        if (a[4 + i])
            save(a[4 + i], 4, status ? 0 : fields[i]);
    if (a[11])
        save(a[11], 8, status ? 0 : decode(m.data, 8));
    return status;
}
static u32 registry_api(unsigned id, const u64 *a) {
    Message m = {.value = a[0]};
    if (id == ApiRegEnumKeyW || id == ApiRegEnumKeyExW)
        return reg_enum_key(a, id == ApiRegEnumKeyExW);
    if (id == ApiRegGetValueW)
        return reg_get_value(a);
    if (id == ApiRegQueryInfoKeyW)
        return reg_query_info(a);
    if (id == ApiRegEnumValueW)
        return reg_enum_value(a);
    if (id == ApiRegCloseKey || id == ApiRegFlushKey) {
        m.op = id == ApiRegCloseKey ? CloseKey : FlushKey;
        return rpc(&m);
    }
    if (!(id == ApiRegOpenKeyExW ? reg_open_arg(&m, a[1]) : reg_name_arg(&m, a[1])))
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
        // RegSetValueExW includes one omitted final NUL when it follows
        // the supplied prefix in the same readable guest range. Native NT
        // writes are counted exactly and do not pass through this path.
        if ((m.a == 1 || m.a == 2 || m.a == 7) && bytes && !(bytes & 1) &&
            decode(m.data + m.n + bytes - 2, 2)) {
            const u8 *p = resolve_address(a[4], bytes + 2, R, OptionalRead);
            if (p && !decode(p + bytes, 2)) {
                if (bytes == ValueBytes)
                    return 87;
                encode(m.data + m.n + bytes, 2, 0);
                bytes += 2;
            }
        }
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
