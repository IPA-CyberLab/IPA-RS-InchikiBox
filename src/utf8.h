#pragma once
static u32 decode_utf8(const u8 *s, u32 left, unsigned *used) {
    unsigned b = s[0];
    *used = 1;
    if (b < 128)
        return b;
    if (b < 0xc2 || b > 0xf4)
        return ~0u;
    unsigned len = b < 0xe0 ? 2 : b < 0xf0 ? 3 : 4;
    u32 cp = b & ((1u << (7 - len)) - 1);
    for (unsigned i = 1; i < len; i++) {
        if (i >= left || (s[i] & 0xc0) != 0x80)
            return ~0u;
        if (i == 1 && ((b == 0xe0 && s[i] < 0xa0) || (b == 0xed && s[i] >= 0xa0) ||
                       (b == 0xf0 && s[i] < 0x90) || (b == 0xf4 && s[i] >= 0x90)))
            return ~0u;
        cp = cp * 64 + (s[i] & 63);
        (*used)++;
    }
    return cp;
}
