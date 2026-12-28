// Only private BSTR allocations belong to Automation. Keep the allocation
// metadata out of the guest string, including the maximum writable length.
enum { StringPrefix = 8, VariantSize = 24 };
static Block *automation_string(u64 s) {
    Block *b = by_handle(s - StringPrefix);
    if (!b || b->kind != AutomationString)
        fail("invalid Automation string", s);
    return b;
}
static u32 automation_bytes(u64 s) {
    if (!s)
        return 0;
    Block *b = automation_string(s);
    u32 n = decode(pool + b->offset + StringPrefix - 4, 4);
    if (n > b->size - StringPrefix - 2)
        fail("Automation string length exceeds allocation", s);
    return n;
}
static u64 automation_alloc(u64 source, u64 bytes) {
    if (bytes > HeapBytes - StringPrefix - 2)
        return 0;
    const u8 *from = source && bytes ? access_at(source, bytes, R) : 0;
    Block *b = allocate(StringPrefix + bytes + 2, AutomationString);
    if (!b)
        return 0;
    u8 *dest = pool + b->offset + StringPrefix;
    encode(dest - 4, 4, bytes);
    if (from)
        memcpy(dest, from, bytes);
    // The entire payload was zeroed, including the two trailing bytes.
    return address_of(b) + StringPrefix;
}
static void automation_free(u64 s) {
    if (s)
        discard(automation_string(s));
}
static u64 automation_resize(u64 address, u64 source, u32 length) {
    u8 *dest = access_at(address, 8, R | W);
    u64 old = decode(dest, 8);
    if (old)
        automation_string(old);
    u64 fresh = automation_alloc(source, 2ul * length);
    if (!fresh)
        return 0;
    // The input may be part of the old string. A new allocation can
    // move the block metadata, so re-resolve the original before release.
    automation_free(old);
    encode(dest, 8, fresh);
    return 1;
}
enum { TypeBstr = 8, TypeByRef = 0x4000 };
static u32 variant_check(const u8 *v) {
    u32 type = decode(v, 2);
    if ((type & 0x2000) || type == 36)
        return 0x80004001; // SAFEARRAY and IRecordInfo are not implemented
    unsigned base = type & ~TypeByRef;
    if (type & TypeByRef) {
        if (base == 9 || base == 12 || base == 13)
            return 0;
        if (base < 2)
            return 0x80020008;
    }
    if (base == 9 || base == 13)
        return decode(v + 8, 8) ? 0x80004001 : 0; // no implicit COM release
    if (base <= 8 || base == 10 || base == 11 || base == 14 || (base >= 16 && base <= 23))
        return 0;
    return 0x80020008; // DISP_E_BADVARTYPE
}
static void variant_release(u8 *v) {
    if (decode(v, 2) == TypeBstr)
        automation_free(decode(v + 8, 8));
    encode(v, 2, 0);
}
static u32 variant_update(u64 dest, u64 source, int copy) {
    u8 *to = access_at(dest, VariantSize, R | W);
    u32 status = variant_check(to);
    if (status)
        return status;
    if (!copy) {
        variant_release(to);
        return 0;
    }
    if (source == dest)
        return 0;
    u8 value[VariantSize];
    memcpy(value, access_at(source, VariantSize, R), VariantSize);
    status = variant_check(value);
    if (status)
        return status;
    if (decode(value, 2) == TypeBstr) {
        u64 original = decode(value + 8, 8);
        if (original) {
            u64 bstr = automation_alloc(original, automation_bytes(original));
            if (!bstr)
                return 0x8007000e;
            encode(value + 8, 8, bstr);
        }
    }
    variant_release(to);
    memcpy(to, value, VariantSize);
    return 0;
}
static u64 automation_api(unsigned id, const u64 *a) {
    switch (id) {
    case ApiSysAllocString:
        return a[0] ? automation_alloc(a[0], 2ul * nls_length(a[0], -1, 2, 0)) : 0;
    case ApiSysAllocStringLen:
        return automation_alloc(a[0], 2ul * (u32)a[1]);
    case ApiSysAllocStringByteLen:
        return automation_alloc(a[0], (u32)a[1]);
    case ApiSysReAllocStringLen:
        return automation_resize(a[0], a[1], a[2]);
    case ApiSysFreeString:
        automation_free(a[0]);
        return 0;
    case ApiSysStringLen:
        return automation_bytes(a[0]) / 2;
    case ApiSysStringByteLen:
        return automation_bytes(a[0]);
    case ApiVariantInit:
        encode(access_at(a[0], VariantSize, W), 2, 0);
        return 0;
    case ApiVariantClear:
        return variant_update(a[0], 0, 0);
    case ApiVariantCopy:
        return variant_update(a[0], a[1], 1);
    }
    fail("Automation API", id);
}
