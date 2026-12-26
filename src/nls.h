// Japanese target profile. No dependency on the Linux process locale.
#include "jis.h"
enum { UTF8 = 65001, Japanese = 932, ConversionLimit = 65536 };
static const struct {
    u32 ansi, language;
    char locale[6];
} profile = {Japanese, 0x411, "ja-JP"};

static u32 decode_sjis(const u8 *s, u32 left, unsigned *used) {
    unsigned b = s[0];
    *used = 1;
    if (b <= 0x80)
        return b;
    if (b >= 0xa1 && b <= 0xdf)
        return 0xff61 + b - 0xa1;
    if (b == 0xa0)
        return 0xf8f0;
    if (b >= 0xfd)
        return 0xf8f1 + b - 0xfd;
    if (left < 2)
        return ~0u;
    unsigned t = s[1];
    if (t < 0x40 || t == 0x7f || t > 0xfc)
        return ~0u;
    *used = 2;
    unsigned offset = (b - (b < 0xa0 ? 0x81 : 0xc1)) * 188 + t - (t < 0x7f ? 0x40 : 0x41);
    if (offset >= 8836 && offset <= 10715)
        return 0xe000 + offset - 8836;
    if (!jis[offset])
        return ~0u;
    return jis[offset];
}
static unsigned encode_sjis(u32 cp, u8 *out) {
    if (cp <= 0x80) {
        out[0] = cp;
        return 1;
    }
    if (cp >= 0xff61 && cp <= 0xff9f) {
        out[0] = 0xa1 + cp - 0xff61;
        return 1;
    }
    if (cp >= 0xf8f0 && cp <= 0xf8f3) {
        out[0] = cp == 0xf8f0 ? 0xa0 : 0xfd + cp - 0xf8f1;
        return 1;
    }
    unsigned offset;
    if (cp >= 0xe000 && cp <= 0xe757)
        offset = 8836 + cp - 0xe000;
    else {
        unsigned lo = 0, hi = sizeof reverse_jis / sizeof *reverse_jis;
        while (lo < hi) {
            unsigned mid = (lo + hi) / 2;
            if (reverse_jis[mid].cp < cp)
                lo = mid + 1;
            else
                hi = mid;
        }
        if (lo == sizeof reverse_jis / sizeof *reverse_jis || reverse_jis[lo].cp != cp)
            return 0;
        offset = reverse_jis[lo].pointer;
    }
    unsigned lead = offset / 188, trail = offset % 188;
    out[0] = lead + (lead < 31 ? 0x81 : 0xc1);
    out[1] = trail + (trail < 63 ? 0x40 : 0x41);
    return 2;
}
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
static unsigned encode_utf8(u32 cp, u8 *out) {
    if (cp < 128) {
        out[0] = cp;
        return 1;
    }
    unsigned len = cp < 0x800 ? 2 : cp < 0x10000 ? 3 : 4;
    for (unsigned i = len - 1; i; i--) {
        out[i] = 0x80 | (cp & 63);
        cp >>= 6;
    }
    out[0] = (len == 2 ? 0xc0 : len == 3 ? 0xe0 : 0xf0) | cp;
    return len;
}
static u32 decode_utf16(const u8 *s, u32 left, unsigned *used) {
    u32 w = decode(s, 2);
    *used = 1;
    if (w < 0xd800 || w >= 0xe000)
        return w;
    if (w >= 0xdc00 || left < 2)
        return ~0u;
    u32 tail = decode(s + 2, 2);
    if (tail < 0xdc00 || tail > 0xdfff)
        return ~0u;
    *used = 2;
    return 0x10000 + (w - 0xd800) * 1024 + tail - 0xdc00;
}
static unsigned encode_utf16(u32 cp, u8 *out) {
    if (cp < 0x10000) {
        encode(out, 2, cp);
        return 1;
    }
    cp -= 0x10000;
    encode(out, 2, 0xd800 + cp / 1024);
    encode(out + 2, 2, 0xdc00 + (cp & 1023));
    return 2;
}
// First pass validates the complete input and determines the output size
// in API units, including the terminator only for -1 or explicit NULs.
static u32 convert(int wide, const u64 *arg) {
    u32 page = arg[0], flags = arg[1], len = arg[3], cap = arg[5];
    u64 in = arg[2], out = arg[4];
    if (page == 0 || page == 1)
        page = profile.ansi;
    if (page != UTF8 && page != Japanese)
        fail("unsupported code page", page);
    if (!len || !in || (int)cap < 0 || (cap && !out) || in == out)
        return error(87);
    if (wide && page == UTF8 && (arg[6] || arg[7]))
        return error(87);
    if (wide && page == Japanese && arg[6])
        fail("custom replacement character", arg[6]);
    unsigned valid = wide ? (page == UTF8 ? 0x80 : 0x400) : 8;
    if (flags & ~valid)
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
    u8 *dest = 0;
    u32 result = 0, substitution = 0;
    for (int pass = 0; pass < 2; pass++) {
        result = 0;
        for (u32 i = 0; i < len;) {
            unsigned used;
            u8 encoded[4];
            u32 cp = wide           ? decode_utf16(src + 2 * i, len - i, &used)
                     : page == UTF8 ? decode_utf8(src + i, len - i, &used)
                                    : decode_sjis(src + i, len - i, &used);
            if (cp == ~0u) {
                if (flags & (wide ? 0x80 : 8))
                    return error(1113);
                cp = 0xfffd;
            }
            i += used;
            unsigned n = !wide          ? encode_utf16(cp, encoded)
                         : page == UTF8 ? encode_utf8(cp, encoded)
                                        : encode_sjis(cp, encoded);
            if (!n) {
                if (!(flags & 0x400))
                    fail("unsupported CP932 best-fit mapping", cp);
                substitution = 1;
                encoded[0] = '?';
                n = 1;
            }
            if (pass)
                for (unsigned j = 0; j < n * (wide ? 1 : 2); j++)
                    dest[result * (wide ? 1 : 2) + j] = encoded[j];
            result += n;
        }
        if (!cap || pass)
            break;
        if (result > cap)
            return error(122);
        u64 bytes = (u64)result * (wide ? 1 : 2);
        if ((out >= in && out - in < len * unit) || (out < in && in - out < bytes))
            return error(87);
        dest = access_at(out, bytes, W);
    }
    if (wide && arg[7])
        save(arg[7], 4, substitution);
    return result;
}
static u64 language_api(unsigned id, const u64 *args) {
    switch (id) {
    case ApiMultiByteToWideChar:
        return convert(0, args);
    case ApiWideCharToMultiByte:
        return convert(1, args);
    case ApiGetACP:
        return profile.ansi;
    case ApiGetUserDefaultUILanguage:
    case ApiGetSystemDefaultLangID:
    case ApiGetUserDefaultLCID:
        return profile.language;
    case ApiGetUserDefaultLocaleName:
        if (!args[0] || (int)args[1] <= 0)
            return error(87);
        if ((u32)args[1] < sizeof profile.locale)
            return error(122);
        for (unsigned i = 0; i < sizeof profile.locale; i++)
            save(args[0] + i * 2, 2, profile.locale[i]);
        return sizeof profile.locale;
    default:
        fail("unknown language API", id);
    }
}
