#include "ntname.h"
// Accept existing, process-local registry handles as roots. No path is
// translated to a guest SID, a host user or a Linux filesystem path.
static u32 key_status(unsigned error_code) {
    switch (error_code) {
    case 0:
        return 0;
    case 1018:
        return 0xc000017cu;
    case 259:
        return 0x8000001au;
    default:
        return native_error(error_code);
    }
}
static u32 key_open(unsigned id, const u64 *a) {
    if (!a[0])
        return NtFault;
    ObjectText text;
    u64 root;
    u32 status = object_root_text(&text, a[2], &root);
    if (status)
        return status;
    if (!root)
        return NtUnsupported;
    if (root - KeyBase >= OpenCount * 4)
        return NtBadHandle;
    if (text.flags != 64)
        return NtUnsupported;
    if (text.bytes >= NameUnits * 2)
        return NtBadName;
    int create = id == ApiNtCreateKey;
    if ((create && ((u32)a[3] || a[4] || (u32)a[5])) || (id == ApiNtOpenKeyEx && (u32)a[3]))
        return NtUnsupported;
    Message m = {.op = create ? CreateRelativeKey : OpenRelativeKey,
                 .value = root,
                 .a = a[1],
                 .n = text.bytes,
                 .b = text.bytes};
    memcpy(m.data, access_at(text.string, text.bytes, R), text.bytes);
    access_at(a[0], 8, W);
    if (create && a[6])
        access_at(a[6], 4, W);
    status = key_status(rpc(&m));
    if (!status) {
        save(a[0], 8, m.a);
        if (create && a[6])
            save(a[6], 4, m.c);
    }
    return status;
}
static u32 key_name(Message *m, u64 text) {
    if (!text)
        return NtFault;
    Counted s = rtl_string(text);
    if ((s.length & 1) || s.length > s.capacity || s.length >= NameUnits * 2)
        return NtBadName;
    if (s.length)
        memcpy(m->data, rtl_input(s, 1), s.length);
    m->b = m->n = s.length;
    return 0;
}
// Basic and Full expose byte lengths without a terminating NUL. On a short
// output buffer, a complete header is required before copying any bytes.
static u32 key_information(const Message *m, u32 mode, u64 address, u32 cap, u64 size) {
    unsigned name = m->b, data = m->n - name;
    u8 result[ValueBytes + NameUnits * 2 + 32] = {0};
    unsigned base, offset, total;
    if (mode == 0) {
        base = 12;
        total = base + name;
        encode(result + 4, 4, m->a);
        encode(result + 8, 4, name);
        memcpy(result + base, m->data, name);
    } else if (mode == 1 || mode == 3) {
        base = 20;
        offset = (base + name + 7) & ~7u;
        total = offset + data;
        encode(result + 4, 4, m->a);
        encode(result + 8, 4, offset);
        encode(result + 12, 4, data);
        encode(result + 16, 4, name);
        memcpy(result + base, m->data, name);
        memcpy(result + offset, m->data + name, data);
    } else {
        base = mode == 2 ? 12 : 8;
        total = base + data;
        encode(result + base - 8, 4, m->a);
        encode(result + base - 4, 4, data);
        memcpy(result + base, m->data + name, data);
    }
    save(size, 4, total);
    if (cap < base)
        return RtlTooSmall;
    unsigned n = cap < total ? cap : total;
    memcpy(access_at(address, n, W), result, n);
    return n == total ? 0 : RtlOverflow;
}
// KEY_BASIC_INFORMATION, KEY_NODE_INFORMATION, KEY_FULL_INFORMATION and
// KEY_CACHED_INFORMATION. Empty classes have no offset into the record.
static u32 describe_key(const u64 *a, int enumerate) {
    Message m = {
        .value = a[0], .op = enumerate ? IndexKey : ReadKeyInfo, .a = enumerate ? (u32)a[1] : 0};
    unsigned mode = a[1 + enumerate], capacity = a[3 + enumerate];
    u64 buf = a[2 + enumerate], size = a[4 + enumerate];
    if (mode > 2 && (enumerate || mode != 4))
        return !enumerate && (mode == 3 || (mode > 4 && mode < 10)) ? NtUnsupported
                                                                    : NtBadParameter;
    if (!size || (capacity && !buf))
        return NtFault;
    u32 status = key_status(key_details(&m));
    if (status)
        return status;
    unsigned name = m.n - KeySummaryBytes;
    u8 result[44 + 2 * NameUnits] = {0};
    memcpy(result, m.data, 8);
    unsigned header;
    if (mode == 1 || mode == 2)
        encode(result + 12, 4, 0xffffffffu);
    if (mode < 2) {
        header = mode ? 24 : 16;
        encode(result + header - 4, 4, name);
        memcpy(result + header, m.data + KeySummaryBytes, name);
    } else if (mode == 2) {
        header = 44;
        memcpy(result + 20, m.data + 8, 8);
        memcpy(result + 32, m.data + 16, 12);
    } else {
        header = 40;
        memcpy(result + 12, m.data + 8, 20);
        encode(result + 32, 4, name);
    }
    unsigned needed = header + (mode < 2 ? name : 0);
    save(size, 4, needed);
    if (capacity < header)
        return RtlTooSmall;
    unsigned n = capacity < needed ? capacity : needed;
    memcpy(access_at(buf, n, W), result, n);
    return n == needed ? 0 : RtlOverflow;
}
static u32 native_key(unsigned id, const u64 *a) {
    if (id == ApiNtOpenKey || id == ApiNtOpenKeyEx || id == ApiNtCreateKey)
        return key_open(id, a);
    Message m = {.value = a[0]};
    if (a[0] - KeyBase >= OpenCount * 4)
        return NtBadHandle;
    if (id == ApiNtQueryKey || id == ApiNtEnumerateKey)
        return describe_key(a, id == ApiNtEnumerateKey);
    if (id == ApiNtDeleteKey || id == ApiNtFlushKey) {
        m.op = id == ApiNtDeleteKey ? DeleteOpenKey : FlushKey;
        return key_status(rpc(&m));
    }
    int enumerate = id == ApiNtEnumerateValueKey;
    if (enumerate) {
        m.op = IndexValue;
        m.a = a[1];
    } else {
        u32 status = key_name(&m, a[1]);
        if (status)
            return status;
        if (id == ApiNtDeleteValueKey || id == ApiNtSetValueKey) {
            m.op = id == ApiNtSetValueKey ? SetValue : DeleteValue;
            if (m.op == SetValue) {
                if ((u32)a[2])
                    return NtUnsupported;
                m.a = a[3];
                u32 bytes = a[5];
                if (bytes > ValueBytes)
                    return NtUnsupported;
                if (bytes && !a[4])
                    return NtFault;
                if (bytes)
                    memcpy(m.data + m.n, access_at(a[4], bytes, R), bytes);
                m.n += bytes;
            }
            return key_status(rpc(&m));
        }
        if (id != ApiNtQueryValueKey)
            fail("unsupported registry routine", id);
        m.op = ReadValueInfo;
    }
    u32 mode = a[2];
    if (mode > 4 || (enumerate && mode > 2))
        return NtBadParameter;
    if (mode >= 3 && (a[3] & 7))
        return 0x80000002u;
    if (!a[5] || ((u32)a[4] && !a[3]))
        return NtFault;
    u32 status = key_status(value_info(&m));
    if (status)
        return status;
    return key_information(&m, mode, a[3], a[4], a[5]);
}
