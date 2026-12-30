// Win32 NORM_FORM operates on counted UTF-16 strings. Do not use
// normalization implicitly on object names, file paths or registry keys.
static u32 norm_estimate(unsigned length, unsigned expansion) {
    unsigned padded = length + length / 8, bound = expansion * length;
    if (padded < 64)
        padded = 64;
    return bound < padded ? bound : padded;
}
// Estimate the remaining expansion at the first unit that did not fit.
// Keep this distinct from the actual size and from the initial size query.
static unsigned norm_retry(unsigned length, unsigned prefix, unsigned written, unsigned expansion) {
    unsigned left = length - prefix;
    u64 estimate = norm_estimate(left, expansion);
    u64 observed = (u64)written * left / (prefix + 1);
    if (observed > estimate)
        estimate = observed;
    return written + estimate + estimate / 8;
}
_Static_assert(ConversionLimit <= 65536 && NormScalars <= 65536, "normalization index width");
// A short buffer exposes the prefix that was converted before the first
// overflow. A combining mark can still replace the last starter in place.
static unsigned norm_width(u32 cp) {
    return (cp & ScalarMask) > 0xffff ? 2 : 1;
}
static unsigned norm_measure(const Normalization *work, unsigned n) {
    unsigned size = 0;
    for (unsigned i = 0; i < n; i++)
        size += norm_width(work->points[i]);
    return size;
}
// Replay only an already validated prefix. The full expansion fit in
// the fixed workspace, so no prefix can exceed it.
static unsigned norm_composed_prefix(Normalization *work, const u8 *src, unsigned end, u32 form,
                                     NormShift *shift) {
    unsigned n = 0;
    for (unsigned i = 0; i < end;) {
        unsigned used = 0, before = n;
        u32 cp = decode_utf16(src + 2 * i, end - i, &used);
        if (cp == ~0u || !norm_expand(work->points, &n, cp, form >= 5))
            fail("invalid normalization prefix", i);
        for (unsigned j = before; j < n; j++)
            work->source[j] = i;
        i += used;
    }
    return norm_compact(work, n, 1, shift);
}
// With an intervening re-composition, Win32 temporarily needs one more
// UTF-16 unit. Only a shift at the end of the prefix can reach its bound.
static int norm_last_shift(const Normalization *work, const NormShift *shift, unsigned end) {
    return shift->accent && shift->origin + 1 == end && norm_width(shift->accent) == 1 &&
           norm_width(shift->base) == norm_width(work->points[shift->at]);
}
static unsigned norm_short_composed(Normalization *work, const u8 *src, unsigned length, u32 form,
                                    unsigned capacity, unsigned *prefix) {
    // Only used when combining classes were reordered across the input and
    // the result is too long. Stay on UTF-16 scalar boundaries for each
    // trial. Each step approximately halves the remaining interval.
    unsigned lo = 0, hi = length;
    while (hi - lo > 1) {
        unsigned mid = lo + (hi - lo) / 2;
        if (decode(src + 2 * mid, 2) - 0xdc00 < 0x400)
            mid--;
        if (mid == lo) {
            if (hi - lo == 2)
                break;
            mid = lo + 2;
        }
        unsigned count = norm_composed_prefix(work, src, mid, form, 0);
        if (norm_measure(work, count) > capacity)
            hi = mid;
        else
            lo = mid;
    }
    NormShift shift;
    unsigned count = norm_composed_prefix(work, src, lo, form, &shift);
    // Even when the previous scalar filled the buffer, the retry
    // estimate counts the trail unit of a supplementary input.
    *prefix = lo + (hi - lo == 2);
    if (norm_measure(work, count) < capacity)
        return norm_composed_prefix(work, src, hi, form, 0);
    if (norm_last_shift(work, &shift, lo)) {
        *prefix = shift.origin;
        work->points[shift.at] = shift.base;
        return count;
    }
    // A mark can replace a higher-class accent on the last starter
    // in place. When its displaced accents no longer fit, they are
    // not recomposed, and previously written trailing marks stay put.
    unsigned used;
    u32 mark = decode_utf16(src + 2 * lo, hi - lo, &used);
    unsigned cls = combining_class(mark);
    if (cls) {
        unsigned at = count;
        while (at && combining_class(work->points[at - 1]))
            at--;
        if (at) {
            u32 original = work->points[at - 1], base = original;
            for (;;) {
                const Decomposition *pair = norm_mapping(base);
                if (!pair || pair->compatibility || pair->count != 2 ||
                    combining_class(unicode_parts[pair->offset + 1]) <= cls)
                    break;
                base = unicode_parts[pair->offset];
            }
            u32 replacement = base == original ? 0 : norm_pair(base, mark);
            if (replacement && norm_width(replacement) == norm_width(original))
                work->points[at - 1] = replacement;
        }
    }
    return count;
}
static u32 normalization_api(int check, const u64 *args) {
    u32 form = args[0];
    u64 input = args[1], output = check ? 0 : args[3];
    int count = args[2], capacity = check ? 0 : (int)args[4];
    if ((form != 1 && form != 2 && form != 5 && form != 6) || !input || count < -1 || capacity < 0)
        return error(87);
    if (capacity && !output)
        return error(122);
    unsigned length = nls_length(input, count, 2, 1);
    unsigned expansion = form >= 5 ? 18 : 3;
    // A length query is an estimate. It need not inspect a counted
    // buffer or fail just because the later conversion would reject it.
    if (!check && !capacity) {
        error(0);
        return norm_estimate(length, expansion);
    }
    if (!length)
        return check ? 1 : error(0);
    const u8 *src = access_at(input, 2 * length, R);
    Normalization *work = &nls_work.normalization;
    unsigned n = 0, invalid = length, valid = length, prefix = length;
    unsigned previous = 0, used = 0;
    int clipped = 0, reordered = 0;
    for (unsigned i = 0; i < length;) {
        unsigned consumed;
        u32 cp = decode_utf16(src + 2 * i, length - i, &consumed);
        if (cp == ~0u || (cp >= 0xfdd0 && cp <= 0xfdef) || (cp & 0xfffe) == 0xfffe) {
            // A high surrogate followed by the wrong trail reports the
            // position of that trail. A final isolated lead reports itself.
            valid = invalid = i;
            if ((cp != ~0u && cp > 0xffff) ||
                (cp == ~0u && i + 1 < length && decode(src + 2 * i, 2) < 0xdc00))
                invalid++;
            break;
        }
        unsigned begin = n;
        if (!norm_expand(work->points, &n, cp, form >= 5))
            fail("normalization decomposition quota", i);
        for (unsigned j = begin; j < n; j++) {
            work->source[j] = i;
            if (check)
                continue;
            if (form & 1) {
                unsigned current = work->points[j] >> 24;
                reordered |= current && current < previous;
                previous = current;
            } else {
                unsigned width = norm_width(work->points[j]);
                if (used + width > (unsigned)capacity) {
                    clipped = 1;
                    prefix = i + (consumed == 2);
                    n = j + (used < (unsigned)capacity);
                    break;
                }
                used += width;
            }
        }
        if (clipped)
            break;
        i += consumed;
    }
    NormShift shift = {0};
    n = reordered ? norm_compact(work, n, 1, &shift) : norm_finish(work, n, form & 1);
    unsigned residue = 0;
    if (!check && (form & 1)) {
        for (unsigned i = 0; i < n; i++) {
            unsigned width = norm_width(work->points[i]);
            if (used + width > (unsigned)capacity) {
                clipped = 1;
                prefix = work->source[i];
                if (reordered)
                    n = norm_short_composed(work, src, valid, form, capacity, &prefix);
                else if (decode(src + 2 * prefix, 2) - 0xd800 < 0x400)
                    prefix++;
                break;
            }
            used += width;
        }
        if (!clipped && norm_last_shift(work, &shift, valid)) {
            if (used == (unsigned)capacity) {
                work->points[shift.at] = shift.base;
                clipped = 1;
                prefix = shift.origin;
            } else {
                // Re-composition contracts the output. The last unit
                // temporarily written by the shift remains observable.
                residue = shift.at + 1 == n ? shift.accent : work->points[n - 1];
                if (residue > 0xffff)
                    residue = 0xdc00 | (residue & 1023);
            }
        }
    }
    // Ordering is finished. Each scalar needs at most two UTF-16 units.
    // No guest callback or thread switch while the workspace is live.
    u8 *buffer = (u8 *)work->scratch;
    unsigned units = 0;
    for (unsigned i = 0; i < n; i++)
        units += encode_utf16(work->points[i], buffer + 2 * units);
    if (check) {
        // A non-normal prefix can decide the result before an invalid tail.
        if (units != valid)
            return 0;
        for (unsigned i = 0; i < 2 * units; i++)
            if (src[i] != buffer[i])
                return 0;
        return invalid == length ? 1 : error(1113);
    }
    unsigned written = units < (unsigned)capacity ? units : (unsigned)capacity;
    if (residue) {
        // One displaced BMP accent implies at least one contraction.
        if (written >= (unsigned)capacity || written >= 2 * NormScalars)
            fail("normalization temporary unit", written);
        encode(buffer + 2 * written++, 2, residue);
    }
    if (written) {
        if ((output >= input && output - input < 2 * length) ||
            (output < input && input - output < 2 * written))
            return error(87);
        memcpy(access_at(output, 2 * written, W), buffer, 2 * written);
    }
    if (clipped) {
        error(122);
        return -norm_retry(length, prefix, written, expansion);
    }
    if (invalid < length) {
        error(1113);
        return -invalid;
    }
    error(0);
    return units;
}
