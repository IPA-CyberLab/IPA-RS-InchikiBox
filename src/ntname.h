#pragma once
#include "nterrors.h"
// Capture one user-mode OBJECT_ATTRIBUTES and its counted UNICODE_STRING.
// The namespace translator determines which flags and prefixes it supports.
typedef struct {
    u64 string;
    unsigned bytes, flags;
} ObjectText;
static u32 object_root_text(ObjectText *text, u64 obj, u64 *root) {
    if (!obj)
        return NtBadParameter;
    const u8 *p = access_at(obj, 48, R);
    u32 attrs = decode(p + 24, 4);
    if (decode(p, 4) != 48)
        return NtBadParameter;
    if (root)
        *root = decode(p + 8, 8);
    if ((!root && decode(p + 8, 8)) || decode(p + 32, 8) || decode(p + 40, 8))
        return NtUnsupported;
    text->flags = attrs;
    u64 name = decode(p + 16, 8);
    if (!name)
        return NtBadName;
    const u8 *s = access_at(name, 16, R);
    unsigned n = decode(s, 2);
    if (!n || (n & 1) || n > decode(s + 2, 2))
        return NtBadName;
    u64 string = decode(s + 8, 8);
    if (!string)
        return NtFault;
    text->string = string;
    text->bytes = n;
    return 0;
}
static u32 native_name(Message *m, u64 obj) {
    ObjectText path;
    u32 status = object_root_text(&path, obj, &m->value);
    if (status)
        return status;
    if ((path.flags & ~0x42u) || !(path.flags & 64))
        return NtUnsupported;
    m->inherit = !!(path.flags & 2);
    unsigned n = path.bytes;
    // A non-null RootDirectory always means a relative name. Never let a
    // path rooted in a handle select a DOS device or escape to its parent.
    unsigned prefix = 0;
    if (m->value) {
        if (load(path.string, 2) == '\\')
            return NtUnsupported;
    } else {
        static const u16 mount[] = u"\\??\\C:\\Inchiki";
        prefix = sizeof mount - 2;
        if (n < prefix)
            return NtBadPath;
        const u8 *base = access_at(path.string, prefix, R);
        for (unsigned i = 0; i < prefix / 2; i++)
            if (disk_fold(decode(base + 2 * i, 2)) != disk_fold(mount[i]))
                return NtBadPath;
        if (n > prefix) {
            if (load(path.string + prefix, 2) != '\\')
                return NtBadPath;
            prefix += 2;
        }
        if (n == prefix && !(m->c & AcceptDirectory))
            return NtBadPath;
    }
    if (n - prefix >= 2 * NameUnits)
        return 0xc0000106u;
    m->n = n - prefix;
    if (m->n)
        memcpy(m->data, access_at(path.string + prefix, m->n, R), m->n);
    return 0;
}

// Unnamed NT events, semaphores and sections accept OBJ_INHERIT and
// OBJ_CASE_INSENSITIVE. A name or security descriptor needs a different path.
static u32 unnamed_attributes(Message *m, u64 address) {
    if (address) {
        const u8 *attr = access_at(address, 48, R);
        if (decode(attr, 4) != 48)
            return NtBadParameter;
        if (decode(attr + 8, 8) || decode(attr + 16, 8) || decode(attr + 32, 8) ||
            decode(attr + 40, 8) || (decode(attr + 24, 4) & ~0x42u))
            return NtUnsupported;
        m->inherit = !!(decode(attr + 24, 4) & 2);
    }
    return 0;
}
