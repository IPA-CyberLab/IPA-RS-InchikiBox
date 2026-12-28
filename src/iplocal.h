#pragma once
#include "guestnames.h"
static unsigned ip_length(const char *s) {
    unsigned n = 0;
    while (s[n])
        ++n;
    return n;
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
