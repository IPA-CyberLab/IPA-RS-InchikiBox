// argv[0] uses the program-name grammar. The remainder handles backslashes
// before quotes separately from ordinary separators. Compact UTF-16 in
// place after capturing the input, including when argc aliases the string.
#pragma once
enum { ArgumentLimit = 32767 };
static int argument_separator(u16 unit) {
    return unit == ' ' || unit == '\t';
}
static unsigned pack_arguments(u16 *text, unsigned n, unsigned *used) {
    unsigned r = 0, w = 0, count = 1;
    if (text[0] == '"') {
        r++;
        while (r < n && text[r] != '"')
            text[w++] = text[r++];
        if (r < n)
            r++;
    } else {
        while (r < n && !argument_separator(text[r]))
            r++;
        w = r;
    }
    while (r < n && argument_separator(text[r]))
        r++;
    text[w++] = 0;
    while (r < n) {
        count++;
        int quoted = 0;
        while (r < n && (quoted || !argument_separator(text[r]))) {
            unsigned start = r;
            while (r < n && text[r] == '\\')
                r++;
            unsigned slashes = r - start;
            if (r == n || text[r] != '"') {
                w += slashes;
                if (slashes)
                    memmove(text + w - slashes, text + start, 2 * slashes);
                if (r < n && (quoted || !argument_separator(text[r])))
                    text[w++] = text[r++];
                continue;
            }
            for (unsigned j = 0; j < slashes / 2; ++j)
                text[w++] = '\\';
            if (slashes & 1) {
                text[w++] = '"';
                r++;
                continue;
            }
            // A group of three quotation marks encodes a literal quote.
            unsigned marks = quoted;
            while (r < n && text[r] == '"') {
                r++;
                marks++;
            }
            for (unsigned j = 0; j < marks / 3; ++j)
                text[w++] = '"';
            quoted = marks % 3 == 1;
        }
        while (r < n && argument_separator(text[r]))
            r++;
        text[w++] = 0;
    }
    *used = w;
    return count;
}
static __attribute__((noinline)) u64 command_vector(u64 input, u64 argc, const GuestImage *image) {
    if (!input || !argc)
        return error(87);
    access_at(argc, 4, W);
    u16 words[ArgumentLimit];
    unsigned n = 0, used, count;
    while (n < ArgumentLimit && (words[n] = load(input + 2 * n, 2)))
        ++n;
    if (n == ArgumentLimit)
        return error(206);
    if (!n) {
        // Avoid re-parsing a virtual executable path that contains spaces.
        if (!image->length || image->length >= ImageUnits)
            return error(126);
        memcpy(words, image->path, 2 * image->length);
        words[image->length] = 0;
        count = 1;
        used = image->length + 1;
    } else
        count = pack_arguments(words, n, &used);
    unsigned header = (count + 1) * 8;
    Block *b = allocate(header + 2 * used, LocalFixed);
    if (!b)
        return error(8);
    u64 result = address_of(b);
    u8 *out = pool + b->offset;
    unsigned at = 0;
    for (unsigned i = 0; i < count; ++i) {
        encode(out + 8 * i, 8, result + header + at * 2);
        while (at < used && words[at])
            ++at;
        if (at >= used)
            fail("argument terminator", i);
        ++at;
    }
    encode(out + 8 * count, 8, 0);
    memcpy(out + header, words, 2 * used);
    save(argc, 4, count);
    return result;
}
