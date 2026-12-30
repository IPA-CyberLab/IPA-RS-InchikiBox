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
    unsigned n = 0, invalid = length, valid = length;
    for (unsigned i = 0; i < length;) {
        unsigned consumed;
        u32 cp = decode_utf16(src + 2 * i, length - i, &consumed);
        if (cp == ~0u || cp == 0xfffe || cp == 0xffff) {
            // A high surrogate followed by the wrong trail reports the
            // position of that trail. A final isolated lead reports itself.
            valid = invalid = i;
            if (cp == ~0u && i + 1 < length && decode(src + 2 * i, 2) < 0xdc00)
                invalid++;
            break;
        }
        unsigned begin = n;
        if (!norm_expand(work->points, &n, cp, form >= 5))
            fail("normalization decomposition quota", i);
        for (unsigned j = begin; j < n; j++)
            work->source[j] = i;
        i += consumed;
    }
    n = norm_finish(work, n, form & 1);
    unsigned prefix = length;
    if (!check) {
        // Source positions and the UTF-16 output reuse the same workspace.
        // Windows may expose just the high half of a surrogate pair.
        unsigned size = 0;
        for (unsigned i = 0; i < n; i++) {
            unsigned width = work->points[i] > 0xffff ? 2 : 1;
            if (size + width > (unsigned)capacity) {
                prefix = work->source[i];
                if (size < (unsigned)capacity && decode(src + 2 * prefix, 2) - 0xd800 < 0x400)
                    prefix++;
                break;
            }
            size += width;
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
    if (written) {
        if ((output >= input && output - input < 2 * length) ||
            (output < input && input - output < 2 * written))
            return error(87);
        memcpy(access_at(output, 2 * written, W), buffer, 2 * written);
    }
    if (written < units) {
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
