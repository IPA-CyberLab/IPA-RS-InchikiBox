// Japanese target profile. No dependency on the Linux process locale.
#include "utf8.h"
#include "jis.h"
#include "uninorm.h"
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
// Only for code points already validated by decode_sjis. Even duplicate
// encodings in the double-byte table have the same original byte length.
static unsigned decoded_sjis_width(u32 cp) {
    return cp <= 0x80 || (cp >= 0xff61 && cp <= 0xff9f) || (cp >= 0xf8f0 && cp <= 0xf8f3) ? 1 : 2;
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
#include "codepages.h"
// No callback or guest thread switch occurs while these synchronous routines
// use the storage. Only the initialized prefix of the active member is read.
// Keep each KMP unit and its back link together, even for a short search.
typedef struct {
    u16 ch, length;
} SearchUnit;
typedef union {
    u8 bytes[4 * ConversionLimit];
    SearchUnit pattern[ConversionLimit];
    Normalization normalization;
} NlsWork;
_Static_assert(sizeof(NlsWork) == 4 * ConversionLimit, "fixed NLS workspace");
#ifdef IB_NLS_IN_WORKER
// Reserve the conversion buffer only in workers that can call Win32.
// A metadata reader and the broker have no guest string conversion API.
static NlsWork *worker_nls;
static inline NlsWork *nls_scratch(void) {
    if (!worker_nls)
        fail("missing NLS scratch area", 0);
    return worker_nls;
}
#define nls_work (*nls_scratch())
#else
static NlsWork nls_work;
#endif
#include "convert.h"
#include "localeid.h"
#include "ordinal.h"
#include "width.h"
#include "chartype.h"
#include "wordorder.h"
#include "normaliz.h"
static u64 language_api(unsigned id, const u64 *args) {
    switch (id) {
    case ApiNormalizeString:
    case ApiIsNormalizedString:
        return normalization_api(id == ApiIsNormalizedString, args);
    case ApiMultiByteToWideChar:
        return convert(0, args);
    case ApiWideCharToMultiByte:
        return convert(1, args);
    case ApiGetCPInfo:
    case ApiGetCPInfoExA:
    case ApiGetCPInfoExW:
        return page_info(id, args);
    case ApiIsValidCodePage:
        return installed_page(args[0]);
    case ApiIsDBCSLeadByte:
        return japanese_lead(args[0]);
    case ApiIsDBCSLeadByteEx:
        return dbcs_lead(args[0], args[1]);
    case ApiCharNextA:
    case ApiCharNextExA:
    case ApiCharNextW:
    case ApiCharPrevA:
    case ApiCharPrevExA:
    case ApiCharPrevW:
        return step_character(id, args);
    case ApiGetOEMCP:
    case ApiGetACP:
        return profile.ansi;
    case ApiLCMapStringEx:
    case ApiLCMapStringW:
    case ApiLCMapStringA:
        return map_string(id, args);
    case ApilstrlenA:
    case ApilstrlenW:
        return args[0] ? nls_length(args[0], -1, id == ApilstrlenA ? 1 : 2, 0) : 0;
    case ApiGetStringTypeW:
    case ApiGetStringTypeExW:
        return character_types(args + (id == ApiGetStringTypeExW));
    case ApilstrcmpW:
    case ApilstrcmpiW:
    case ApiCompareStringW:
    case ApiCompareStringEx:
        return compare_language(id, args);
    case ApiCompareStringOrdinal:
        return ordinal_compare(args);
    case ApiFindStringOrdinal:
        return ordinal_find(args);
    case ApiIsValidLocale:
    case ApiIsValidLocaleName:
    case ApiLocaleNameToLCID:
    case ApiLCIDToLocaleName:
    case ApiResolveLocaleName:
        return lookup_locale(id, args);
    case ApiGetThreadLocale:
    case ApiGetUserDefaultLangID:
    case ApiGetSystemDefaultLCID:
    case ApiGetSystemDefaultUILanguage:
    case ApiGetThreadUILanguage:
    case ApiGetUserDefaultUILanguage:
    case ApiGetSystemDefaultLangID:
    case ApiGetUserDefaultLCID:
        return profile.language;
    case ApiGetSystemDefaultLocaleName:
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
