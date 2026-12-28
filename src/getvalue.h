// A Win32 type request is a bit mask, not the REG_* ordinal. The two
// combined binary/integer requests additionally constrain the byte count.
enum {
    GetRaw = 0x10000000,
    GetClear = 0x20000000,
    GetView64 = 0x10000,
    GetView32 = 0x20000,
    GetAny = 0xffff,
    TypeMismatch = 1629,
    UnsupportedType = 1630
};
static u32 reg_type_check(u32 requested, unsigned type, unsigned size) {
    static const u8 bits[] = {1, 2, 4, 8, 16, 0, 0, 32, 0, 0, 0, 64};
    if (requested == GetAny)
        return 0;
    if (type >= sizeof bits || !(bits[type] & requested))
        return UnsupportedType;
    if (type == 3 && ((requested == 24 && size > 4) || (requested == 72 && size > 8)))
        return TypeMismatch;
    return 0;
}
// Opening a subkey must not consume a guest-visible handle indefinitely,
// even on a missing value or a failed name conversion. All interpretation
// of the value is local to the worker that owns this environment.
static u32 reg_get_snapshot(const u64 *a, Message *m) {
    u64 key = a[0];
    if (a[1] && load(a[1], 2)) {
        Message open = {.op = OpenKey, .value = key, .a = KeyQuery};
        if (a[3] & GetView32)
            open.a |= KeyView32;
        if (a[3] & GetView64)
            open.a |= KeyView64;
        if (!reg_name_arg(&open, a[1]))
            return 87;
        u32 status = rpc(&open);
        if (status)
            return status;
        key = open.a;
    }
    m->op = ReadValueInfo;
    m->value = key;
    u32 status = reg_name_arg(m, a[2]) ? value_info(m) : 87;
    if (key != a[0]) {
        Message close = {.op = CloseKey, .value = key};
        if (rpc(&close))
            fail("lost registry subkey", key);
    }
    return status;
}
static u32 reg_get_value(const u64 *a) {
    unsigned flags = a[3], requested = flags & GetAny;
    if (a[5] && !a[6])
        return 87;
    unsigned capacity = a[5] ? load(a[6], 4) : 0;
    unsigned type = 0, size = capacity;
    u32 status = 0;
    Message m = {0};
    if (!requested || (flags & (GetView32 | GetView64)) == (GetView32 | GetView64)) {
        // Reject an empty type selection before touching either output
        // variable. Zero-on-failure still applies to a real data buffer.
        if ((flags & GetClear) && capacity)
            memset(access_at(a[5], capacity, W), 0, capacity);
        return 87;
    }
    // The reference ignores these three high flag bits. Reject any
    // remaining unverified mode instead of assuming it has no effect.
    const u32 ignored = 0xc0040000u;
    if (flags & ~(GetClear | GetRaw | GetAny | GetView64 | GetView32 | ignored))
        status = 50;
    else
        status = reg_get_snapshot(a, &m);
    if (!status) {
        type = m.a;
        u8 *data = m.data + m.b;
        size = m.n - m.b;
        if (!valid_type(type, size))
            fail("registry value type or length", type);
        // There is room for both missing UTF-16 terminators without
        // modifying the stored value or reading past its declared extent.
        _Static_assert(2 * NameUnits + ValueBytes + 4 <= FileBytes, "string termination");
        u8 expanded[ExpandedBytes + 2];
        if (type == 2 && !(flags & GetRaw)) {
            unsigned bytes = 0;
            while (bytes + 2 <= size && decode(data + bytes, 2))
                bytes += 2;
            status = expand_text(data, bytes, expanded, &size);
            if (!status) {
                encode(expanded + size, 2, 0);
                size += 2;
                // With a shorter replacement Windows retains the end
                // of this same value after the new NUL and reports the
                // larger extent. Do not expose any other object's bytes.
                unsigned original = m.n - m.b;
                if (size < original) {
                    memcpy(expanded + size, data + size, original - size);
                    size = original;
                }
                data = expanded;
                type = 1;
            }
        } else if ((type == 1 || type == 2 || type == 7) && (!a[5] || size > capacity)) {
            // A size-only query reserves space for missing termination.
            size += type == 7 ? 4 : 2;
        } else if (type == 1 || type == 2 || type == 7) {
            // Count missing terminators against the original two WCHARs
            // independently, including incomplete native MULTI_SZ input.
            int extra = type == 7 && (size < 4 || decode(data + size - 4, 2));
            if (!size || decode(data + size - 2, 2)) {
                encode(data + size, 2, 0);
                size += 2;
            }
            if (extra) {
                encode(data + size, 2, 0);
                size += 2;
            }
        }
        if (!status)
            status = reg_type_check(requested, type, size);
        if (!status && a[5] && size > capacity)
            status = 234;
        if (!status && a[5] && size)
            memcpy(access_at(a[5], size, W), data, size);
    }
    if (status && (flags & GetClear) && capacity)
        memset(access_at(a[5], capacity, W), 0, capacity);
    // Failure opening a subkey preserves both outputs. After the query
    // begins, a missing or inaccessible value clears type. Size retains
    // the supplied capacity (zero for a size-only request).
    if (m.op != ReadValueInfo)
        return status;
    if (a[4])
        save(a[4], 4, type);
    if (a[6])
        save(a[6], 4, size);
    return status;
}
