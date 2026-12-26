// Conversion routines allocate storage only inside the guest process.
// Ownership is separate from GlobalAlloc and arbitrary guest heap pointers.
static int rtl_buffer(Counted *d, unsigned bytes, int wide) {
    Block *b = allocate(bytes, wide ? RtlWideBuffer : RtlByteBuffer);
    if (!b)
        return 0;
    d->capacity = bytes;
    d->data = address_of(b);
    return 1;
}
static void rtl_release(u64 desc, int wide) {
    Counted d = rtl_string(desc);
    if (!d.data)
        return;
    Block *b = by_handle(d.data);
    if (!b || b->kind != (wide ? RtlWideBuffer : RtlByteBuffer))
        fail("unowned NT string buffer", d.data);
    discard(b);
    rtl_initialize(desc, 0, 0, 0);
}
static u32 rtl_change_case(u64 dest, u64 src, int create, int lower) {
    Counted s = rtl_string(src), d = rtl_string(dest);
    const u8 *input = rtl_input(s, 1);
    if (create) {
        if (!rtl_buffer(&d, s.length, 1))
            return RtlNoMemory;
    } else if (s.length > d.capacity)
        return RtlOverflow;
    if (s.length) {
        u8 *out = access_at(d.data, s.length, W);
        memmove(out, input, s.length);
        for (unsigned i = 0; i < s.length; i += 2)
            encode(out + i, 2, rtl_case(decode(out + i, 2), lower));
    }
    rtl_initialize(dest, s.length, d.capacity, d.data);
    return 0;
}
// Explicitly counted CP932 input can contain NUL. The final NUL takes
// extra capacity but is excluded from the descriptor's resulting length.
static u32 rtl_ansi(u64 dest, u64 src, int create, int wide) {
    Counted s = rtl_string(src), d = rtl_string(dest);
    const u8 *input = rtl_input(s, !wide);
    unsigned terminal = wide ? 2 : 1, required = 0;
    for (unsigned pass = 0; pass < 2; pass++) {
        unsigned at = 0, n = 0, check = 0;
        u8 *output = 0;
        if (pass) {
            if (required + terminal > 65535)
                return NtBadParameter;
            if (create) {
                if (!rtl_buffer(&d, required + terminal, wide))
                    return RtlNoMemory;
            } else if (d.capacity < terminal || (wide && d.capacity < required + terminal))
                return RtlOverflow;
            if (!create && d.data < s.data + s.length && s.data < d.data + d.capacity)
                return NtBadParameter;
            check = d.capacity < required + terminal ? d.capacity : required + terminal;
            output = access_at(d.data, check, W);
        }
        while (at < s.length) {
            u8 unit[2];
            unsigned step, bytes;
            if (wide) {
                u32 cp = decode_sjis(input + at, s.length - at, &step);
                if (cp == ~0u)
                    return NtUnsupported;
                encode(unit, 2, cp);
                bytes = 2;
            } else {
                bytes = encode_sjis(decode(input + at, 2), unit);
                if (!bytes)
                    return NtUnsupported;
                step = 2;
            }
            if (pass) {
                if (n + bytes + terminal > check)
                    break;
                memcpy(output + n, unit, bytes);
            }
            at += step;
            n += bytes;
        }
        if (pass) {
            memset(output + n, 0, terminal);
            rtl_initialize(dest, n, d.capacity, d.data);
            return n < required ? RtlOverflow : 0;
        }
        required = n;
    }
    fail("NT string conversion", s.length);
}
static u32 rtl_utf(int encode_text, const u64 *args) {
    u64 destination = args[0], written = args[2], source = args[3];
    unsigned capacity = args[1], length = args[4];
    if (!source)
        return RtlParameter4;
    if (!destination && !written)
        return NtBadParameter;
    if (encode_text && destination && (length & 1))
        return RtlParameter5;
    if (length > ConversionLimit)
        return NtUnsupported;
    if (encode_text)
        length &= ~1u;
    if (destination && destination < source + length && source < destination + capacity)
        return NtBadParameter;
    const u8 *input = length ? access_at(source, length, R) : 0;
    unsigned n = 0, at = 0;
    u32 status = 0;
    while (at < length) {
        unsigned used;
        u32 cp = encode_text ? decode_utf16(input + at, (length - at) / 2, &used)
                             : decode_utf8(input + at, length - at, &used);
        if (cp == ~0u) {
            // ntdll consumes a syntactically valid first continuation
            // before detecting an overlong, surrogate or out-of-range
            // value. Subsequent isolated continuations get their own U+FFFD.
            if (!encode_text && used == 1 && length - at >= 2 && input[at] >= 0xe0 &&
                input[at] <= 0xf4 && (input[at + 1] & 0xc0) == 0x80)
                used++;
            cp = 0xfffd;
            status = RtlSomeNotMapped;
        }
        u8 buffer[4];
        unsigned bytes = encode_text ? encode_utf8(cp, buffer) : 2 * encode_utf16(cp, buffer);
        if (destination && n + bytes > capacity) {
            // Partial UTF-16 can end with a high surrogate. A UTF-8
            // sequence must fit in its entirety.
            if (!encode_text && capacity - n >= 2) {
                memcpy(access_at(destination + n, 2, W), buffer, 2);
                n += 2;
            }
            status = RtlTooSmall;
            break;
        }
        if (destination)
            memcpy(access_at(destination + n, bytes, W), buffer, bytes);
        n += bytes;
        at += encode_text ? 2 * used : used;
    }
    if (written)
        save(written, 4, n);
    return status;
}
