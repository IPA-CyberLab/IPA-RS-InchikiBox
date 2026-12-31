#pragma once
#include "nterrors.h"
#include "pnpname.h"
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
static int native_mount(const u8 *base, unsigned n, unsigned *consumed) {
    static const u16 mount[] = u"\\??\\C:\\Inchiki";
    unsigned prefix = sizeof mount - 2;
    if (n < prefix)
        return 0;
    for (unsigned i = 0; i < prefix / 2; i++)
        if (disk_fold(decode(base + 2 * i, 2)) != disk_fold(mount[i]))
            return 0;
    if (n > prefix) {
        if (decode(base + prefix, 2) != '\\')
            return 0;
        prefix += 2;
    }
    *consumed = prefix;
    return 1;
}
// Only an absolute, counted, single-component name may take this route.
// Object-directory operations and the disk namespace never enter it.
static u32 device_object_name(Message *m, const u8 *bytes, unsigned n) {
    static const u16 *const prefixes[] = {u"\\??\\", u"\\DosDevices\\", u"\\Device\\"};
    for (unsigned k = 0; k < 3; k++) {
        const u16 *p = prefixes[k];
        unsigned i = 0;
        while (p[i] && 2 * i < n &&
               fold_ascii_name(p[i]) == fold_ascii_name(decode(bytes + 2 * i, 2)))
            i++;
        if (p[i])
            continue;
        unsigned skip = i * 2;
        Name name = {0};
        if (!(k != 2 && pnp_component(bytes + skip, n - skip)) &&
            !parse_units(&name, bytes + skip, n - skip, 1))
            return NtBadPath;
        m->op = NativeDeviceOpen;
        m->value = k == 2; // Choose named device or DOS link, never a handle.
        m->n = n - skip;
        memcpy(m->data, bytes + skip, m->n);
        return 0;
    }
    return NtBadPath;
}
static u32 file_object_name(Message *m, u64 obj, int devices) {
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
        if (n > 520)
            return 0xc0000106u;
        const u8 *text = access_at(path.string, n, R);
        if (!native_mount(text, n, &prefix)) {
            if (devices && m->op == OpenDisk)
                return device_object_name(m, text, n);
            return NtBadPath;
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

static u32 native_name(Message *m, u64 obj) {
    return file_object_name(m, obj, 0);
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
