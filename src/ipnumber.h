#pragma once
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
        if ((*text == '0' && text[1] >= '0' && text[1] <= '9') || !ip_decimal(&text, 255, &octet))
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

// IPv6 presentation syntax uses eight 16-bit groups, in network order.
// At most one :: can supply missing groups; a dotted tail consumes two.
// Scope, traffic class and ports are not part of an IN6_ADDR.
enum { IpTextSize = 46 };
static int ip_parse6(const char *p, u8 *out) {
    u8 bytes[16];
    unsigned n = 0, gap = 17;
    if (p[0] == ':' && p[1] == ':') {
        gap = 0;
        p += 2;
    }
    while (*p) {
        if (n == 16)
            return 0;
        const char *start = p;
        unsigned value = 0;
        while (*p && *p != ':' && *p != '.') {
            unsigned c = (u8)*p;
            if (p - start == 4)
                return 0;
            if (c >= '0' && c <= '9')
                c -= '0';
            else if ((c | 32) >= 'a' && (c | 32) <= 'f')
                c = (c | 32) - 'a' + 10;
            else
                return 0;
            value = value * 16 + c;
            ++p;
        }
        if (p == start)
            return 0;
        if (*p == '.') {
            u32 v4;
            if (n > 12 || !ip_parse(start, &v4))
                return 0;
            for (int shift = 24; shift >= 0; shift -= 8)
                bytes[n++] = v4 >> shift;
            break;
        }
        bytes[n++] = value >> 8;
        bytes[n++] = value;
        if (!*p)
            break;
        ++p;
        if (!*p)
            return 0;
        if (*p == ':') {
            if (gap <= 16)
                return 0;
            gap = n;
            ++p;
        }
    }
    if (gap <= 16) {
        if (n == 16)
            return 0;
        unsigned extra = 16 - n;
        for (unsigned i = n; i > gap; --i)
            bytes[i - 1 + extra] = bytes[i - 1];
        memset(bytes + gap, 0, extra);
    } else if (n != 16)
        return 0;
    memcpy(out, bytes, 16);
    return 1;
}
static void ip_format6(char *text, const u8 *bytes) {
    unsigned group[8], first = 8, run = 0, best = 1;
    for (unsigned i = 0; i < 8; ++i) {
        group[i] = bytes[2 * i] * 256 + bytes[2 * i + 1];
        run = group[i] ? 0 : run + 1;
        if (run > best) {
            best = run;
            first = i + 1 - run;
        }
    }
    // Show embedded IPv4 in mapped and IPv4-compatible addresses.
    if (!first && best >= 5 && (group[5] == 65535 || (!group[5] && group[6]))) {
        memcpy(text, "::ffff:", 7);
        ip_format(text + (group[5] ? 7 : 2), (group[6] << 16) | group[7]);
        return;
    }
    unsigned n = 0;
    for (unsigned i = 0; i < 8;) {
        if (i == first) {
            text[n++] = ':';
            text[n++] = ':';
            i += best;
            continue;
        }
        if (n && text[n - 1] != ':')
            text[n++] = ':';
        unsigned v = group[i++];
        for (int shift = 12; shift >= 0; shift -= 4)
            if ((v >> shift) || !shift)
                text[n++] = "0123456789abcdef"[v >> shift & 15];
    }
    text[n] = 0;
}
