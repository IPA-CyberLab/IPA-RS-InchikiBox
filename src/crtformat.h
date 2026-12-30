// Win64 narrow printf subset shared by the two CRTs. Never use a guest format string as a host
// format. Formatting has no blocking calls or guest callbacks and completes
// before any bytes are written. Work buffers belong to this process.
enum { CrtFormatLimit = 4096, CrtPrintLimit = 16384, CrtArguments = 128 };
typedef struct {
    u64 text, list;
    u32 cursor, next, indirect, used;
} CrtFormat;
typedef struct {
    u32 left, plus, blank, hash, zero, width, precision, limited, bits, wide;
} CrtSpec;
static u8 crt_printed[CrtPrintLimit], crt_field[CrtPrintLimit];
static u8 crt_peek(CrtFormat *f) {
    if (f->cursor >= CrtFormatLimit)
        fail("CRT format length", f->text);
    return load(f->text + f->cursor, 1);
}
static u64 crt_vararg(CrtFormat *f) {
    u32 n = f->next++;
    if (n >= CrtArguments)
        fail("CRT argument count", n);
    if (f->indirect) {
        if (f->list & 7 || f->list + n * 8 < f->list)
            fail("CRT va_list", f->list);
        return load(f->list + n * 8, 8);
    }
    // Two named arguments precede the ellipsis. Windows ARM64 uses
    // general registers up to x7. Windows x64 has a 32-byte home space.
    if (arm)
        return n < 6 ? reg[n + 2] : load(reg[31] + (n - 6) * 8, 8);
    return n < 2 ? reg[n + 8] : load(reg[4] + 40 + (n - 2) * 8, 8);
}
static void crt_pad(CrtFormat *f, u8 c, u32 n) {
    if (n > CrtPrintLimit - f->used)
        fail("CRT output length", n);
    memset(crt_printed + f->used, c, n);
    f->used += n;
}
static void crt_append(CrtFormat *f, const u8 *p, u32 n) {
    if (n > CrtPrintLimit - f->used)
        fail("CRT field size", n);
    memcpy(crt_printed + f->used, p, n);
    f->used += n;
}
static u32 crt_width(CrtFormat *f, CrtSpec *s, int precision) {
    u32 n = 0;
    if (crt_peek(f) == '*') {
        f->cursor++;
        n = crt_vararg(f);
        if (n >> 31) {
            if (precision) {
                s->limited = 0;
                return 0;
            }
            s->left = 1;
            n = 0u - n;
        }
    } else {
        for (;;) {
            u8 digit = crt_peek(f);
            if (digit < '0' || digit > '9')
                break;
            f->cursor++;
            n = 10 * n + digit - '0';
            if (n > CrtPrintLimit)
                break;
        }
    }
    if (n > CrtPrintLimit)
        fail("CRT width or precision", n);
    return n;
}
static u8 crt_specifier(CrtFormat *f, CrtSpec *s) {
    for (;;) {
        u8 c = crt_peek(f);
        if (c == '-')
            s->left = 1;
        else if (c == '+')
            s->plus = 1;
        else if (c == ' ')
            s->blank = 1;
        else if (c == '#')
            s->hash = 1;
        else if (c == '0')
            s->zero = 1;
        else
            break;
        f->cursor++;
    }
    s->width = crt_width(f, s, 0);
    if (crt_peek(f) == '.') {
        f->cursor++;
        s->limited = 1;
        s->precision = crt_width(f, s, 1);
    }
    s->bits = 32;
    u8 type = crt_peek(f);
    if (type == 'h' || type == 'l') {
        f->cursor++;
        int twice = crt_peek(f) == type;
        f->cursor += twice;
        s->bits = type == 'h' ? (twice ? 8 : 16) : (twice ? 64 : 32);
        s->wide = type == 'l' ? 2 : 1;
    } else if (type == 'w') {
        s->wide = 2;
        f->cursor++;
    } else if (type == 'I' || type == 'z' || type == 't' || type == 'j') {
        s->bits = 64;
        f->cursor++;
        u8 num = crt_peek(f);
        if (type == 'I' && (num == '3' || num == '6')) {
            f->cursor++;
            if (crt_peek(f) != (num == '3' ? '2' : '4'))
                fail("invalid CRT integer width", num);
            f->cursor++;
            s->bits = num == '3' ? 32 : 64;
        }
    }
    u8 conversion = crt_peek(f);
    f->cursor++;
    return conversion;
}
static void crt_number(CrtFormat *f, CrtSpec s, u8 c) {
    int pointer = c == 'p';
    int sign = c == 'd' || c == 'i';
    unsigned base = c == 'o' ? 8 : (pointer || c == 'x' || c == 'X') ? 16 : 10;
    u64 v = crt_vararg(f);
    if (pointer) {
        s.bits = 64;
        s.precision = 16;
        s.limited = 1;
    }
    if (s.bits < 64)
        v &= (1ul << s.bits) - 1;
    u8 prefix[2];
    u32 count = 0;
    if (sign) {
        if ((v >> (s.bits - 1)) & 1) {
            prefix[count++] = '-';
            v = 0ul - v;
            if (s.bits < 64)
                v &= (1ul << s.bits) - 1;
        } else if (s.plus || s.blank)
            prefix[count++] = s.plus ? '+' : ' ';
    } else if (s.hash && base == 16 && v && !pointer) {
        prefix[count++] = '0';
        prefix[count++] = c;
    }
    u8 digits[24];
    u32 n = 0;
    int leading_oct = base == 8 && s.hash && (v || (s.limited && !s.precision));
    if (v || !s.limited || s.precision) {
        do {
            unsigned mod = v % base;
            digits[sizeof digits - ++n] = mod < 10 ? '0' + mod : (c == 'x' ? 'a' : 'A') + mod - 10;
            v /= base;
        } while (v);
    }
    u32 zeros = s.precision > n ? s.precision - n : leading_oct;
    u32 total = count + zeros + n;
    u32 pad = s.width > total ? s.width - total : 0;
    if (s.zero && !s.left && !s.limited) {
        zeros += pad;
        pad = 0;
    }
    if (!s.left)
        crt_pad(f, ' ', pad);
    crt_append(f, prefix, count);
    crt_pad(f, '0', zeros);
    crt_append(f, digits + sizeof digits - n, n);
    if (s.left)
        crt_pad(f, ' ', pad);
}
static void crt_string(CrtFormat *f, CrtSpec s, u8 c) {
    int single = c == 'c' || c == 'C';
    int wide = s.wide ? s.wide == 2 : c == 'C' || c == 'S';
    u32 n = 0;
    u64 p = crt_vararg(f);
    u32 limit = s.limited && !single ? s.precision : CrtPrintLimit + 1;
    if (!p && !single) {
        n = limit < 6 ? limit : 6;
        memcpy(crt_field, "(null)", n);
    } else {
        while (n < limit) {
            u32 unit = single ? (u16)p : load(p, wide ? 2 : 1);
            if (!unit && !single)
                break;
            u8 temp[2] = {(u8)unit, 0};
            unsigned used = wide ? encode_sjis(unit, temp) : 1;
            if (!used)
                fail("unsupported CRT wide character", unit);
            if (used > limit - n)
                break;
            if (used > CrtPrintLimit - n)
                fail("CRT string length", n);
            memcpy(crt_field + n, temp, used);
            n += used;
            if (single)
                break;
            p += wide ? 2 : 1;
        }
    }
    u32 pad = s.width > n ? s.width - n : 0;
    if (!s.left)
        crt_pad(f, ' ', pad);
    crt_append(f, crt_field, n);
    if (s.left)
        crt_pad(f, ' ', pad);
}
static u32 crt_render(u64 text, u64 list, int indirect) {
    CrtFormat f = {.text = text, .list = list, .indirect = indirect};
    while (crt_peek(&f)) {
        u8 c = crt_peek(&f);
        f.cursor++;
        if (c != '%') {
            crt_pad(&f, c, 1);
            continue;
        }
        if (crt_peek(&f) == '%') {
            f.cursor++;
            crt_pad(&f, '%', 1);
            continue;
        }
        CrtSpec s = {0};
        c = crt_specifier(&f, &s);
        switch (c) {
        case 'd':
        case 'i':
        case 'u':
        case 'o':
        case 'x':
        case 'X':
        case 'p':
            crt_number(&f, s, c);
            break;
        case 's':
        case 'S':
        case 'c':
        case 'C':
            crt_string(&f, s, c);
            break;
        default:
            fail("unsupported CRT format conversion", c);
        }
    }
    return f.used;
}
static u64 crt_print(unsigned id, const u64 *a) {
    unsigned index = crt_descriptor(a[0]);
    if (!crt_begin(index))
        return 0;
    u32 used = crt_render(a[1], a[2], id == Apivfprintf);
    u32 done = crt_output(index, 0, crt_printed, used);
    drop_guard(crt_stream_locks + index, 0);
    return done == used ? done : 0xffffffffu;
}
