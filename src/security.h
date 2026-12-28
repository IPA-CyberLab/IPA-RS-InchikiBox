#include "acl.h"
// The same four components use 64-bit guest pointers at offset 8 in
// absolute form, or 32-bit byte offsets at offset 4 in relative form.
enum {
    SdOwner,
    SdGroup,
    SdSacl,
    SdDacl,
    SdParts,
    SdAbsolute = 40,
    SdRelative = 20,
    SdSelf = 0x8000
};
static const unsigned sd_present[] = {0, 0, 16, 4}, sd_default[] = {1, 2, 32, 8};
typedef struct {
    unsigned control, header, total;
    u64 address[SdParts];
    unsigned length[SdParts];
} GuestDescriptor;
static u32 sd_length(unsigned field, u64 p, unsigned *result) {
    if (!p) {
        *result = 0;
        return 0;
    }
    if (field < SdSacl) {
        *result = security_sid(p);
        return *result ? 0 : SidInvalid;
    }
    GuestAcl acl;
    u32 status = acl_read(p, &acl);
    if (!status)
        *result = acl.size;
    return status;
}
static u32 sd_parse(u64 p, GuestDescriptor *sd) {
    const u8 *b = security_read(p, 4);
    if (!b || b[0] != 1)
        return DescriptorInvalid;
    unsigned control = decode(b + 2, 2), stride = (control & SdSelf) ? 4 : 8;
    if (control & 0x4000)
        return 50; // resource manager control byte not implemented
    unsigned size = 5 * stride;
    b = security_read(p, size);
    if (!b)
        return DescriptorInvalid;
    *sd = (GuestDescriptor){.control = control, .header = size, .total = size};
    for (unsigned i = 0; i < SdParts; i++) {
        if (sd_present[i] && !(control & sd_present[i]))
            continue;
        u64 item = decode(b + stride * (i + 1), stride);
        if (!item)
            continue;
        if (stride == 4) {
            if ((item & 3) || item < size || p + item < p)
                return DescriptorInvalid;
            item += p;
        }
        sd->address[i] = item;
        u32 status = sd_length(i, item, &sd->length[i]);
        if (status)
            return status;
        if (security_overlap(item, sd->length[i], p, size))
            return DescriptorInvalid;
        if (stride == 4) {
            u64 end = item - p + sd->length[i];
            if (end > 0xfffffffful || !security_read(p, end))
                return DescriptorInvalid;
            for (unsigned j = 0; j < i; j++)
                if (item != sd->address[j] &&
                    security_overlap(item, sd->length[i], sd->address[j], sd->length[j]))
                    return DescriptorInvalid;
        }
        sd->total += sd->length[i];
    }
    return 0;
}
static int sd_overlaps(const GuestDescriptor *sd, u64 source, u64 p, unsigned n) {
    if (security_overlap(source, sd->header, p, n))
        return 1;
    for (unsigned i = 0; i < SdParts; i++)
        if (security_overlap(sd->address[i], sd->length[i], p, n))
            return 1;
    return 0;
}
static u64 sd_relative(const GuestDescriptor *sd, const u64 *a) {
    if (sd->control & SdSelf)
        return error(BadFormat);
    unsigned need = sd->total - SdAbsolute + SdRelative;
    if (!a[2] || sd_overlaps(sd, a[0], a[2], 4))
        return error(87);
    unsigned size = load(a[2], 4);
    if (!a[1] || size < need) {
        save(a[2], 4, need);
        return error(122);
    }
    if (security_overlap(a[1], need, a[2], 4) || sd_overlaps(sd, a[0], a[1], need))
        return error(87);
    u8 *b = access_at(a[1], need, W);
    encode(b, 4, 1u | ((sd->control | SdSelf) << 16));
    unsigned off = SdRelative;
    for (unsigned i = 0; i < SdParts; i++) {
        unsigned n = sd->length[i];
        encode(b + 4 + i * 4, 4, n ? off : 0);
        if (n)
            memcpy(b + off, security_read(sd->address[i], n), n);
        off += n;
    }
    save(a[2], 4, need);
    return 1;
}
static u64 sd_absolute(const GuestDescriptor *sd, const u64 *a) {
    if (!(sd->control & SdSelf))
        return error(BadFormat);
    // MakeAbsoluteSD's output pairs are ordered descriptor, DACL, SACL, owner, group.
    static const unsigned field[5] = {SdParts, SdDacl, SdSacl, SdOwner, SdGroup};
    u64 output[5], length[5];
    unsigned size[5];
    int short_buffer = 0;
    for (unsigned i = 0; i < 5; i++) {
        output[i] = a[1 + i * 2];
        length[i] = a[2 + i * 2];
        size[i] = i ? sd->length[field[i]] : SdAbsolute;
        if (!length[i] || sd_overlaps(sd, a[0], length[i], 4))
            return error(87);
        for (unsigned j = 0; j < i; j++)
            if (security_overlap(length[i], 4, length[j], 4))
                return error(87);
        if (size[i] && (!output[i] || load(length[i], 4) < size[i]))
            short_buffer = 1;
    }
    for (unsigned i = 0; i < 5; i++) {
        access_at(length[i], 4, W);
        if (!size[i] || short_buffer)
            continue;
        if (sd_overlaps(sd, a[0], output[i], size[i]))
            return error(87);
        for (unsigned j = 0; j < 5; j++)
            if (security_overlap(output[i], size[i], length[j], 4) ||
                (j < i && security_overlap(output[i], size[i], output[j], size[j])))
                return error(87);
        access_at(output[i], size[i], W);
    }
    for (unsigned i = 0; i < 5; i++)
        save(length[i], 4, size[i]);
    if (short_buffer)
        return error(122);
    u8 header[SdAbsolute] = {1};
    encode(header + 2, 2, sd->control & ~SdSelf);
    for (unsigned i = 1; i < 5; i++) {
        if (!size[i])
            continue;
        memcpy(access_at(output[i], size[i], W), security_read(sd->address[field[i]], size[i]),
               size[i]);
        encode(header + 8 * (field[i] + 1), 8, output[i]);
    }
    memcpy(access_at(output[0], SdAbsolute, W), header, SdAbsolute);
    return 1;
}
static u64 sd_field(const GuestDescriptor *sd, const u64 *a, unsigned field, int setter) {
    int list = field >= SdSacl;
    unsigned present = sd_present[field], def = sd_default[field];
    if (!setter) {
        if (!a[1] || !a[2] || (list && !a[3]))
            return error(87);
        if (list) {
            save(a[1], 4, !!(sd->control & present));
            if (!(sd->control & present))
                return 1;
        }
        save(a[1 + list], 8, sd->address[field]);
        save(a[2 + list], 4, !!(sd->control & def));
        return 1;
    }
    if (sd->control & SdSelf)
        return error(BadFormat);
    int exists = !list || (u32)a[1];
    u64 item = exists ? a[1 + list] : 0;
    unsigned n;
    u32 status = sd_length(field, item, &n);
    if (status)
        return error(status);
    if (security_overlap(a[0], sd->header, item, n))
        return error(87);
    unsigned control = sd->control & ~(present | def);
    if (exists)
        control |= present | ((u32)a[2 + list] ? def : 0);
    u8 *b = access_at(a[0], sd->header, W);
    encode(b + 8 * (field + 1), 8, item);
    encode(b + 2, 2, control);
    return 1;
}
static u64 security_api(unsigned id, const u64 *a) {
    if (id >= ApiInitializeAcl && id <= ApiAddAccessDeniedAceEx)
        return acl_api(id, a);
    if (id == ApiInitializeSecurityDescriptor) {
        if ((u32)a[1] != 1)
            return error(BadRevision);
        if (!a[0])
            return error(87);
        u8 *b = access_at(a[0], SdAbsolute, W);
        memset(b, 0, SdAbsolute);
        b[0] = 1;
        return 1;
    }
    GuestDescriptor sd;
    u32 status = sd_parse(a[0], &sd);
    if (id == ApiIsValidSecurityDescriptor)
        return !status;
    if (status)
        return error(status);
    switch (id) {
    case ApiGetSecurityDescriptorControl:
        if (!a[1] || !a[2])
            return error(87);
        save(a[1], 2, sd.control);
        save(a[2], 4, 1);
        return 1;
    case ApiSetSecurityDescriptorControl: {
        unsigned mask = (u16)a[1], bits = (u16)a[2];
        if ((mask & ~0x3f00u) || (bits & ~mask))
            return error(87);
        save(a[0] + 2, 2, (sd.control & ~mask) | bits);
        return 1;
    }
    case ApiGetSecurityDescriptorLength:
        return sd.total;
    case ApiGetSecurityDescriptorDacl:
    case ApiSetSecurityDescriptorDacl:
        return sd_field(&sd, a, SdDacl, id == ApiSetSecurityDescriptorDacl);
    case ApiGetSecurityDescriptorSacl:
    case ApiSetSecurityDescriptorSacl:
        return sd_field(&sd, a, SdSacl, id == ApiSetSecurityDescriptorSacl);
    case ApiGetSecurityDescriptorOwner:
    case ApiSetSecurityDescriptorOwner:
        return sd_field(&sd, a, SdOwner, id == ApiSetSecurityDescriptorOwner);
    case ApiGetSecurityDescriptorGroup:
    case ApiSetSecurityDescriptorGroup:
        return sd_field(&sd, a, SdGroup, id == ApiSetSecurityDescriptorGroup);
    case ApiMakeSelfRelativeSD:
        return sd_relative(&sd, a);
    case ApiMakeAbsoluteSD:
        return sd_absolute(&sd, a);
    default:
        return error(50);
    }
}
