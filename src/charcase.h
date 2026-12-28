#pragma once
// Single-unit casing for ordinal comparison and the subset of Japanese
// LCMapString supported here. Do not apply normalization or a sort weight.
static int nls_case(u16 ch, int lower) {
    unsigned c = ch;
    if (lower) {
        if ((c >= 'A' && c <= 'Z') || (c >= 0xff21 && c <= 0xff3a) ||
            (c >= 0xc0 && c <= 0xde && c != 0xd7) || (c >= 0x391 && c <= 0x3ab && c != 0x3a2) ||
            (c >= 0x410 && c <= 0x42f))
            return c + 32;
        if (c == 0x401)
            return 0x451;
        if (c == 0x178)
            return 0xff;
    } else {
        if ((c >= 'a' && c <= 'z') || (c >= 0xff41 && c <= 0xff5a) ||
            (c >= 0xe0 && c <= 0xfe && c != 0xf7) || (c >= 0x3b1 && c <= 0x3cb && c != 0x3c2) ||
            (c >= 0x430 && c <= 0x44f))
            return c - 32;
        if (c == 0x451)
            return 0x401;
        if (c == 0xff)
            return 0x178;
    }
    if (c <= 0xff || c == 0x130 || c == 0x131 || c == 0x178 || c == 0x1e9e ||
        (c >= 0x300 && c <= 0x36f) || (c >= 0x391 && c <= 0x3ab) || (c >= 0x3b1 && c <= 0x3cb) ||
        c == 0x401 || c == 0x451 || (c >= 0x410 && c <= 0x44f) || (c >= 0x2000 && c <= 0x20ff) ||
        (c >= 0x3000 && c <= 0x30ff) || (c >= 0x3400 && c <= 0x9fff) ||
        (c >= 0xd800 && c <= 0xfaff) || (c >= 0xfe00 && c <= 0xfe0f) || c >= 0xff00)
        return c;
    return -1;
}
