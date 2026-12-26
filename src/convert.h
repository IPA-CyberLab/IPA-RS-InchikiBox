// Only the Win32 conversion API applies best fit. NT strings, paths and IPC
// keep their existing strict encoders. Never fold names before access checks.
static int japanese_fallback(u16 ch, u8 *bytes) {
    // Negative means unimplemented. Zero selects the caller's replacement.
    if (ch >= 0xd800 && ch <= 0xdfff)
        return 0;
    u16 alias;
    switch (ch) {
    case 0xa2:
        alias = 0xffe0;
        break;
    case 0xa3:
        alias = 0xffe1;
        break;
    case 0xac:
        alias = 0xffe2;
        break;
    case 0xa5:
        alias = '\\';
        break;
    case 0xe9:
        alias = 'e';
        break;
    case 0xb7:
        alias = 0x30fb;
        break;
    case 0x3099:
    case 0x309a:
        alias = ch + 2;
        break;
    case 0xa0:
    case 0x2011:
    case 0x2014:
    case 0x2016:
    case 0x203e:
    case 0x2212:
    case 0x2603:
    case 0x301c:
    case 0xfffd:
        return 0;
    default:
        return -1;
    }
    return encode_sjis(alias, bytes);
}
typedef struct {
    const u8 *source;
    u32 count, capacity;
    u32 page, flags;
    int wide;
    u8 replacement[2];
    unsigned replace_size;
} Conversion;
typedef struct {
    unsigned units;
    unsigned written;
    unsigned substituted;
    unsigned status;
} Converted;

// Decode Windows strings in units of the corresponding API. In particular,
// a legacy code page works on WCHARs, UTF-8 consumes a valid surrogate pair.
static Converted transcode(const Conversion *c, u8 *out) {
    Converted r = {0};
    int sjis = c->page == Japanese;
    unsigned cursor = 0;
    for (unsigned at = 0; at < c->count;) {
        if (c->capacity && cursor >= c->capacity) {
            r.status = 122;
            break;
        }
        u8 bytes[4];
        unsigned n, consumed = 1;
        int substitute = 0;
        const u8 *input = c->source + at * (c->wide ? 2 : 1);
        unsigned remaining = c->count - at;
        if (sjis && c->wide) {
            u16 w = decode(input, 2);
            n = encode_sjis(w, bytes);
            if (!n && !(c->flags & 0x400)) {
                int m = japanese_fallback(w, bytes);
                if (m < 0) {
                    r.status = 50;
                    break;
                }
                n = m;
            }
            if (!n) {
                r.substituted = 1;
                substitute = 1;
                n = c->replace_size;
                memcpy(bytes, c->replacement, n);
            }
        } else if (sjis) {
            u32 cp = decode_sjis(input, remaining, &consumed);
            if (cp == ~0u) {
                // A nonzero trail is consumed by the DBCS conversion even
                // when the pair does not designate a character.
                if (remaining > 1 && input[1])
                    consumed = 2;
                if (c->flags & 8) {
                    r.status = 1113;
                    if (consumed == 1)
                        break;
                }
                cp = 0x30fb;
            } else if ((c->flags & 8) && cp >= 0xf8f0 && cp <= 0xf8f3)
                r.status = 1113;
            n = encode_utf16(cp, bytes);
        } else {
            u32 cp = c->wide ? decode_utf16(input, remaining, &consumed)
                             : decode_utf8(input, remaining, &consumed);
            if (cp == ~0u) {
                // A legal prefix with an out-of-range first continuation
                // forms one malformed sequence, including that continuation.
                if (!c->wide && consumed == 1 && remaining > 1 && input[0] >= 0xe0 &&
                    input[0] <= 0xf4 && (input[1] & 0xc0) == 0x80)
                    consumed = 2;
                if (c->wide)
                    r.substituted = 1;
                if (c->flags & (c->wide ? 0x80 : 8))
                    r.status = 1113;
                cp = 0xfffd;
            }
            n = c->wide ? encode_utf8(cp, bytes) : encode_utf16(cp, bytes);
        }
        unsigned write_units = n;
        if (c->capacity && n > c->capacity - cursor) {
            r.status = 122;
            if (!c->wide)
                write_units = c->capacity - cursor;
            else if (substitute) {
                write_units = 1;
                bytes[0] = '?';
            } else
                break;
        }
        if (out) {
            unsigned size = c->wide ? 1 : 2;
            memcpy(out + size * cursor, bytes, size * write_units);
            if (cursor + write_units > r.written)
                r.written = cursor + write_units;
        }
        // CP932 accounts for both bytes of a DBCS replacement but moves
        // past the single default '?' slot. A following unit may overwrite
        // the second byte. Keep the high-water mark separately.
        cursor += substitute ? 1 : n;
        at += consumed;
        r.units += n;
        if (r.status == 122 || (sjis && r.status))
            break;
    }
    return r;
}

static u32 convert(int wide, const u64 *a) {
    u32 page = page_number(a[0]), flags = a[1], len = a[3], cap = a[5];
    u64 in = a[2], out = a[4];
    if (!installed_page(page) || !len || !in || (int)cap < 0 || (cap && !out) || in == out)
        return error(87);
    unsigned valid = wide ? (page == UTF8 ? 0x6f0 : 0x400) : (page == UTF8 ? 15 : 9);
    if ((flags & ~valid) || (!wide && (flags & 3) == 3))
        return error(1004);
    unsigned unit = wide ? 2 : 1;
    if (len == ~0u) {
        len = 0;
        while (len < ConversionLimit && load(in + unit * len, unit))
            len++;
        len++;
    }
    if (len > ConversionLimit)
        fail("conversion input quota", len);
    const u8 *src = access_at(in, len * unit, R);
    Conversion c = {src, len, cap, page, flags, wide, {'?'}, 1};
    if (wide && page == Japanese && a[6]) {
        c.replacement[0] = load(a[6], 1);
        if (japanese_lead(c.replacement[0])) {
            c.replace_size = 2;
            c.replacement[1] = load(a[6] + 1, 1);
        }
    }
    // Validate just the output prefix the API will write, even on error.
    // An oversized capacity is not an instruction to touch unused pages.
    // One non-reentrant interpreter per process. Stage the result once so
    // changes through a second view of shared memory cannot grow a later pass.
    // At most three bytes per WCHAR, or two bytes per input byte.
    static u8 scratch[3 * ConversionLimit];
    Converted r = transcode(&c, cap ? scratch : 0);
    if (r.written) {
        unsigned bytes = r.written * (wide ? 1 : 2);
        if ((out >= in && out - in < len * unit) || (out < in && in - out < bytes))
            return error(87);
        memcpy(access_at(out, bytes, W), scratch, bytes);
    }
    if (wide && a[7])
        save(a[7], 4, r.substituted);
    return r.status ? (u32)error(r.status) : r.units;
}
