#pragma once
#include "guidfmt.h"
static const ComGuid device_namespace = {{0x4e, 0x25, 0x5c, 0xa4, 0x1c, 0xdf, 0xfd, 0x4e, 0x80,
                                          0x20, 0x67, 0xd1, 0x46, 0xa8, 0x50, 0xe0}};
static const ComGuid instance_namespace = {{0xc8, 0x4f, 0xc3, 0x78, 0x4a, 0x10, 0xca, 0x4a, 0x9e,
                                            0xa4, 0x52, 0x4d, 0x52, 0x99, 0x6e, 0x57}};
static const ComGuid display_namespace = {{0x30, 0xf1, 0x25, 0xb7, 0xef, 0x47, 0x1a, 0x10, 0xa5,
                                           0xf1, 0x02, 0x60, 0x8c, 0x9e, 0xeb, 0xac}};
static const ComGuid tree_namespace = {{0xc5, 0xa6, 0x40, 0x43, 0xfa, 0x93, 0x06, 0x47, 0x97, 0x2c,
                                        0x7b, 0x64, 0x80, 0x08, 0xa5, 0xa7}};
static const ComGuid interface_namespace = {{0x6e, 0x51, 0x6e, 0x02, 0x14, 0xb8, 0x4b, 0x41, 0x83,
                                             0xcd, 0x85, 0x6d, 0x6f, 0xef, 0x48, 0x22}};
// Only the private bus uses this bounded representation. Property keys
// and values cross the two pipes as bytes. A record contains no pointer.
enum {
    PnpFieldKey = 20,
    PnpFieldData = 128,
    PnpFieldHeader = PnpFieldKey + 8,
    PnpFieldLimit = 4,
    PnpFieldBytes = PnpFieldLimit * (PnpFieldHeader + PnpFieldData),
    PnpFieldQuery = 16 + PnpFieldBytes,
    PnpFieldNumber = 7,
    PnpFieldText = 18
};
typedef struct {
    u8 key[PnpFieldKey], data[PnpFieldData];
    u32 type, size;
} PnpField;
typedef struct {
    PnpField values[PnpFieldLimit];
    unsigned count;
} PnpFields;
static int field_bytes_equal(const u8 *a, const u8 *b, unsigned size) {
    for (unsigned i = 0; i < size; i++)
        if (a[i] != b[i])
            return 0;
    return 1;
}
static unsigned find_pnp_field(const PnpFields *set, const u8 *key) {
    for (unsigned i = 0; i < set->count; i++)
        if (field_bytes_equal(set->values[i].key, key, PnpFieldKey))
            return i;
    return set->count;
}
static int custom_field_key(const u8 *key) {
    static const u8 null_format[16];
    return decode(key + 16, 4) >= 2 && !field_bytes_equal(key, null_format, 16) &&
           !field_bytes_equal(key, interface_namespace.data, 16) &&
           !field_bytes_equal(key, device_namespace.data, 16) &&
           !field_bytes_equal(key, instance_namespace.data, 16) &&
           !field_bytes_equal(key, display_namespace.data, 16) &&
           !field_bytes_equal(key, tree_namespace.data, 16);
}
static int valid_field_data(u32 type, const u8 *data, u32 n) {
    if (type == PnpFieldNumber)
        return n == 4;
    if (type != PnpFieldText || n < 2 || n > PnpFieldData || (n & 1) || decode(data + n - 2, 2))
        return 0;
    for (unsigned i = 0; i < n - 2; i += 2)
        if (!decode(data + i, 2))
            return 0;
    return 1;
}
// Encode only live bytes. Never send storage padding or removed values.
static unsigned pack_pnp_fields(u8 *out, const PnpFields *set) {
    unsigned n = 0;
    for (unsigned i = 0; i < set->count; i++) {
        const PnpField *v = set->values + i;
        memcpy(out + n, v->key, PnpFieldKey);
        encode(out + n + PnpFieldKey, 4, v->type);
        encode(out + n + PnpFieldKey + 4, 4, v->size);
        memcpy(out + n + PnpFieldHeader, v->data, v->size);
        n += PnpFieldHeader + v->size;
    }
    return n;
}
// Validate the entire update before replacing the previous snapshot.
static int unpack_pnp_fields(PnpFields *set, const u8 *in, unsigned bytes) {
    if (bytes > PnpFieldBytes)
        return 0;
    PnpFields next = {0};
    while (bytes) {
        if (bytes < PnpFieldHeader || next.count >= PnpFieldLimit || !custom_field_key(in) ||
            find_pnp_field(&next, in) != next.count)
            return 0;
        PnpField *v = &next.values[next.count++];
        v->type = decode(in + PnpFieldKey, 4);
        v->size = decode(in + PnpFieldKey + 4, 4);
        if (v->size > bytes - PnpFieldHeader ||
            !valid_field_data(v->type, in + PnpFieldHeader, v->size))
            return 0;
        memcpy(v->key, in, PnpFieldKey);
        memcpy(v->data, in + PnpFieldHeader, v->size);
        bytes -= PnpFieldHeader + v->size;
        in += PnpFieldHeader + v->size;
    }
    *set = next;
    return 1;
}
