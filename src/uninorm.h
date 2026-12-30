// UAX #15 revision 57. Internal strings are scalar values, with the
// canonical combining class in the top byte during ordering.
typedef struct {
    u32 cp;
    u16 offset;
    u8 count, compatibility;
} Decomposition;
typedef struct {
    u32 first, next, cp;
} Composition;
#include "unicode17.h"

enum { NormScalars = 32768, ScalarMask = 0x1fffff };
typedef struct {
    u32 points[NormScalars];
    union {
        u32 scratch[NormScalars];
        struct {
            u16 source[NormScalars], order[NormScalars];
        };
    };
} Normalization;
enum {
    JamoL = 0x1100,
    JamoV = 0x1161,
    JamoT = 0x11a7,
    Syllable = 0xac00,
    Leads = 19,
    Vowels = 21,
    Finals = 28,
    Syllables = Leads * Vowels * Finals
};
static const Decomposition *norm_mapping(u32 cp) {
    if (cp < 0xa0)
        return 0;
    unsigned lo = 0, hi = sizeof unicode_maps / sizeof *unicode_maps;
    while (lo < hi) {
        unsigned i = (lo + hi) / 2;
        if (unicode_maps[i].cp == cp)
            return unicode_maps + i;
        if (unicode_maps[i].cp < cp)
            lo = i + 1;
        else
            hi = i;
    }
    return 0;
}
static unsigned combining_class(u32 cp) {
    if (cp < 0x300)
        return 0;
    unsigned lo = 0, hi = sizeof unicode_classes / sizeof *unicode_classes;
    while (lo < hi) {
        unsigned i = (lo + hi) / 2;
        u32 entry = unicode_classes[i];
        if (entry >> 8 == cp)
            return entry & 255;
        if (entry >> 8 < cp)
            lo = i + 1;
        else
            hi = i;
    }
    return 0;
}
// Only the verified, acyclic UCD mappings drive recursion. The caller
// supplies one valid scalar at a time and handles the expansion limit.
static int norm_expand(u32 *out, unsigned *n, u32 cp, int compatibility) {
    if (cp - Syllable < Syllables) {
        unsigned index = cp - Syllable, tail = index % Finals;
        if (NormScalars - *n < 2u + (tail != 0))
            return 0;
        out[(*n)++] = JamoL + index / (Vowels * Finals);
        out[(*n)++] = JamoV + index / Finals % Vowels;
        if (tail)
            out[(*n)++] = JamoT + tail;
        return 1;
    }
    const Decomposition *map = norm_mapping(cp);
    if (map && (compatibility || !map->compatibility)) {
        for (unsigned i = 0; i < map->count; i++)
            if (!norm_expand(out, n, unicode_parts[map->offset + i], compatibility))
                return 0;
        return 1;
    }
    if (*n == NormScalars)
        return 0;
    out[(*n)++] = cp | (combining_class(cp) << 24);
    return 1;
}
static u32 norm_pair(u32 first, u32 next) {
    if (next < 0x300)
        return 0;
    if (first - JamoL < Leads && next - JamoV < Vowels)
        return Syllable + ((first - JamoL) * Vowels + next - JamoV) * Finals;
    if (first - Syllable < Syllables && (first - Syllable) % Finals == 0 &&
        next - JamoT - 1 < Finals - 1)
        return first + next - JamoT;
    unsigned lo = 0, hi = sizeof unicode_pairs / sizeof *unicode_pairs;
    while (lo < hi) {
        unsigned i = (lo + hi) / 2;
        Composition pair = unicode_pairs[i];
        if (pair.first == first && pair.next == next)
            return pair.cp;
        if (pair.first < first || (pair.first == first && pair.next < next))
            lo = i + 1;
        else
            hi = i;
    }
    return 0;
}
// Counting sort is stable even for a long run with equal classes. Never
// move a non-starter across a starter. Ordered runs need no scratch writes.
static void norm_order(Normalization *work, unsigned n) {
    u32 *s = work->points;
    u16 *source = work->source, *order = work->order;
    for (unsigned i = 0; i < n;) {
        if (!(s[i] >> 24)) {
            i++;
            continue;
        }
        unsigned begin = i, previous = 0;
        int ordered = 1;
        while (i < n && s[i] >> 24) {
            unsigned c = s[i++] >> 24;
            if (c < previous)
                ordered = 0;
            previous = c;
        }
        if (ordered)
            continue;
        unsigned bucket[256] = {0};
        for (unsigned j = begin; j < i; j++)
            bucket[s[j] >> 24]++;
        unsigned at = begin;
        for (unsigned k = 1; k < 256; k++) {
            unsigned count = bucket[k];
            bucket[k] = at;
            at += count;
        }
        for (unsigned j = begin; j < i; j++)
            order[bucket[s[j] >> 24]++] = j;
        // Move each cycle in place, keeping the source UTF-16 position
        // with its scalar. Each index is visited just once.
        for (unsigned j = begin; j < i; j++) {
            if (order[j] == j)
                continue;
            u32 cp = s[j];
            u16 origin = source[j];
            unsigned to = j;
            while (order[to] != j) {
                unsigned from = order[to];
                order[to] = to;
                s[to] = s[from];
                source[to] = source[from];
                to = from;
            }
            s[to] = cp;
            source[to] = origin;
            order[to] = to;
        }
    }
}
// A mark from a later input scalar can combine before an earlier accent
// and then absorb it. Retain the intermediate starter only for callers
// observing the space used by this final reordering.
typedef struct {
    u32 base, accent;
    unsigned at, origin;
} NormShift;
static unsigned norm_compact(Normalization *work, unsigned n, int compose, NormShift *shift) {
    u32 *s = work->points;
    norm_order(work, n);
    unsigned starter = n, last = 0, written = 0, origin = 0;
    if (shift)
        *shift = (NormShift){0};
    for (unsigned i = 0; i < n; i++) {
        u32 cp = s[i] & ScalarMask;
        unsigned c = s[i] >> 24;
        if (compose && starter != n && (!last || last < c)) {
            u32 combined = norm_pair(s[starter], cp);
            if (combined) {
                if (shift && c && origin > work->source[i])
                    *shift = (NormShift){s[starter], cp, starter, origin};
                origin = work->source[i];
                s[starter] = combined;
                continue;
            }
        }
        if (!c) {
            starter = written;
            origin = work->source[i];
        }
        last = c;
        work->source[written] = work->source[i];
        s[written++] = cp;
    }
    return written;
}
static unsigned norm_finish(Normalization *work, unsigned n, int compose) {
    return norm_compact(work, n, compose, 0);
}
