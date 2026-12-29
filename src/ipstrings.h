#pragma once
#include "iplocal.h"
#include "ipnumber.h"
// A local address parser. Only Windows byte arrays and guest storage are
// read; no Linux resolver, DNS search path or host name is consulted.
static int ip_read_name(u64 src, int wide, char *name, unsigned size) {
    unsigned unit = wide ? 2 : 1;
    for (unsigned i = 0; i < size; i++) {
        unsigned c = load(src + i * unit, unit);
        if (c >= 128)
            return 0;
        name[i] = c;
        if (!c)
            return 1;
    }
    return 0;
}
static void ip_write_name(u8 *dest, int wide, const char *s) {
    unsigned unit = wide ? 2 : 1;
    do {
        encode(dest, unit, (u8)*s);
        dest += unit;
    } while (*s++);
}
