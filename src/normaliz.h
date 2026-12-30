// Win32 NORM_FORM operates on counted UTF-16 strings. Do not use
// normalization implicitly on object names, file paths or registry keys.
static u32 norm_estimate(unsigned length, unsigned expansion) {
    unsigned padded = length + length / 8, bound = expansion * length;
    if (padded < 64)
        padded = 64;
    return bound < padded ? bound : padded;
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
    unsigned n = 0, invalid = length, prefix = 0;
    for (unsigned i = 0; i < length;) {
        unsigned consumed;
        u32 cp = decode_utf16(src + 2 * i, length - i, &consumed);
        if (cp == ~0u) {
            if (check)
                return error(1113);
            // A high surrogate followed by the wrong trail reports the
            // position of that trail. A final isolated lead reports itself.
            invalid = i;
            if (i + 1 < length && decode(src + 2 * i, 2) < 0xdc00)
                invalid++;
            break;
        }
        if (!norm_expand(work->points, &n, cp, form >= 5))
            fail("normalization decomposition quota", i);
        i += consumed;
        if (n <= (unsigned)capacity)
            prefix = i;
    }
    n = norm_finish(work, n, form & 1);
    // Ordering is finished. Each scalar needs at most two UTF-16 units.
    // No guest callback or thread switch while the workspace is live.
    u8 *buffer = (u8 *)work->scratch;
    unsigned units = 0;
    for (unsigned i = 0; i < n; i++)
        units += encode_utf16(work->points[i], buffer + 2 * units);
    if (check) {
        // Both valid outcomes preserve LastError.
        if (units != length)
            return 0;
        for (unsigned i = 0; i < 2 * units; i++)
            if (src[i] != buffer[i])
                return 0;
        return 1;
    }
    unsigned written = units < (unsigned)capacity ? units : (unsigned)capacity;
    if (written && written < units) {
        u32 last = decode(buffer + 2 * written - 2, 2);
        if (last >= 0xd800 && last < 0xdc00)
            written--;
    }
    if (written) {
        if ((output >= input && output - input < 2 * length) ||
            (output < input && input - output < 2 * written))
            return error(87);
        memcpy(access_at(output, 2 * written, W), buffer, 2 * written);
    }
    if (written < units) {
        // Negative retry estimates are distinct from zero-capacity queries.
        unsigned retry = (length / (prefix ? prefix : 1)) * written + expansion;
        error(122);
        return -(retry > units ? retry : units);
    }
    if (invalid < length) {
        error(1113);
        return -invalid;
    }
    error(0);
    return units;
}
