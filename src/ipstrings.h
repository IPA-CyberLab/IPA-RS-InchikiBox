#pragma once
#include "guestnames.h"
// A local address parser. Only Windows byte arrays and guest storage are
// read; no Linux resolver, DNS search path or host name is consulted.
static unsigned ip_length(const char *s) {
    unsigned n = 0;
    while (s[n])
        ++n;
    return n;
}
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
static void ip_station(char *dst) {
    u16 label[StationLength + 1];
    station_name(label);
    for (unsigned i = 0; i <= StationLength; ++i)
        dst[i] = label[i];
}
static int ip_label(const char *a, const char *b) {
    for (; *a && *b; a++, b++) {
        unsigned x = *a, y = *b;
        if (x >= 'A' && x <= 'Z')
            x += 32;
        if (y >= 'A' && y <= 'Z')
            y += 32;
        if (x != y)
            return 0;
    }
    return !*b && (!*a || (*a == '.' && !a[1]));
}
static int ip_decimal(const char **text, unsigned max, unsigned *out) {
    const char *p = *text;
    unsigned v = 0;
    if (*p < '0' || *p > '9')
        return 0;
    do {
        v = v * 10 + (*p++ - '0');
        if (v > max)
            return 0;
    } while (*p >= '0' && *p <= '9');
    *text = p;
    *out = v;
    return 1;
}
static int ip_parse(const char *text, u32 *out) {
    u32 ip = 0;
    for (unsigned i = 0; i < 4; ++i) {
        unsigned octet;
        if ((*text == '0' && text[1] >= '0' && text[1] <= '9') ||
            !ip_decimal(&text, 255, &octet))
            return 0;
        ip = ip << 8 | octet;
        if (i != 3 && *text++ != '.')
            return 0;
    }
    if (*text)
        return 0;
    *out = ip;
    return 1;
}
static unsigned ip_digits(char *text, unsigned number) {
    unsigned i = 0, power = 1;
    while (number / power >= 10)
        power *= 10;
    do {
        text[i++] = '0' + number / power;
        number %= power;
        power /= 10;
    } while (power);
    text[i] = 0;
    return i;
}
static void ip_format(char *text, u32 ip) {
    unsigned n = 0;
    for (unsigned i = 0; i < 4; ++i) {
        if (i)
            text[n++] = '.';
        n += ip_digits(text + n, ip >> (24 - 8 * i) & 255);
    }
}
static int ip_local_name(const char *name, char *canon) {
    if (ip_label(name, "localhost")) {
        memcpy(canon, "localhost", 10);
        return 1;
    }
    ip_station(canon);
    return !*name || ip_label(name, canon);
}
