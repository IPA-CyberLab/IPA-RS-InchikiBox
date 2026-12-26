#pragma once
// Read one NUL-terminated argument without touching bytes beyond it. The
// intermediate buffer is always UTF-16LE, counted in bytes without its NUL.
static int guest_text(u64 *address, int wide, u8 *out, unsigned capacity, unsigned *bytes) {
    if (!*address)
        return error(87);
    unsigned n = 0;
    for (;;) {
        unsigned c = load(*address, wide ? 2 : 1);
        *address += wide ? 2 : 1;
        if (!c) {
            *bytes = n;
            return 1;
        }
        if (capacity - n < 2)
            return error(206);
        if (!wide) {
            u8 raw[2] = {(u8)c, 0};
            unsigned used;
            if ((c >= 0x81 && c <= 0x9f) || (c >= 0xe0 && c <= 0xfc)) {
                raw[1] = load(*address, 1);
                (*address)++;
            }
            c = decode_sjis(raw, 2, &used);
            if (c > 0xffff)
                return error(1113);
        }
        encode(out + n, 2, c);
        n += 2;
    }
}
static unsigned ansi_bytes(const u8 *src, unsigned n, u8 *out) {
    unsigned length = 0;
    for (unsigned i = 0; i < n;) {
        unsigned used;
        u32 c = decode_utf16(src + i, (n - i) / 2, &used);
        u8 raw[2];
        unsigned count = encode_sjis(c, raw);
        if (!count) {
            raw[0] = '?';
            count = 1;
        }
        if (out)
            memcpy(out + length, raw, count);
        length += count;
        i += 2 * used;
    }
    return length;
}
// Most Windows sizing calls include the terminator only when the caller's
// buffer is too small. ExpandEnvironmentStrings includes it in both cases.
static u32 text_result(const u8 *src, unsigned n, int wide, u64 dest, u32 capacity, int count_nul) {
    unsigned length = wide ? n / 2 : ansi_bytes(src, n, 0);
    if (capacity <= length)
        return length + 1;
    if (!dest)
        return error(87);
    unsigned unit = wide ? 2 : 1;
    u8 *p = access_at(dest, (length + 1) * unit, W);
    if (wide)
        memmove(p, src, n);
    else
        ansi_bytes(src, n, p);
    encode(p + length * unit, unit, 0);
    return length + count_nul;
}
