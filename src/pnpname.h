#pragma once
#include "guidfmt.h"
// A single root-enumerated device in this broker. The opaque interface
// path is built independently in each process, never supplied by a SYS.
static int pnp_mode;
static const u16 pnp_instance[] = u"ROOT\\INCHIKI\\0000";
static const u16 pnp_leaf[] = u"ROOT#INCHIKI#0000#";
enum {
    PnpPrefix = sizeof pnp_leaf / 2 - 1,
    PnpUnits = 4 + PnpPrefix + ComGuidChars,
    PnpBytes = 2 * PnpUnits
};
_Static_assert(PnpUnits < NameUnits, "device interface name capacity");
static int interface_equal(const ComGuid *a, const ComGuid *b) {
    return decode(a->data, 8) == decode(b->data, 8) &&
           decode(a->data + 8, 8) == decode(b->data + 8, 8);
}
static void pnp_name(const ComGuid *id, int kernel, u16 *dest) {
    memcpy(dest, kernel ? u"\\??\\" : u"\\\\?\\", 8);
    memcpy(dest + 4, pnp_leaf, PnpPrefix * 2);
    com_print_id(id, dest + 4 + PnpPrefix);
}
static int pnp_equal(const u8 *bytes, const u16 *text, unsigned n) {
    for (unsigned i = 0; i < n; ++i)
        if (fold_ascii_name(decode(bytes + 2 * i, 2)) != fold_ascii_name(text[i]))
            return 0;
    return 1;
}
static int pnp_component(const u8 *bytes, unsigned n) {
    return pnp_mode && n == PnpBytes - 8 && pnp_equal(bytes, pnp_leaf, PnpPrefix);
}
static int pnp_path(const u8 *bytes, unsigned n) {
    return n == PnpBytes && decode(bytes, 8) == 0x005c003f005c005cul &&
           pnp_component(bytes + 8, n - 8);
}
